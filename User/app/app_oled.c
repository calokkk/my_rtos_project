#include "main.h"                  // Device header
#include "hal_oled.h"
#include "hal_uart.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"

static void app_oled_task(void *arg);

/* oled_mutex 供 app_uart / app_oled 两个模块共用，故保持全局可见 */
SemaphoreHandle_t oled_mutex = NULL;
static QueueHandle_t xKeyEventQueue = NULL;
static TaskHandle_t xOledTaskHandler = NULL;

typedef struct
{
	uint8_t event_id;
	uint8_t count;
}KEY_INFO_T;

enum{
	KEY_2S,
	KEY_15S
};

void app_oled_init(void)
{
#if 0
    if(oled_mutex == NULL)
    {
        oled_mutex = xSemaphoreCreateMutex();
        if(oled_mutex == NULL)
        {
            hal_uart_printf("oled mutex create failed");
        }
    }

    if(xKeyEventQueue == NULL)
    {
        xKeyEventQueue = xQueueCreate(10, sizeof(KEY_INFO_T));
        if(xKeyEventQueue == NULL)
        {
            hal_uart_printf("key event queue create failed");
        }
    }

    if(xOledTaskHandler == NULL)
    {
        xTaskCreate(app_oled_task, "oled", 256, NULL, 1, &xOledTaskHandler);
        if(xOledTaskHandler == NULL)
        {
            hal_uart_printf("oled task create failed");
        }
    }
#endif
}

static void app_oled_task(void *arg)
{
	KEY_INFO_T event;

	hal_oled_show_string(1, 1, "cz dog");
	while(1)
	{
		if(xQueueReceive(xKeyEventQueue, &event, portMAX_DELAY))
		{
			switch (event.event_id)
			{
			case KEY_2S:
				hal_oled_show_string(1, 1, "press 2s:");
				hal_oled_show_num(1, 12, event.count, 3);
				break;

			case KEY_15S:
				hal_oled_show_string(2, 1, "press 15s:");
				hal_oled_show_num(2, 12, event.count, 3);
				break;

			default:
				break;
			}
		}
	}
}
