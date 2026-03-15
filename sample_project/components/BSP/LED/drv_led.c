#include "drv_led.h"
/**
 * @brief LED GPIO初始化
 * 
 * @param gpio_num  LED GPIO引脚的位掩码，例如(1ULL << GPIO_NUM_2)  
 * @return None
 * @note 该函数用于初始化LED GPIO引脚。它配置指定的GPIO引脚为输入输出模式，并禁用上下拉电阻。调用该函数后，用户可以使用drv_led_on、drv_led_off和drv_led_toggle函数来控制LED的状态。
 */
void drv_led_init(uint64_t gpio_num)
{
    gpio_config_t io_conf;
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_INPUT_OUTPUT;
    io_conf.pin_bit_mask = gpio_num;
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_config(&io_conf);
}

/* @brief 关闭LED
 * 
 * @param gpio_num  LED GPIO引脚的位掩码，例如(1ULL << GPIO_NUM_2)  
 * @return None
 * @note 该函数用于关闭LED。它将指定GPIO引脚的电平设置为RESET（通常为低电平），从而关闭连接到该引脚的LED。
 */
void drv_led_off(uint64_t gpio_num)
{
    gpio_set_level(gpio_num, RESET);
}

/* @brief 打开LED
 * 
 * @param gpio_num  LED GPIO引脚的位掩码，例如(1ULL << GPIO_NUM_2)  
 * @return None
 * @note 该函数用于打开LED。它将指定GPIO引脚的电平设置为SET（通常为高电平），从而打开连接到该引脚的LED。
 */
void drv_led_on(uint64_t gpio_num)
{
    gpio_set_level(gpio_num, SET);
}   
/* @brief 切换LED状态
 * 
 * @param gpio_num  LED GPIO引脚的位掩码，例如(1ULL << GPIO_NUM_2)  
 * @return None
 * @note 该函数用于切换LED的状态。它首先读取指定GPIO引脚的当前电平，然后将电平设置为相反的值，从而实现LED的开关切换。
 */
void drv_led_toggle(uint64_t gpio_num)
{
    int level = gpio_get_level(gpio_num);
    gpio_set_level(gpio_num, !level);
}