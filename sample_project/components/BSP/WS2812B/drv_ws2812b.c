#include "drv_ws2812b.h"


/**
 * @brief 初始化WS2812B LED灯带驱动
 * @return 返回LED灯带驱动的句柄，供后续操作使用
 * @note 该函数负责配置LED灯带的GPIO引脚、LED数量、DMA使用等参数，并创建LED灯带对象。
 *       可以根据需要修改GPIO引脚、LED数量和DMA使用等参数。
 */
led_strip_handle_t ws2812b_init(gpio_num_t gpio_num)
{ 
    /* LED灯带配置 */
    led_strip_config_t config = {
        .strip_gpio_num = gpio_num, // LED灯带数据线连接的GPIO引脚
        .max_leds = LED_STRIP_LED_COUNT, // LED灯带中的LED数量
        .led_model = LED_MODEL_WS2812, // LED灯带型号
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB, // LED灯带的颜色顺序：GRB
        .flags = {
            .invert_out = false, // 不反转输出信号
        }
    };

    /* RMT配置 */
    led_strip_rmt_config_t rmt_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT, // RMT时钟源
        .resolution_hz = LED_STRIP_RMT_RES_HZ, // RMT计数器时钟频率
        .mem_block_symbols = LED_STRIP_MEMORY_BLOCK_WORDS, // RMT通道使用的内存块大小
        .flags = {
            .with_dma = LED_STRIP_USE_DMA, // 是否使用DMA来传输数据
        }
    };

    led_strip_handle_t led_strip;
    /* 创建LED灯带对象 */
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&config, &rmt_config,&led_strip));
    ESP_LOGI("WS2812B", "LED strip object created successfully");
    return led_strip;

    
}

void ws2812b_set_pixel(led_strip_handle_t strip, uint32_t index, uint32_t red, uint32_t green, uint32_t blue)
{
    led_strip_set_pixel(strip, index, red, green, blue);
    led_strip_refresh(strip);
}

esp_err_t ws2812b_refresh(led_strip_handle_t strip)
{
    return led_strip_refresh(strip);
}