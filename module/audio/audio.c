#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"
#include "hal_buzzer.h"
#include "hal_uart.h"
#include "app/app_buzzer.h"
#include "global_task.h"
#include "audio.h"

#define BUZZER_TIMER_PERIOD_MS  100

static TimerHandle_t xBuzzerTimer = NULL;
static BUZZER_CMD_E buzzer_mode = BUZZER_CMD_OFF;

static void buzzer_timer_handler(TimerHandle_t timer)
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

static void audio_msg_handler(void *ptr, uint16_t param1, uint16_t param2, uint16_t param3)
{
    (void)ptr;
    (void)param1;
    (void)param3;

    BUZZER_CMD_E cmd = (BUZZER_CMD_E)param2;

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

void audio_init(void)
{
    global_task_submod_callback_register(SUBMOD_ID_AUDIO, audio_msg_handler);

    if(xBuzzerTimer == NULL)
    {
        xBuzzerTimer = xTimerCreate("buzzer_timer",
                                    pdMS_TO_TICKS(BUZZER_TIMER_PERIOD_MS),
                                    pdTRUE, NULL, buzzer_timer_handler);
        if(xBuzzerTimer == NULL)
        {
            hal_uart_printf("buzzer timer create failed\n");
        }
    }
}
