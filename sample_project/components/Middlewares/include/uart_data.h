#ifndef __UART_DATA_H__
#define __UART_DATA_H__

#include "drv_uart.h"

extern uint8_t uart_rx_buff[UART_BUFF_SIZE];
extern uint8_t uart_tx_buff[UART_BUFF_SIZE];

extern uint16_t uart_rx_len;
extern uint16_t uart_tx_len;

void uart_task(const UartConfig *config);
void my_uart_data_handler(uint8_t *data, uint16_t len, void *arg);
#endif  