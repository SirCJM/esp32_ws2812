#ifndef __DRV_UART_H__
#define __DRV_UART_H__
#ifdef __cplusplus  
extern "C" {  
#endif
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "driver/uart_select.h"
#include "driver/gpio.h"
#include "esp_log.h"

#define UART_BUFF_SIZE 1024

typedef struct {
    uart_port_t uart_num;
    uint32_t baud_rate;
    gpio_num_t tx_pin;
    gpio_num_t rx_pin;
    uint32_t tx_buff_size;
    uint32_t rx_buff_size;
} UartConfig;
/*回调函数类型定义*/
typedef void (* drv_uart_data_callback_t)(uint8_t* data,size_t len,void* user_data);

/* 注册数据接收回调函数*/
void drv_uart_register_callback(drv_uart_data_callback_t callback,void* user_data);
/*在事件处理任务中的数据处理部分调用*/
void drv_handle_uart_receive_data(uint8_t* data,size_t len);

/* 数据处理函数 */
__attribute__((weak)) void my_uart_data_handler(uint8_t *data, size_t len, void *user_data);
/* UART事件处理任务 */
void uart_event_handler_task(void *pvParameters);
/* 初始化UART及创建事件处理任务 */
void drv_uart_init_with_queue(const UartConfig *config);
/* 释放UART资源 */
void drv_uart_deinit(uart_port_t uart_num);


#ifdef __cplusplus  
}  
#endif

#endif // __DRV_UART_H__