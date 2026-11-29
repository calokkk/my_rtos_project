#include "main.h"                  // Device header
#include "hal_uart.h"
#include "hal_led.h"
#include "hal_oled.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"
#include "defines.h"
#include "app/app_led.h"
#include "app/app_buzzer.h"
#include "app/app_alarm.h"
#include <string.h>  // for memcpy

static void app_uart_task(void *arg);
#define BUF_SIZE_MAX    64
// 外部变量声明
extern SemaphoreHandle_t oled_mutex;

// 队列句柄
QueueHandle_t xUartQueue;
TaskHandle_t xUartTaskHandler = NULL;
// 定义UART命令
#define CMD_LED_ON    0x01
#define CMD_LED_OFF   0x02

void uart_frame_data_handler(uint8_t *buf, uint8_t len)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    if(xUartQueue != NULL)
    {
        if(xQueueSendFromISR(xUartQueue, buf, &xHigherPriorityTaskWoken)!= pdPASS)
        {
            
        }
    }
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

void app_uart_init()
{
    if(xUartQueue == NULL)
    {
        xUartQueue = xQueueCreate(6, sizeof(uint8_t)*BUF_SIZE_MAX);   /* 6×64B，释放堆余量 */
        if(xUartQueue == NULL)
        {
            hal_uart_printf("uart queue create failed");
        }
    }

    if(xUartTaskHandler == NULL)
    {
        xTaskCreate(app_uart_task, "Uart", 384, NULL, 1, &xUartTaskHandler);

        if(xUartTaskHandler == NULL)
        {
            hal_uart_printf("uart task create failed");
        }
    }

    uart_frame_cb_register(uart_frame_data_handler);
}

static void app_uart_task(void *arg)
{
    u8 buf[64];
    DEVICE_ID_E dev_id = (DEVICE_ID_E)0;
    DEVICE_STATE_E dev_state = (DEVICE_STATE_E)0;

    while(1)
    {
        // 接收队列数据
        if(xQueueReceive(xUartQueue, buf, portMAX_DELAY))
        {
            /* 报警期间：告警状态机独占 LED/OLED/蜂鸣器，远程控制与界面刷新全部避让 */
            if(Alarm_GetMode() == ALARM_MODE_ALARM)
            {
                continue;
            }

            hal_uart_printf("Recv frame: ");
            for (u8 i = 0; i < buf[1]; i++)
            {
                hal_uart_printf("0x%02x ", buf[i]);
            }
            hal_uart_printf("\r\n");

            dev_id = (DEVICE_ID_E)buf[2];
            dev_state = (DEVICE_STATE_E)buf[3];

            // 解析命令
            switch(dev_id)
            {
                case DEVICE_LED:
                    LED_state_set(dev_state);
                    // app_net_comm_trigger_report();
                    app_net_comm_trigger_get(0);
                    if(xSemaphoreTake(oled_mutex, portMAX_DELAY))
                    {
                        hal_oled_show_string(1, 1, dev_state ? "LED:on " : "LED:off");
                        xSemaphoreGive(oled_mutex);
                    }
                    break;

                case DEVICE_BUZZER:
                    Buzzer_msg_send(dev_state ? BUZZER_CMD_ON : BUZZER_CMD_OFF);
                    if(xSemaphoreTake(oled_mutex, portMAX_DELAY))
                    {
                        hal_oled_show_string(1, 1, dev_state ? "Buz:on " : "Buz:off");
                        xSemaphoreGive(oled_mutex);
                    }
                    break;

                default:
                    if(xSemaphoreTake(oled_mutex, portMAX_DELAY))
                    {
                        hal_oled_show_string(1, 1, "Unknown cmd");
                        xSemaphoreGive(oled_mutex);
                    }
                    break;
            }
            
            // 在OLED上显示接收到的数据
            if(xSemaphoreTake(oled_mutex, portMAX_DELAY))
            {
                hal_oled_show_string(4, 1, "Data:");
                for(u8 i = 0; i < buf[1]; i++)
                {
                    hal_oled_show_hex(4, 6 + i * 2, buf[i], 2);
                }
                xSemaphoreGive(oled_mutex);
            }
        }
    }
}

