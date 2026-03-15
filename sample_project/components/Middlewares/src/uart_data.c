#include "uart_data.h"

/**
 * @brief uart任务
 * @param config 传入Uart配置结构体
 * @return 无
 * @note     uart任务函数 需在main函数中调用
 */
void uart_task(const UartConfig *config)
{
    /* 注册uart数据处理函数 */
    drv_uart_register_callback(my_uart_data_handler, NULL);
    /* 初始化uart并且创建uart任务 */
    drv_uart_init_with_queue(config);
}

void my_uart_data_handler(uint8_t *data, uint16_t len, void *arg)
{
    /* 串口数据处理函数 */      
    uart_rx_len = len;
    memcpy(uart_rx_buff, data, len);
    uart_tx_len = len;
    memcpy(uart_tx_buff, data, len);
}