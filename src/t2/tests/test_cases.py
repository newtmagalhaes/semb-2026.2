from logging import getLogger
from random import shuffle

import serial
import struct
from pytest import fixture

from .core.uart_client import ClientUART, CMD_SORT

_logger = getLogger(__name__)


def _encode_payload(values: list[int]) -> bytes:
    return struct.pack(f'<{len(values)}h', *values)


def _decode_payload(payload: bytes) -> list[int]:
    return struct.unpack(f'<{len(payload)//2}h', payload) # type: ignore


@fixture
def serial_client():
    '''Cliente UART para testes

    utilizando porta default no linux.
    '''
    client = ClientUART('/dev/ttyACM0', logger=_logger, timeout=3)
    yield client
    # após testes, fecha a porta serial e deleta o objeto
    client.serial.close()
    del client


def test_sanity(serial_client: ClientUART):
    '''teste com vetor de 3 elementos'''
    sanity = [1, 2, 3]
    enc = _encode_payload(sanity)
    serial_client.send_packet(CMD_SORT, enc)
    cmd, size, payload = serial_client.receive_packet()
    assert cmd == CMD_SORT
    assert size == 3
    dec = list(_decode_payload(payload))
    assert sanity == dec


def test_reversed_ordered(serial_client: ClientUART):
    '''teste com vetor ordenado inversamente'''
    sanity = list(reversed(range(120)))
    enc = _encode_payload(sanity)
    serial_client.send_packet(CMD_SORT, enc)
    cmd, size, payload = serial_client.receive_packet()
    assert cmd == CMD_SORT
    dec = list(_decode_payload(payload))
    assert len(dec) == size
    assert len(dec) == len(sanity)
    expected = sorted(sanity)
    assert expected == dec


def test_ordered(serial_client: ClientUART):
    '''teste com vetor ordenado positivo'''
    sanity = list(range(120))
    enc = _encode_payload(sanity)
    serial_client.send_packet(CMD_SORT, enc)
    cmd, size, payload = serial_client.receive_packet()
    assert cmd == CMD_SORT
    dec = list(_decode_payload(payload))
    assert len(dec) == size
    assert len(dec) == len(sanity)
    _logger.warning(dec)
    expected = sorted(sanity)
    _logger.warning(expected)
    assert expected == dec


def test_negatives(serial_client: ClientUART):
    '''teste com vetor de valores negativos'''
    values = list(range(-120, 0))
    reversed(values)
    enc = _encode_payload(values)
    _logger.critical(enc)
    serial_client.send_packet(CMD_SORT, enc)
    cmd, size, payload = serial_client.receive_packet()
    assert cmd == CMD_SORT
    dec = list(_decode_payload(payload))
    assert len(dec) == size
    assert len(dec) == len(values)
    assert dec == sorted(values)


def test_shuffle(serial_client: ClientUART):
    '''teste com vetor desordenado'''
    values = list(range(-60, 60))
    shuffle(values)
    enc = _encode_payload(values)
    _logger.critical(enc)
    serial_client.send_packet(CMD_SORT, enc)
    cmd, size, payload = serial_client.receive_packet()
    assert cmd == CMD_SORT
    dec = list(_decode_payload(payload))
    assert len(dec) == size
    assert len(dec) == len(values)
    assert dec == sorted(values)
