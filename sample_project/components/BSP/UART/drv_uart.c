#include "drv_uart.h"

#define  UART_INTR_RXFIFO_FULL   (0x1 << 0)
#define  UART_INTR_RXFIFO_TOUT   (0x1 << 8)
/* UART接收缓冲区大小 */
uint8_t uart_Rx_buffer[UART_BUFF_SIZE];
/* UART事件队列句柄 */
static QueueHandle_t g_uart_event_queue = NULL;  // UART事件队列句柄
static TaskHandle_t g_uart_event_task_handle = NULL; // UART事件处理任务句柄    
static bool g_uart_initialized = false;   // UART是否已经初始化

/* 注册数据处理回调 */
static drv_uart_data_callback_t g_uart_data_callback = NULL; // 数据处理回调函数
static void* g_uart_data_callback_user_data = NULL;          // 数据处理回调函数的参数

/** 
 * @brief 初始化UART
 * @param config UART配置结构体指针
 * @return None
 * @note 该函数用于初始化UART。根据传入的UART配置结构体，初始化UART并创建UART事件处理任务。
 * @attention 该函数必须在调用drv_uart_register_callback函数之前调用，以确保UART事件处理任务能够正确调用数据处理回调函数。
 */
void drv_uart_init_with_queue(const UartConfig *config)
{

    if(config == NULL || config->uart_num >= UART_NUM_MAX || config->tx_pin >= GPIO_NUM_MAX || config->rx_pin >= GPIO_NUM_MAX) {
        return;
    }
     uart_config_t uart_config = {
        .baud_rate = config->baud_rate,       //  波特率
        .data_bits = UART_DATA_8_BITS,        //数据位: 8 bits
        .parity    = UART_PARITY_DISABLE,     //无奇偶校验
        .stop_bits = UART_STOP_BITS_1,        //停止位: 1 bit
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, // 无硬件流控制
        .rx_flow_ctrl_thresh = 122,     // 硬件流控制阈值，这里设置为122字节，但是未使用
        .source_clk = UART_SCLK_APB };  // UART时钟源选择为APB时钟
        /* 配置UART参数 */
        if(uart_param_config(config->uart_num, &uart_config) != ESP_OK) {
            return;
        }
        /* 设置UART引脚，无硬件流控制 */
        if(uart_set_pin(config->uart_num,   
                        config->tx_pin, 
                        config->rx_pin, 
                        UART_PIN_NO_CHANGE, 
                        UART_PIN_NO_CHANGE) != ESP_OK) { 
            return;
        }
        /* 注册UART驱动 */
        if(uart_driver_install(config->uart_num,      // UART端口号
                               config->rx_buff_size * 2 ,  // 发送缓冲区大小
                               config->tx_buff_size * 2,  // 接收缓冲区大小
                               5,                    // 事件队列长度
                               &g_uart_event_queue,    // 事件队列句柄
                               0) != ESP_OK) {
            ESP_LOGI("drv_uart_init", "Failed to install UART driver");
            return;
        }
        esp_log_level_set("drv_uart_init", ESP_LOG_INFO);        
        uart_clear_intr_status(config->uart_num, UART_INTR_RXFIFO_FULL | UART_INTR_RXFIFO_TOUT);
        // 5. 配置接收超时（256字节需足够超时，避免截断）
        uart_set_rx_timeout(config->uart_num, 100);  // 100ms超时，适配256字节接收
        /* 创建UART事件处理任务*/
        if(xTaskCreate(uart_event_handler_task, 
                    "uart_event_task", 
                    4096,          // 增加到8KB堆栈
                    (void*)config->uart_num, 
                    6,             // 降低优先级
                    &g_uart_event_task_handle) != pdPASS) {

            g_uart_initialized = false;
            uart_driver_delete(config->uart_num);
            return;
        }
        ESP_LOGI("drv_uart_init", "UART initialized successfully");
        uart_enable_rx_intr(config->uart_num);
        g_uart_initialized = true;
       
}


/**
* @brief 注册UART数据接收回调函数
* @param callback 回调函数指针
* @param user_data 用户数据指针
* @return None
* @note 该函数用于注册UART数据接收的回调函数。当接收到UART数据时，会调用该回调函数并传入接收到的数据和数据长度。
* @attention 该函数必须在调用drv_uart_init_with_queue函数之前调用，以确保回调函数在UART事件处理任务中被正确调用。  
*/
void drv_uart_register_callback(drv_uart_data_callback_t callback,void* user_data)
{
    g_uart_data_callback = callback;
    g_uart_data_callback_user_data = user_data;
}
/**  
* @brief UART数据处理函数
* @param data 接收到的数据缓冲区指针
* @param len 接收到的数据长度
* @return None
* @note 该函数用于处理从UART接收的数据。当UART事件处理任务接收到UART_DATA事件时，会调用该函数并传入接收到的数据和数据长度。
            该函数会检查是否已经注册了数据处理回调函数，如果有，则调用回调函数并传入接收到的数据、数据长度以及用户数据参数。
* @attention 该函数不应该直接调用，而是应该在UART事件处理任务中被调用，以确保数据处理回调函数能够正确被调用。
*/
void drv_handle_uart_receive_data(uint8_t* data,size_t len)
{
    if (g_uart_data_callback) {
        /* 处理数据 */
        g_uart_data_callback(data, len, g_uart_data_callback_user_data);
    }
}

