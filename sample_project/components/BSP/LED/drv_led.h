#ifndef __DRV_LED_H__
#define __DRV_LED_H__

#include "driver/gpio.h"

#define LED_GPIO_PIN GPIO_NUM_2
#define LED_GPIO_PIN_SEL ((1ULL<<LED_GPIO_PIN))
/* LED 状态枚举 */
enum LED_STATE
{
    RESET,
    SET = !RESET,
};

void drv_led_init(uint64_t gpio_num);

void drv_led_on(uint64_t gpio_num);

void drv_led_off(uint64_t gpio_num);

void drv_led_toggle(uint64_t gpio_num);

#endif