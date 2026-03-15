#ifndef __DRV_KEY_H__
#define __DRV_KEY_H__

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "esp_log.h"

/* 按键事件枚举 */
typedef enum {
    KEY_EVENT_NONE = 0,           // 无事件
    KEY_EVENT_PRESSED,            // 按键按下事件
    KEY_EVENT_RELEASED,           // 按键释放事件
    KEY_EVENT_SINGLE_CLICK,       // 单击事件
    KEY_EVENT_LONG_PRESSED,       // 长按事件
    KEY_EVENT_DOUBLE_CLICK,       // 双击事件
    KEY_EVENT_LONG_PRESS_HOLD,    // 长按保持事件(可选)
} key_event_t;

/* 按键状态枚举 */
typedef enum{
    KEY_STATE_IDLE = 0,           // 空闲状态
    KEY_STATE_PRESSED,            // 按下状态
    KEY_STATE_WAIT_RELEASE,       // 等待释放状态
    KEY_STATE_LONG_PRESS_DETECTED,// 长按已检测状态
    KEY_STATE_DOUBLE_CLICK_WAIT,  // 双击等待状态
    KEY_STATE_LONG_PRESS_HOLD     // 长按持续状态
}key_state_t;
/* 按键句柄类型定义 */
typedef void* key_handle_t;
/* 按键配置参数结构体 */
typedef struct {
    gpio_num_t gpio_num;           // GPIO引脚号
    int active_level;              // 有效电平 (0=低电平有效, 1=高电平有效)
    uint32_t scan_interval_ms;     // 扫描间隔 (毫秒)
    uint32_t long_press_time_ms;   // 长按时间阈值 (毫秒)
    uint32_t double_click_time_ms; // 双击间隔时间阈值 (毫秒)
    bool enable_long_press_hold;   // 是否启用长按持续事件
    uint32_t long_press_hold_interval_ms; // 长按持续事件间隔 (毫秒)
} key_config_t;

/* 按键创建函数 */
key_handle_t drv_key_create(const key_config_t* config);
/* 按键删除函数 */
void drv_key_delete(key_handle_t handle);
/* 获取按键事件函数 */
key_event_t drv_key_get_event(key_handle_t handle);
/* 清除按键事件函数 */
void drv_key_clear_event(key_handle_t handle);
/* 按键扫描任务启动函数 */
esp_err_t drv_key_start_scan_task(uint32_t stack_size, UBaseType_t priority);
/* 按键扫描任务停止函数 */
void drv_key_stop_scan_task(void);



#endif
