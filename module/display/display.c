#include "main.h"
#include "hal_oled.h"
#include "hal_led.h"
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"
#include "app/app_led.h"

#define LED_BLINK_PERIOD_MS  1000

static TimerHandle_t led_blink_timer = NULL;

static void led_blink_timer_cb(TimerHandle_t timer)
{
    (void)timer;
    hal_led2_turn();
}

typedef enum{
    SUBMOD_ID_DISPLAY = 0,
    SUBMOD_ID_AUDIO,
    SUBMOD_ID_NETWORK,
    SUBMOD_ID_MAX
}SUBMOD_ID_E;

void global_task_submod_callback_register(SUBMOD_ID_E submod_id,
                                          void (*func)(void *, uint16_t, uint16_t, uint16_t));

void submod_display_msg_handler(void *ptr, uint16_t sub_dev, uint16_t event_id, uint16_t status);

typedef enum{
    DISPLAY_SUB_DEV_ID_OLED,
    DISPLAY_SUB_DEV_ID_LED,
    DISPLAY_SUB_DEV_ID_MAX
}DISPLAY_SUB_DEV_ID_E;

typedef enum{
    OLED_SHOW_STRING,
    OLED_SHOW_NUMBER,
    OLED_SHOW_CLEAR,
    OLED_SHOW_IMAGE,
}OLED_SHOW_E;

typedef void (*display_fn)(uint16_t param1, uint16_t param2, uint16_t param3);

void submod_display_init(void)
{
    global_task_submod_callback_register(SUBMOD_ID_DISPLAY, submod_display_msg_handler);
}

static void oled_msg_handler(uint16_t event_id, uint16_t status, void *ptr)
{
    switch(event_id)
    {
        case OLED_SHOW_STRING:
            hal_oled_show_string(1,1, (char *)ptr);
            break;

        case OLED_SHOW_NUMBER:
            break;

        case OLED_SHOW_CLEAR:
            break;

        case OLED_SHOW_IMAGE:
            break;

        default:
            break;
    }
}

static void led_msg_handler(uint16_t event_id, uint16_t status)
{
    switch(event_id)
    {
        case LED_ON:
            if(led_blink_timer != NULL)
            {
                xTimerStop(led_blink_timer, 0);
            }
            hal_led2_on();
            break;

        case LED_OFF:
            if(led_blink_timer != NULL)
            {
                xTimerStop(led_blink_timer, 0);
            }
            hal_led2_off();
            break;

        case LED_BLINK:
            if(led_blink_timer == NULL)
            {
                led_blink_timer = xTimerCreate("led_blink",
                                               pdMS_TO_TICKS(LED_BLINK_PERIOD_MS),
                                               pdTRUE, NULL, led_blink_timer_cb);
            }

            if(led_blink_timer == NULL)
            {
                break;
            }

            xTimerStart(led_blink_timer, 0);
            break;

        default:
            break;
    }
}

void submod_display_msg_handler(void *ptr, uint16_t sub_dev, uint16_t event_id, uint16_t status)
{
    switch (sub_dev)
    {
    case DISPLAY_SUB_DEV_ID_OLED:
        oled_msg_handler(event_id, status, ptr);
        break;

    case DISPLAY_SUB_DEV_ID_LED:
        led_msg_handler(event_id, status);
        break;

    default:
        break;
    }
}
