import glob
import os
from logging import getLogger
from random import Random

from pytest import fixture

from .core.uart_client import ClientUART, ProtocolStatus

_logger = getLogger(__name__)


def _detect_serial_port() -> str:
    env_port = os.environ.get('STM32_PORT')
    if env_port:
        return env_port
    if os.path.exists('/dev/ttyACM0'):
        return '/dev/ttyACM0'
    mac_ports = sorted(glob.glob('/dev/cu.usbmodem*'))
    if mac_ports:
        return mac_ports[0]
    raise RuntimeError(
        'Porta serial STM32 nao encontrada. Defina STM32_PORT ou conecte a placa.'
    )


@fixture
def serial_client():
    '''Cliente UART para testes no protocolo direto da heap.'''
    client = ClientUART(_detect_serial_port(), logger=_logger, timeout=3)
    client.clear()
    yield client
    client.clear()
    client.serial.close()
    del client


def test_get_max_size(serial_client: ClientUART):
    '''Verifica capacidade maxima da heap (3000 elementos) e tamanho inicial 0.'''
    assert serial_client.get_max_size() == 3000
    assert serial_client.get_size() == 0


def test_pop_underflow(serial_client: ClientUART):
    '''Verifica erro de underflow ao fazer pop em heap vazia.'''
    status, val = serial_client.pop()
    assert status == ProtocolStatus.ERR_UNDERFLOW
    assert val is None


def test_push_pop_size_sanity(serial_client: ClientUART):
    '''Valida push, get_size, ordem decrescente no pop (max-heap) e underflow ao esvaziar.'''
    values = [4, -2, 7, 4, 0, -8, 3]
    for v in values:
        assert serial_client.push(v) == ProtocolStatus.STATUS_OK

    assert serial_client.get_size() == len(values)

    popped = []
    for _ in values:
        status, val = serial_client.pop()
        assert status == ProtocolStatus.STATUS_OK
        assert val is not None
        popped.append(val)

    assert popped == sorted(values, reverse=True)
    assert serial_client.get_size() == 0

    status, val = serial_client.pop()
    assert status == ProtocolStatus.ERR_UNDERFLOW
    assert val is None


def test_sort_reversed_ordered(serial_client: ClientUART):
    '''Ordena vetor invertido via push/pop na heap.'''
    values = list(reversed(range(120)))
    assert serial_client.sort_values(values) == sorted(values)


def test_sort_ordered(serial_client: ClientUART):
    '''Ordena vetor ja ordenado via push/pop na heap.'''
    values = list(range(120))
    assert serial_client.sort_values(values) == sorted(values)


def test_sort_negatives(serial_client: ClientUART):
    '''Ordena vetor com valores negativos e extremos int16_t.'''
    values = [-32768, 32767] + list(range(-118, 0))
    assert serial_client.sort_values(values) == sorted(values)


def test_sort_shuffle(serial_client: ClientUART):
    '''Ordena vetor embaralhado via push/pop na heap.'''
    values = list(range(-60, 60))
    Random(42).shuffle(values)
    assert serial_client.sort_values(values) == sorted(values)


def test_timer_stats(serial_client: ClientUART):
    '''Verifica contadores de ciclos do TIM3 e clock da CPU (48 MHz).'''
    for i in range(10):
        assert serial_client.push(i) == ProtocolStatus.STATUS_OK
    for _ in range(10):
        status, _ = serial_client.pop()
        assert status == ProtocolStatus.STATUS_OK

    total_cycles, op_count, sysclk_hz = serial_client.get_stats()
    assert sysclk_hz == 48_000_000
    assert op_count == 20
    assert total_cycles > 0


def test_push_overflow_at_max_capacity(serial_client: ClientUART):
    '''Enche os 3000 elementos da heap e verifica ERR_OVERFLOW no 3001o push.'''
    max_size = serial_client.get_max_size()
    assert max_size == 3000

    for i in range(max_size):
        assert serial_client.push(i) == ProtocolStatus.STATUS_OK

    assert serial_client.get_size() == max_size
    assert serial_client.push(999) == ProtocolStatus.ERR_OVERFLOW
    assert serial_client.get_size() == max_size
