#ifndef SERIAL_CONN_H
#define SERIAL_CONN_H

#include <stddef.h>
#include <stdint.h>
#include "stm32f0xx_hal.h"

#define MAX_PACKET_SIZE 32u
#define CONN_HEADER_SIZE 2u
#define CONN_MIN_TIMEOUT 100u
#define CONN_MAX_TIMEOUT 1000u

typedef enum {
    STATUS_OK = 0x00,
    ERR_OVERFLOW = 0x01,
    ERR_UNDERFLOW = 0x02,
    ERR_INVALID_CMD = 0x03,
    ERR_INVALID_SIZE = 0x04,
    ERR_CHECKSUM = 0x05,
} ProtocolStatus;

typedef enum {
    SEND_OK = 0x80,
    SEND_FAIL_INIT,
    SEND_FAIL_DATA,
    SEND_FAIL_END,
} SendStatus;

typedef enum {
    RECEIVE_OK = 0x70,
    RECEIVE_FAIL_INIT,
    RECEIVE_FAIL_DATA,
    RECEIVE_FAIL_END,
} ReceiveStatus;

typedef enum {
    CMD_PUSH = 0x01,
    CMD_POP = 0x02,
    CMD_GET_SIZE = 0x03,
    CMD_GET_MAX_SIZE = 0x04,
    CMD_CLEAR = 0x05,
    CMD_GET_STATS = 0x06,
    CMD_ENERGY_BURN = 0x07,
} SerialCommand;

ReceiveStatus receive_packet(UART_HandleTypeDef *uart, SerialCommand *cmd, size_t *size, uint8_t data[]);
SendStatus send_packet(UART_HandleTypeDef *uart, SerialCommand cmd, size_t size, const uint8_t data[]);

#endif
