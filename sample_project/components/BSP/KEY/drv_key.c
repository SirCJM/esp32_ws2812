#include "drv_key.h"
#include <stdlib.h>
#include <string.h>


/* 按键参数定义 */
#define DEFAULT_SCAN_INTERVAL_MS    10                 // 默认扫描间隔时间，单位为毫秒
#define DEFAULT_LONG_PRESS_TIME_MS  1000               // 默认长按时间，单位为毫秒
#define DEFAULT_DOUBLE_CLICK_TIME_MS 300               // 默认双击时间，单位为毫秒
#define DEFAULT_LONG_PRESS_HOLD_INTERVAL_MS 500        // 默认长按保持时间，单位为毫秒

/*注册按键事件回调函数*/
typedef void (*key_event_callback_t)(key_handle_t handle, key_event_t event, void* arg);

/* 按键内部结构体 支持链表节点*/
typedef struct key_internal_t{
    gpio_num_t gpio_num;           // 按键GPIO编号
    int active_level;              // 按键有效电平，0表示低电平有效，1表示高电平有效
    key_state_t state;             // 当前按键状态
    key_event_t event;             // 当前按键事件
    uint32_t press_time;           // 按键按下时间戳，单位为毫秒
    uint32_t last_release_time;     // 上次按键释放时间戳，单位为毫秒
    uint32_t last_long_press_hold_time; // 上次长按保持事件时间戳，单位为毫秒
    uint32_t scan_interval_ms;      // 扫描间隔时间，单位为毫秒
    uint32_t long_press_time_ms;   // 长按时间，单位为毫秒
    uint32_t double_click_time_ms; // 双击时间，单位为毫秒
    uint32_t long_press_hold_interval_ms; // 长按保持时间间隔，单位为毫秒
    bool     enable_long_press_hold; // 是否启用长按保持事件
    TimerHandle_t debounce_timer; // 消抖定时器句柄
    bool  is_debouncing;             // 是否正在消抖
    key_event_callback_t event_callback;          // 按键事件回调函数
    void* callback_arg;             // 按键事件回调函数参数 
    struct key_internal_t* next; // 指向下一个按键的指针，形成链表结构
}key_internal_t;

/* 静态全局变量 */
static  key_internal_t* g_key_list = NULL; // 按键链表头指针
static TaskHandle_t g_key_scan_task_handle = NULL; // 按键扫描任务句柄
static bool g_key_scan_task_started = false; // 按键扫描任务是否已经启动
static uint32_t g_tick_count = 0; // 系统滴答计数器，用于按键事件时间戳计算

/* 静态函数声明 */
static void drv_key_GPIO_init(uint64_t gpio_num);// 按键GPIO初始化函数
static void drv_key_scan_task(void* arg); // 按键扫描任务函数
static void debounce_timer_callback(TimerHandle_t timer_handle); // 消抖定时器回调函数
static void process_key_event(key_internal_t* key,uint32_t current_time); // 处理按键事件函数
static void execute_event_callback(key_internal_t* key);    // 执行按键事件回调函数


/** 
 * @brief 初始化按键GPIO
 * @param gpio_num 按键GPIO编号
 * @return None
 * @note 该函数用于初始化按键GPIO。根据传入的GPIO编号，配置GPIO为输入模式，并启用上拉电阻。
 * @attention 该函数必须在调用drv_key_read函数之前调用，以确保按键GPIO已经正确初始化。
 */
