#include "main.h"
#include "hal_oled.h"
#include "hal_led.h"
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"
#include "app/app_led.h"
#include "global_task.h"
#include "display.h"

#define LED_BLINK_PERIOD_MS  1000

static TimerHandle_t led_blink_timer = NULL;
static void submod_display_msg_handler(void *ptr, uint16_t sub_dev, uint16_t event_id, uint16_t status);

static void led_blink_timer_cb(TimerHandle_t timer)
{
    (void)timer;
    hal_led1_turn();
    hal_led2_turn();
}

typedef void (*display_fn)(uint16_t param1, uint16_t param2, uint16_t param3);

void submod_display_init(void)
{
    global_task_submod_callback_register(SUBMOD_ID_DISPLAY, submod_display_msg_handler);
}

static void oled_msg_handler(uint16_t event_id, uint16_t status, void *ptr)
{
    uint8_t line, col;

    line = (status >> 4) & 0x0f;
    col  = status & 0x0f;

    switch(event_id)
    {
        case OLED_SHOW_STRING:
            hal_oled_show_string(line, col, (char *)ptr);
            break;

        case OLED_SHOW_NUMBER:
            /* ptr 指向数值变量(静态/全局存储期)，固定显示1位 */
            hal_oled_show_num(line, col, *(uint8_t *)ptr, 1);
            break;

        case OLED_SHOW_CLEAR:
            hal_oled_clear();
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
            hal_led1_on();
            hal_led2_on();
            break;

        case LED_OFF:
            if(led_blink_timer != NULL)
            {
                xTimerStop(led_blink_timer, 0);
            }
            hal_led1_off();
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

static void submod_display_msg_handler(void *ptr, uint16_t sub_dev, uint16_t event_id, uint16_t status)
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
