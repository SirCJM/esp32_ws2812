#ifndef __DRV_WS2812B_H__
#define __DRV_WS2812B_H__ 
#ifdef __cplusplus
extern "C" {
#endif 
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"
#include "esp_log.h"
#include "esp_err.h" 
#include "driver/gpio.h"

#define LED_STRIP_USE_DMA  0

#if LED_STRIP_USE_DMA
// 灯珠数量
#define LED_STRIP_LED_COUNT 1
#define LED_STRIP_MEMORY_BLOCK_WORDS 1024 // 这决定了 DMA 块大小
#else
// 灯珠数量
#define LED_STRIP_LED_COUNT 1
#define LED_STRIP_MEMORY_BLOCK_WORDS 0 // 让驱动程序自动选择合适的内存块大小
#endif // LED_STRIP_USE_DMA

// 10MHz 分辨率，1 个刻度 = 0.1 微秒（灯带需要高分辨率）
#define LED_STRIP_RMT_RES_HZ  (10 * 1000 * 1000)   


led_strip_handle_t ws2812b_init(gpio_num_t gpio_num);

void ws2812b_set_pixel(led_strip_handle_t strip_handle, uint32_t index, uint32_t red, uint32_t green, uint32_t blue);
esp_err_t ws2812b_refresh(led_strip_handle_t strip);    
#ifdef __cplusplus
}
#endif

#endif // __DRV_WS2812B_H__