static void drv_key_GPIO_init(uint64_t gpio_num)
{
    gpio_config_t io_conf={
        .pin_bit_mask = (1ULL << gpio_num),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    gpio_config(&io_conf);
}
/**
 * @brief 创建按键实例
 * @param config 按键配置参数结构体指针     
 * @return 按键句柄，成功返回按键句柄，失败返回NULL
 * @note 该函数用于创建按键实例。根据传入的按键配置
 * @attention 该函数会根据传入的按键配置参数，创建并初始化一个按键实例。
 *            创建过程中会将按键实例添加到全局按键链表中，并初始化按键GPIO。
 *            调用该函数后，用户可以通过返回的按键句柄来操作该按键实例，例如注册事件回调函数、读取按键状态等。
 */
key_handle_t drv_key_create(const key_config_t* config)
{
    if (config == NULL) {
        return NULL;
    }
    key_internal_t* key = (key_internal_t*)calloc(1, sizeof(key_internal_t));
    if (key == NULL) {
        ESP_LOGE("drv_key_create", "Failed to allocate memory for key handle");
        return NULL;
    }
    /* 按键参数初始化 */
    key->gpio_num                    = config->gpio_num;                //   GPIO编号
    key->active_level                = config->active_level ? 1 : 0;    //   按键电平             0:低电平，1:高电平
    key->state                       = KEY_STATE_IDLE;                  //   初始状态                       
    key->event                       = KEY_EVENT_NONE;                  //   初始事件
    key->scan_interval_ms            = config->scan_interval_ms ? config->scan_interval_ms : DEFAULT_SCAN_INTERVAL_MS; // 默认扫描间隔为10ms
    key->long_press_time_ms          = config->long_press_time_ms ? config->long_press_time_ms : DEFAULT_LONG_PRESS_TIME_MS; // 默认长按时间为1000ms
    key->double_click_time_ms        = config->double_click_time_ms ? config->double_click_time_ms : DEFAULT_DOUBLE_CLICK_TIME_MS; // 默认双击时间为200ms
    key->enable_long_press_hold      = config->enable_long_press_hold;
    key->long_press_hold_interval_ms = config->long_press_hold_interval_ms ? 
                                       config->long_press_hold_interval_ms :
                                       DEFAULT_LONG_PRESS_HOLD_INTERVAL_MS; // 默认长按保持间隔为500ms
    /* 初始化按键GPIO */
    drv_key_GPIO_init(config->gpio_num);         // 按键GPIO初始化
    key->next = g_key_list;                      // 添加到按键链表
    g_key_list = key;                            // 链表头指针指向新创建的按键实例        

    return (key_handle_t)key;
}
/**
 * @brief 删除按键实例
 * @param handle 按键句柄
 * @return None
 * @note 该函数用于删除按键实例。根据传入的按键句柄，从全局按键链表中移除该按键实例，并释放相关资源。
 * @attention 该函数会根据传入的按键句柄，从全局按键链表中删除该按键实例。
 */
void drv_key_delete(key_handle_t handle)
{
    if (handle == NULL) {
        return;
    }
    key_internal_t* key = (key_internal_t*)handle; // 获取按键实例
    key_internal_t* prev = NULL;                   // 上一个按键实例
    key_internal_t* current = g_key_list;          // 当前按键实例
    /* 在链表中查找要删除的按键实例 */
    while (current != NULL) {
        if (current == key) { // 找到要删除的按键实例
            if (prev != NULL) {
                prev->next = current->next; // 将上一个按键实例的next指针指向当前按键实例的下一个实例，跳过当前实例
            }
            else { // 如果要删除的按键实例是链表头
                g_key_list = current->next; // 链表头指针指向下一个按键实例
            }

            // 删除消抖定时器 
            if(key->debounce_timer) { // 如果按键实例有消抖定时器   
                if(xTimerDelete(key->debounce_timer, 0) == pdPASS) {
                    key->debounce_timer = NULL; // 设置按键实例的消抖定时器为NULL
                }
                else {
                    ESP_LOGE("drv_key_delete", "Failed to delete debounce timer");
                }
            }   
            free(key); // 释放按键实例内存
            ESP_LOGI("drv_key_delete", "Deleted key handle");   
            break; // 退出循环
        }
        prev = current; // 更新上一个按键实例
        current = current->next; // 移动到下一个按键实例
    }  
    if (current == NULL)
    {
        ESP_LOGE("drv_key_delete", "Key handle not found");
    }
        
}

/**
 * @brief 获取按键事件
 * @param handle 按键句柄
 * @return 按键事件
 * @note 该函数用于获取按键事件。根据传入的按键句柄，返回对应的按键事件。
 * @attention 该函数会根据传入的按键句柄，返回对应的按键事件。如果按键句柄无效或未找到对应的按键实例，则返回KEY_EVENT_NONE。
 */
key_event_t drv_key_get_event(key_handle_t handle)
{
    if (handle == NULL) {
        return KEY_EVENT_NONE;
    }
    key_internal_t* key = (key_internal_t*)handle; // 获取按键实例
    return key->event; // 返回按键事件
}
/**
 * @brief 清除按键事件
 * @param handle 按键句柄
 * @return None
 * @note 该函数用于清除按键事件。根据传入的按键句柄，将对应的按键事件清除为KEY_EVENT_NONE。
 * @attention 该函数会根据传入的按键句柄，将对应的按键事件清除为KEY_EVENT_NONE。如果按键句柄无效或未找到对应的按键实例，则不会执行任何操作。
 */
void drv_key_clear_event(key_handle_t handle)
{
    if (handle == NULL) {
        return;
    }
    key_internal_t* key = (key_internal_t*)handle; // 获取按键实例
    key->event = KEY_EVENT_NONE; // 清除按键事件
}
/**
 * @brief 启动按键扫描任务
 * @param stack_size 任务栈大小，单位为字节，默认为2048字节
 * @param priority 任务优先级，默认为5  
 * @return  esp_err_t 错误码，成功返回ESP_OK，失败返回相应错误码
 * @note 该函数用于启动按键扫描任务。按键扫描任务会定期扫描所有注册的按键实例，检测按键状态变化，并根据按键事件类型执行相应的处理。
 * @attention 该函数会检查按键扫描任务是否已经启动，如果未启动则创建并启动按键扫描任务。按键扫描任务会一直运行，直到系统重启或调用drv_key_stop_scan_task函数停止任务。
 */
esp_err_t drv_key_start_scan_task(uint32_t stack_size, UBaseType_t priority)
{
    // 检查按键扫描任务是否已经启动
    if (g_key_scan_task_handle != NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if(g_key_scan_task_started) {
        ESP_LOGE("drv_key_start_scan_task", "Key scan task already started");
        return ESP_ERR_INVALID_STATE;
    }
    BaseType_t result = xTaskCreate(drv_key_scan_task,                  // 任务函数
                                    "key_scan",                        // 任务名称
                                    stack_size ? stack_size : 2048,  // 栈大小默认为2048字节
                                    NULL,                            // 任务参数
                                    priority ? priority : 5,          // 优先级默认为5
                                    &g_key_scan_task_handle);         //    任务句柄  
    if (result != pdPASS) {
        ESP_LOGE("drv_key_start_scan_task", "Failed to create key scan task");  
        return ESP_FAIL;
    }
    g_key_scan_task_started = true;
    ESP_LOGI("drv_key_start_scan_task", "Key scan task started");
    return ESP_OK;
}

/**
 * @brief 停止按键扫描任务
 * @param None
 * @return None
 * @note 该函数用于停止按键扫描任务。停止任务后，按键扫描任务将不再运行，需要重新启动才能继续扫描按键状态。
 * @attention 该函数会检查按键扫描任务是否已经启动，如果已启动则停止任务。如果任务未启动，则不会执行任何操作。
 */
void drv_key_stop_scan_task(void)
{
    if (g_key_scan_task_handle != NULL && g_key_scan_task_started) {
        vTaskDelete(g_key_scan_task_handle); // 停止任务
        g_key_scan_task_handle = NULL;       // 清空任务句柄
        g_key_scan_task_started = false;     // 标记任务未启动  
    }
}
/**
 * @brief 注册按键事件回调函数
 * @param handle 按键句柄   
 * @param callback 回调函数
 * @param arg 回调函数参数
 * @return None 
 * @note 该函数用于注册按键事件回调函数。根据传入的按键句柄，注册对应的按键事件回调函数。
 * @attention 该函数会根据传入的按键句柄，注册对应的按键事件回调函数。当按键事件发生时，系统会调用注册的回调函数，并传入相应的参数。如果按键句柄无效或未找到对应的按键实例，则不会执行任何操作。
 */
void drv_key_register_event_cb(key_handle_t handle, key_event_callback_t callback, void* arg)
{ 
    if(handle == NULL) {
        return;
    }
    key_internal_t* key = (key_internal_t*)handle; // 获取按键实例
    key->event_callback = callback; // 注册回调函数
    key->callback_arg = arg; // 设置回调函数参数
}

/**
 * @brief 按键扫描任务函数
 * @param arg 任务参数
 * @return None
 * @note 该函数是按键扫描任务的入口函数。任务会定期扫描所有注册的按键实例，检测按键状态变化，并根据按键事件类型执行相应的处理。 
 * @attention 该函数会检查按键扫描任务是否已经启动，如果未启动则启动任务。任务会定期扫描所有注册的按键实例，并执行相应的按键处理逻辑。
*/
static void drv_key_scan_task(void* arg)
{ 
    const TickType_t scan_period  = pdMS_TO_TICKS(DEFAULT_SCAN_INTERVAL_MS); // 扫描间隔时间，单位为Tick
    while (1)
    {
       key_internal_t* current = g_key_list; // 获取当前按键实例
       uint32_t current_time = xTaskGetTickCount(); // 获取当前系统时间，单位为Tick
       while (current != NULL) // 遍历所有注册的按键实例
       {
           process_key_event(current, current_time); // 处理按键事件
           current = current->next; // 移动到下一个按键实例
       }
       g_tick_count++; // 增加系统滴答计数器
       vTaskDelay(scan_period ); // 延迟一段时间后继续扫描
       
    }  
}
/**
 * @brief 处理按键事件
 * @param key 按键实例指针
 * @param current_time 当前系统时间，单位为Tick
 * @return None
 * @note 该函数用于处理按键事件。根据传入的按键实例和当前系统时间，处理按键事件。
 * @attention 该函数会根据传入的按键实例和当前系统时间，处理按键事件。根据按键状态和事件类型，执行相应的处理逻辑。
 */
static void process_key_event(key_internal_t* key, uint32_t current_time) // 处理按键事件
{
    if(key == NULL || key->is_debouncing) { // 如果按键实例无效或正在消抖，则返回
        return;
    }

    int level = gpio_get_level(key->gpio_num); // 获取按键GPIO电平
    bool is_pressed = (level == key->active_level); // 判断按键是否被按下
    switch (key->state)
    {
    case KEY_STATE_IDLE:                     // 初始状态
        if(is_pressed) { // 如果按键被按下
            key->state = KEY_STATE_PRESSED; // 更新按键状态为按下状态
            key->press_time = current_time; // 记录按键按下时间戳
            key->event = KEY_EVENT_PRESSED; // 设置按键事件为按下事件
            execute_event_callback(key); // 执行按键事件回调函数
        }
        break;
    case KEY_STATE_PRESSED:                   // 按下状态
        if(!is_pressed) {
            // 按键释放，判断是否为单机击事件
            uint32_t press_duration = current_time - key->press_time; 
            if(press_duration >= key->long_press_time_ms / portTICK_PERIOD_MS) { // 如果按键按下持续时间超过长按时间阈值
                // 长按释放
                key->event = KEY_EVENT_LONG_PRESSED; // 设置按键事件为长按事件
                key->state = KEY_STATE_IDLE; // 更新按键状态为初始状态
                execute_event_callback(key); // 执行按键事件回调函数
            }
            else {
                // 单击或者等待双击
                if(current_time - key->last_release_time <= key->double_click_time_ms / portTICK_PERIOD_MS) { // 如果上次按键释放时间与当前时间间隔小于双击时间阈值
                    // 双击事件
                    key->event = KEY_EVENT_DOUBLE_CLICK; // 设置按键事件为双击事件
                    key->state = KEY_STATE_IDLE; // 更新按键状态为初始状态
                    key->last_release_time = 0; // 重置上次按键释放时间戳
                    execute_event_callback(key); // 执行按键事件回调函数
                }
                else {
                    // 单击事件，等待双击
                    key->event = KEY_EVENT_SINGLE_CLICK; // 设置按键事件为单击事件
                    key->state = KEY_STATE_DOUBLE_CLICK_WAIT; // 更新按键状态为等待双击状态
                    key->last_release_time = current_time;
                    execute_event_callback(key); // 执行按键事件回调函数
                }
            }
        }
        else{
            if((current_time - key->press_time) >= key->long_press_time_ms / portTICK_PERIOD_MS) { // 如果按键按下持续时间超过长按时间阈值
                // 长按事件
                key->event = KEY_EVENT_LONG_PRESSED; // 设置按键事件为长按事件
                key->state = KEY_STATE_LONG_PRESS_DETECTED; // 更新按键状态为长按已检测状态
                execute_event_callback(key); // 执行按键事件回调函数
                if(key->enable_long_press_hold) { // 如果启用长按保持事件
                    key->last_long_press_hold_time = current_time; // 记录上次长按保持事件时间戳
                    key->state = KEY_STATE_LONG_PRESS_HOLD; // 更新按键状态为长按持续状态
                }   
                else{
                    key->state = KEY_STATE_WAIT_RELEASE; // 更新按键状态为等待释放状态
                }
            }
        }
        break;
    case KEY_STATE_LONG_PRESS_DETECTED:             // 长按已检测状态
        if(!is_pressed) { 
            key->state = KEY_STATE_IDLE; // 更新按键状态为初始状态  
        }
        break;
    case KEY_STATE_LONG_PRESS_HOLD:                   // 长按持续状态
        if (!is_pressed) {
            key->state = KEY_STATE_IDLE;
        } else {
                // 检查是否需要发送长按持续事件
            if ((current_time - key->last_long_press_hold_time) >= key->long_press_hold_interval_ms) {
                key->event = KEY_EVENT_LONG_PRESS_HOLD;
                key->last_long_press_hold_time = current_time;
                execute_event_callback(key);
            }
        }
        break;
    case KEY_STATE_DOUBLE_CLICK_WAIT:                       // 等待双击状态
        if(is_pressed) { 
            // 第二次按下，进入按下状态
            key->press_time = current_time; // 记录按键按下时间戳
            key->state = KEY_STATE_PRESSED; // 更新按键状态为按下状态
        }
        else {
            // 等待时间超过双击时间阈值，单击事件结束
            if((current_time - key->last_release_time) >= key->double_click_time_ms / portTICK_PERIOD_MS) {
                key->state = KEY_STATE_IDLE; // 更新按键状态为初始状态
               // key->last_release_time = 0; // 重置上次按键释放时间戳
            }
        }
        break;

    default:
        key->state = KEY_STATE_IDLE;
        break;
    }

}
/**
 * @brief 执行按键事件回调函数
 * @param key 按键实例指针  
 * @note 该函数会根据按键状态和事件，调用注册的按键事件回调函数
 *        并将按键状态和事件设置为未处理状态
 * @return 无
 * @attention 该函数必须在按键扫描任务中调用，以确保按键事件能够及时处理并回调给用户。用户在注册按键事件回调函数时，应该确保回调函数的执行时间尽可能短，以避免阻塞按键扫描任务的运行。
 */
static void execute_event_callback(key_internal_t* key) // 执行按键事件回调函数
{
    // 检查按键实例指针是否为空
    if(key==NULL) {
        return;
    }
    if(key->event_callback) { // 如果注册了回调函数
        key->event_callback((key_handle_t)key, key->event, key->callback_arg); // 调用回调函数，并传入按键句柄、按键事件和回调参数
    }
}
/**
 * @brief 消抖定时器回调函数
 * @param timer_handle 定时器句柄
 * @return None
 * @note 该函数会根据按键实例指针，结束按键的消抖状态
 * @attention 该函数必须在按键扫描任务中调用，以确保按键消抖功能能够正常执行。用户在创建按键实例时，可以选择启用消抖功能。          
 *            如果启用消抖功能，当按键状态发生变化时，系统会启动一个消抖定时器，在定时器回调函数中结束按键的消抖状态，从而确保按键事件的准确性和稳定性。
 */
static void debounce_timer_callback(TimerHandle_t timer_handle) // 消抖定时器回调函数
{
    key_internal_t* key = (key_internal_t*)pvTimerGetTimerID(timer_handle); // 获取按键实例指针
    if(key != NULL) { // 如果按键实例指针不为空) {
        key->is_debouncing = false; // 结束按键的消抖状态
        xTimerDelete(key->debounce_timer, 0); // 删除消抖定时器
        key->debounce_timer = NULL; // 将按键实例的消抖定时器句柄设置为NULL     
    }
    
}

