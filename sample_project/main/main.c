// #include <stdio.h>
// #include"freertos/FreeRTOS.h"
// #include"freertos/task.h"   
#include"drv_led.h"
#include"drv_uart.h"
#include"drv_ws2812b.h"
#include "esp_err.h"

#define WS2812B_GPIO GPIO_NUM_48

UartConfig uart_config = {
    .uart_num = UART_NUM_1,
    .baud_rate = 115200,
    .tx_pin = GPIO_NUM_17,
    .rx_pin = GPIO_NUM_18,
    .tx_buff_size = UART_BUFF_SIZE,
    .rx_buff_size = UART_BUFF_SIZE
    };
/* UART data handler */
void my_uart_data_handler(uint8_t *data, size_t len, void *user_data);
/**
 * @brief UART data handler
 * @param data 接收的数据 
 * @param len  接收的数据长度
 * @param user_data  用户自定义数据
 * @return none
 */

void my_uart_data_handler(uint8_t *data, size_t len, void *user_data)
{
    printf("UART RX: %s\n", data);
}
void app_main(void)
{
    
    // drv_led_init(LED_GPIO_PIN_SEL);
    led_strip_handle_t ws2812b_strip = ws2812b_init(WS2812B_GPIO);


    // ws2812b_set_pixel(ws2812b_strip, 0, 255, 0, 0);
    while(1)
    {
        ws2812b_set_pixel(ws2812b_strip, 0, 0, 0, 152);
        esp_err_t err = ws2812b_refresh(ws2812b_strip);
        if(err != ESP_OK)
        {
            printf("Error: %s\n", esp_err_to_name(err));
        }
        printf("hello world\n");
        //drv_led_toggle(LED_GPIO_PIN_SEL);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }   
}