/** 
 * @brief UART事件处理任务
 * @param pvParameters 任务参数，这里为UART端口号
 * @return None
 * @note 该任务负责从UART事件队列中接收事件，并根据事件类型进行相应的处理。对于UART_DATA事件，任务会调用uart_read_bytes函数读取接收到的数据，
 *        并将数据传递给drv_handle_uart_receive_data函数进行处理。对于其他事件类型，任务可以根据需要进行相应的处理，例如清空输入缓冲区、记录日志等。
 * @attention 该任务会一直运行，直到UART被释放或系统重启。在释放UART资源时，应该确保该任务已经被删除，以避免访问已释放的资源。
 */
void uart_event_handler_task(void *pvParameters) {
    uart_port_t uart_num = (uart_port_t)pvParameters;
    uart_event_t event;
    while (1) {
        if (!g_uart_initialized) {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        if (xQueueReceive(g_uart_event_queue, &event, portMAX_DELAY)) {
            switch (event.type) {
                case UART_DATA:
                    ESP_LOGI("uart_event_handler_task", "Data received on UART%d", uart_num);
                    int len = uart_read_bytes(uart_num, uart_Rx_buffer, event.size, 100 / portTICK_PERIOD_MS);
                    if (len > 0) {
                        /* Process data here */
                        drv_handle_uart_receive_data(uart_Rx_buffer, len);
                    }
                    break;
                case UART_FIFO_OVF:
                    // Handle FIFO overflow here
                    uart_flush_input(uart_num);
                    break;
                case UART_BUFFER_FULL:
                    // Handle buffer full here
                    break;
                default:
                    break;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}  
/** 
 * @brief UART数据处理回调函数
 * @param data 接收到的数据缓冲区指针
 * @param len 接收到的数据长度
 * @param user_data 用户数据指针（在注册回调函数时传入）
 * @return None
 * @note 这是一个示例数据处理函数，用户可以根据实际需求修改该函数来处理接收到的数据。通常情况下，
 *       用户会在这个函数中解析数据包、执行相应的操作或者将数据传递给其他模块进行处理。
 * @attention 该函数不应该直接调用，而是应该在UART事件处理任务中被调用，以确保数据处理回调函数能够正确被调用。 
 * @attention  这是弱定义函数。自己写的协议解析函数名与my_uart_data_handler必须一致
*/
__attribute__((weak)) void my_uart_data_handler(uint8_t *data, size_t len, void *user_data)
{

}
/** 
 * @brief 发送UART数据
 * @param uart_num UART端口号 其值可以使UART_NUM_0、UART_NUM_1等，具体取决于ESP32的UART端口数量和配置
 * @param data 要发送的数据缓冲区指针
 * @param len 要发送的数据长度 数据长度不能超过UART_BUFF_SIZE（1024字节）
 * @return ESP_OK 表示发送成功，ESP_FAIL 表示发送失败
 * @note 该函数用于通过UART发送数据。在调用该函数之前，必须确保UART已经初始化。
 * @attention 该函数会阻塞当前线程，直到数据发送完成或者超时。
 */
esp_err_t drv_uart_send_data(uart_port_t uart_num, const uint8_t* data, size_t len)
{
    if (!g_uart_initialized) {
        return ESP_FAIL;
    }
    if (len > UART_BUFF_SIZE || data == NULL || uart_num >= UART_NUM_MAX) {
        return ESP_FAIL;
    }
    
    int bytes_written = uart_write_bytes(uart_num, (const char*)data, len);
    if (bytes_written < 0) {
        return ESP_FAIL;
    }
    ESP_LOGI("drv_uart_send_data", "Sent %d bytes on UART%d", bytes_written, uart_num);
    return ESP_OK;
}



/** 
* @brief 释放UART资源
* @param uart_num UART端口号
* @return None
* @note 该函数用于释放UART资源，包括删除UART驱动、删除事件处理任务以及清空相关全局变量。调用该函数后，UART将被标记为未初始化状态，用户需要重新调用drv_uart_init_with_queue函数来重新初始化UART。
* @attention 注意：该函数会删除UART驱动、事件处理任务以及清空全局变量，请确保在释放UART资源之前已经完成所有相关操作。
*/
void drv_uart_deinit(uart_port_t uart_num)
{
    if(g_uart_initialized ) {
        if(uart_driver_delete(uart_num) != ESP_OK)
        {
            ESP_LOGI("drv_uart_deinit", "Failed to delete UART driver");
        }
        /* 删除UART事件处理任务*/
        if(g_uart_event_task_handle) {
            vTaskDelete(g_uart_event_task_handle);
            g_uart_event_task_handle = NULL;
        }
        /* 删除UART事件驱动*/


        if(g_uart_event_queue) {
            vQueueDelete(g_uart_event_queue);
            g_uart_event_queue = NULL;
        }
        /* 标记为未初始化状态，停止事件处理任务 */
        g_uart_initialized = false;
        
        /* 清空全局变量 */
        g_uart_event_queue = NULL;
        g_uart_event_task_handle = NULL;
        g_uart_data_callback = NULL;
        g_uart_data_callback_user_data = NULL;

        ESP_LOGI("drv_uart_deinit", "UART deinitialized successfully");

    }
}