#include "main.h"
#include "hal_led.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "app/app_led.h"
#include "app/defines.h"

static QueueHandle_t xLedcmdQueue = NULL;

void app_led_init(void)
{
    xLedcmdQueue = xQueueCreate(5, sizeof(LED_CMD_E));
}

void LED_SendCmd(LED_CMD_E cmd)
{
    if (xLedcmdQueue != NULL)
    {
        xQueueSend(xLedcmdQueue, &cmd, 0);
    }
}

void app_led_task(void *arg)
{
    (void)arg;
    LED_CMD_E cmd;

    while (1)
    {
        if (xQueueReceive(xLedcmdQueue, &cmd, portMAX_DELAY) == pdTRUE)
        {
			switch (cmd)
        	{
				case LED_ON:
					hal_led2_on();
                    hal_led1_on();
					break;

				case LED_OFF:
					hal_led2_off();
                    hal_led1_off();
					break;

				case LED_BLINK:
					hal_led2_turn();
                    hal_led1_turn();
					break;

				default:
					break;
        }
    }


    }
}

void LED_state_set(DEVICE_STATE_E state)
{
    if (state == DEVICE_ON)
        hal_led1_on();
    else
        hal_led1_off();
}
