#include "main.h"
#include "hal_buzzer.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "timers.h"
#include "app/app_buzzer.h"
#include "global_task.h"

#define BUZZER_TIMER_PERIOD_MS  100

static QueueHandle_t xBuzzerCmdQueue = NULL;
static TaskHandle_t xBuzzerTaskHandler = NULL;
static TimerHandle_t xBuzzerTimer = NULL;

static BUZZER_CMD_E buzzer_mode = BUZZER_CMD_OFF;

void app_buzzer_timer_handler(TimerHandle_t timer)
{
    (void)timer;

    if (buzzer_mode == BUZZER_CMD_BEEP_ALARM)
    {
        hal_buzzer_toggle();
    }
    else if (buzzer_mode == BUZZER_CMD_BEEP_ONCE)
    {
        hal_buzzer_off();
        buzzer_mode = BUZZER_CMD_OFF;
        xTimerStop(xBuzzerTimer, 0);
    }
}

void app_buzzer_init(void)
{
    if(xBuzzerCmdQueue == NULL)
    {
        xBuzzerCmdQueue = xQueueCreate(5, sizeof(BUZZER_CMD_E));

        if(xBuzzerCmdQueue == NULL)
        {
            hal_uart_printf("buzzer queue create failed");
        }
    }

    if(xBuzzerTaskHandler == NULL)
    {
        xTaskCreate(app_buzzer_task, "Buzzer", 256, NULL, 2, &xBuzzerTaskHandler);

        if(xBuzzerTaskHandler == NULL)
        {
            hal_uart_printf("buzzer task create failed");
        }
    }

    if(xBuzzerTimer == NULL)
    {
        xBuzzerTimer = xTimerCreate("buzzer_timer",
                                    pdMS_TO_TICKS(BUZZER_TIMER_PERIOD_MS),
                                    pdTRUE, NULL, app_buzzer_timer_handler);

        if(xBuzzerTimer == NULL)
        {
            hal_uart_printf("buzzer timer create failed");
        }
    }
}

void Buzzer_SendCmd(BUZZER_CMD_E cmd)
{
    if (xBuzzerCmdQueue != NULL)
    {
        xQueueSend(xBuzzerCmdQueue, &cmd, 0);
    }
}

void app_buzzer_task(void *arg)
{
    (void)arg;
    BUZZER_CMD_E cmd;

    while (1)
    {
        if (xQueueReceive(xBuzzerCmdQueue, &cmd, portMAX_DELAY) == pdTRUE)
        {
            buzzer_mode = cmd;

            switch (cmd)
            {
                case BUZZER_CMD_OFF:
                    xTimerStop(xBuzzerTimer, 0);
                    hal_buzzer_off();
                    break;

                case BUZZER_CMD_ON:
                    xTimerStop(xBuzzerTimer, 0);
                    hal_buzzer_on();
                    break;

                case BUZZER_CMD_BEEP_ALARM:
                    hal_buzzer_toggle();
                    xTimerReset(xBuzzerTimer, 0);
                    break;

                case BUZZER_CMD_BEEP_ONCE:
                    hal_buzzer_on();
                    xTimerReset(xBuzzerTimer, 0);
                    break;

                default:
                    break;
            }
        }
    }
}

void Buzzer_msg_send(BUZZER_CMD_E cmd)
{
    GLOBAL_TASK_MSG_T msg;

    msg.mod_id  = SUBMOD_ID_AUDIO;
    msg.ptr     = NULL;
    msg.param1  = 0;
    msg.param2  = (uint16_t)cmd;
    msg.param3  = 0;
    global_normal_task_send_msg(&msg);
}

