import struct
from enum import IntEnum
from logging import Logger

import serial


class ProtocolStatus(IntEnum):
    STATUS_OK = 0x00
    ERR_OVERFLOW = 0x01
    ERR_UNDERFLOW = 0x02
    ERR_INVALID_CMD = 0x03
    ERR_INVALID_SIZE = 0x04
    ERR_CHECKSUM = 0x05


class SerialCommand(IntEnum):
    CMD_PUSH = 0x01
    CMD_POP = 0x02
    CMD_GET_SIZE = 0x03
    CMD_GET_MAX_SIZE = 0x04
    CMD_CLEAR = 0x05
    CMD_GET_STATS = 0x06
    CMD_ENERGY_BURN = 0x07


CMD_PUSH = SerialCommand.CMD_PUSH
CMD_POP = SerialCommand.CMD_POP
CMD_GET_SIZE = SerialCommand.CMD_GET_SIZE
CMD_GET_MAX_SIZE = SerialCommand.CMD_GET_MAX_SIZE
CMD_CLEAR = SerialCommand.CMD_CLEAR
CMD_GET_STATS = SerialCommand.CMD_GET_STATS
CMD_ENERGY_BURN = SerialCommand.CMD_ENERGY_BURN


class ClientUART:
    def __init__(
        self,
        port: str,
        logger: Logger | None = None,
        baudrate: int = 38400,
        timeout: float = 2.0,
        verbose: bool = False,
    ):
        self.serial = serial.Serial(port, baudrate, timeout=timeout)
        self.serial.reset_input_buffer()
        self.logger = logger
        self.verbose = verbose

    def log(self, message: str) -> None:
        if self.logger and self.verbose:
            self.logger.warning(message)

    def format_packet_log(self, direction: str, cmd: int, size: int, payload: bytes, checksum: int) -> str:
        return (
            f"{direction}\n"
            f"  CMD:     0x{cmd:02X}\n"
            f"  SIZE:    {size}\n"
            f"  CSUM:    0x{checksum:02X}\n"
            f"  PAYLOAD: {payload.hex().upper()}\n"
        )

    def _calculate_checksum(self, cmd: int, size: int, payload: bytes) -> int:
        cs = (cmd & 0xFF) ^ (size & 0xFF)
        for b in payload:
            cs ^= b
        return cs

    def send_packet(self, cmd: int, payload: bytes = b"") -> None:
        size = len(payload)
        cs = self._calculate_checksum(cmd, size, payload)
        packet = struct.pack("BB", cmd, size) + payload + struct.pack("B", cs)
        self.log(self.format_packet_log("TX ->", cmd, size, payload, cs))
        self.serial.write(packet)

    def receive_packet(self) -> tuple[int, bytes]:
        header = self.serial.read(2)
        if len(header) < 2:
            raise TimeoutError("RX <- Timeout or incomplete header")

        cmd, size = struct.unpack("BB", header)
        payload = self.serial.read(size) if size > 0 else b""
        if len(payload) < size:
            raise TimeoutError("RX <- Timeout or incomplete payload")

        received_cs = self.serial.read(1)
        if not received_cs:
            raise TimeoutError("RX <- Timeout on checksum")

        calculated_cs = self._calculate_checksum(cmd, size, payload)
        self.log(self.format_packet_log("RX <-", cmd, size, payload, received_cs[0]))

        if calculated_cs != received_cs[0]:
            raise ValueError(f"Checksum error: calc 0x{calculated_cs:02X} != recv 0x{received_cs[0]:02X}")

        return cmd, payload

    def _request(self, cmd: SerialCommand, payload: bytes = b"") -> bytes:
        self.send_packet(int(cmd), payload)
        resp_cmd, resp_payload = self.receive_packet()
        if resp_cmd != int(cmd):
            raise ValueError(f"Unexpected response cmd 0x{resp_cmd:02X} for 0x{int(cmd):02X}")
        if not resp_payload:
            raise ValueError("Empty response payload")
        return resp_payload

    def push(self, value: int) -> ProtocolStatus:
        payload = struct.pack("<h", value)
        resp = self._request(SerialCommand.CMD_PUSH, payload)
        return ProtocolStatus(resp[0])

    def pop(self) -> tuple[ProtocolStatus, int | None]:
        resp = self._request(SerialCommand.CMD_POP)
        status = ProtocolStatus(resp[0])
        if status != ProtocolStatus.STATUS_OK:
            return status, None
        if len(resp) != 3:
            raise ValueError(f"Invalid POP payload length: {len(resp)}")
        (value,) = struct.unpack("<h", resp[1:3])
        return status, value

    def get_size(self) -> int:
        resp = self._request(SerialCommand.CMD_GET_SIZE)
        status = ProtocolStatus(resp[0])
        if status != ProtocolStatus.STATUS_OK or len(resp) != 3:
            raise RuntimeError(f"GET_SIZE failed with status {status}")
        (size,) = struct.unpack("<H", resp[1:3])
        return size

    def get_max_size(self) -> int:
        resp = self._request(SerialCommand.CMD_GET_MAX_SIZE)
        status = ProtocolStatus(resp[0])
        if status != ProtocolStatus.STATUS_OK or len(resp) != 3:
            raise RuntimeError(f"GET_MAX_SIZE failed with status {status}")
        (max_size,) = struct.unpack("<H", resp[1:3])
        return max_size

    def clear(self) -> ProtocolStatus:
        resp = self._request(SerialCommand.CMD_CLEAR)
        status = ProtocolStatus(resp[0])
        if status != ProtocolStatus.STATUS_OK:
            raise RuntimeError(f"CLEAR failed with status {status}")
        return status

    def get_stats(self) -> tuple[int, int, int]:
        resp = self._request(SerialCommand.CMD_GET_STATS)
        status = ProtocolStatus(resp[0])
        if status != ProtocolStatus.STATUS_OK or len(resp) != 17:
            raise RuntimeError(f"GET_STATS failed with status {status}, len={len(resp)}")
        total_cycles, op_count, sysclk_hz = struct.unpack("<QII", resp[1:17])
        return total_cycles, op_count, sysclk_hz

    def energy_burn(self, iterations: int = 500, timeout: float = 30.0) -> int:
        prev_timeout = self.serial.timeout
        self.serial.timeout = timeout
        try:
            payload = struct.pack("<H", iterations)
            resp = self._request(SerialCommand.CMD_ENERGY_BURN, payload)
        finally:
            self.serial.timeout = prev_timeout
        status = ProtocolStatus(resp[0])
        if status != ProtocolStatus.STATUS_OK or len(resp) != 5:
            raise RuntimeError(f"ENERGY_BURN failed with status {status}, len={len(resp)}")
        (elapsed_ms,) = struct.unpack("<I", resp[1:5])
        return elapsed_ms

    def sort_values(self, values: list[int]) -> list[int]:
        self.clear()
        for v in values:
            status = self.push(v)
            if status != ProtocolStatus.STATUS_OK:
                raise RuntimeError(f"push({v}) failed: {status}")
        popped = []
        for _ in values:
            status, val = self.pop()
            if status != ProtocolStatus.STATUS_OK or val is None:
                raise RuntimeError(f"pop() failed: {status}")
            popped.append(val)
        popped.reverse()
        return popped
