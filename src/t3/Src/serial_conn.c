#include "serial_conn.h"

static uint8_t _header[CONN_HEADER_SIZE];

static uint8_t _calc_checksum(SerialCommand cmd, size_t size, const uint8_t data[])
{
    uint8_t checksum = (uint8_t)cmd ^ (uint8_t)size;
    for (size_t i = 0u; i < size; ++i) {
        checksum ^= data[i];
    }
    return checksum;
}

ReceiveStatus receive_packet(UART_HandleTypeDef *uart, SerialCommand *cmd, size_t *size, uint8_t data[])
{
    uint8_t received_checksum = 0u;

    if (HAL_UART_Receive(uart, _header, CONN_HEADER_SIZE, CONN_MIN_TIMEOUT) != HAL_OK) {
        return RECEIVE_FAIL_INIT;
    }

    *cmd = (SerialCommand)_header[0];
    *size = (size_t)_header[1];
    if (*size > MAX_PACKET_SIZE) {
        return RECEIVE_FAIL_INIT;
    }

    if (*size > 0u) {
        if (HAL_UART_Receive(uart, data, (uint16_t)*size, CONN_MAX_TIMEOUT) != HAL_OK) {
            return RECEIVE_FAIL_DATA;
        }
    }

    if (HAL_UART_Receive(uart, &received_checksum, 1u, CONN_MAX_TIMEOUT) != HAL_OK ||
        received_checksum != _calc_checksum(*cmd, *size, data)) {
        return RECEIVE_FAIL_END;
    }

    return RECEIVE_OK;
}

SendStatus send_packet(UART_HandleTypeDef *uart, SerialCommand cmd, size_t size, const uint8_t data[])
{
    if (size > MAX_PACKET_SIZE) {
        return SEND_FAIL_INIT;
    }

    uint8_t checksum = _calc_checksum(cmd, size, data);
    _header[0] = (uint8_t)cmd;
    _header[1] = (uint8_t)size;

    if (HAL_UART_Transmit(uart, _header, CONN_HEADER_SIZE, HAL_MAX_DELAY) != HAL_OK) {
        return SEND_FAIL_INIT;
    }

    if (size > 0u) {
        if (HAL_UART_Transmit(uart, (uint8_t *)data, (uint16_t)size, HAL_MAX_DELAY) != HAL_OK) {
            return SEND_FAIL_DATA;
        }
    }

    if (HAL_UART_Transmit(uart, &checksum, 1u, HAL_MAX_DELAY) != HAL_OK) {
        return SEND_FAIL_END;
    }

    return SEND_OK;
}
