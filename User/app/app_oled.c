#include "main.h"                  // Device header
#include "hal_oled.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"

// 外部变量声明
extern SemaphoreHandle_t oled_mutex;
extern QueueHandle_t xKeyEventQueue;

typedef struct
{
	uint8_t event_id;
	uint8_t count;
}KEY_INFO_T;

enum{
	KEY_2S,
	KEY_15S
};

void OLED1_Task(void *arg)
{
	static uint8_t count;

	while(1)
	{
		if(xSemaphoreTake(oled_mutex, portMAX_DELAY))
		{
			hal_oled_show_string(1, 1, "t1:");
			hal_oled_show_hex(1, 6, count, 3);
			count++;
			xSemaphoreGive(oled_mutex);
			vTaskDelay(100);
		}
	}
}

void app_oled_task(void *arg)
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
