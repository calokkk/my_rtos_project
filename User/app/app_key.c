#include "main.h"                  // Device header
#include "hal_key.h"
#include "hal_oled.h"
#include "hal_uart.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "timers.h"
#include "app/isr.h"
#include "app/app_alarm.h"

static void app_key_task(void *arg);

#define BTN_SHORT_PRESS_TIME        500
#define BTN_LONG_PRESS_TIME         5000
#define BTN_LONG_LONG_PRESS_TIME    10000

typedef enum {
    BTN_IDLE,
    BTN_PRESSED,
    BTN_PRESSED_LONG,
    BTN_PRESSED_LONG_LONG,
} BTN_STATE_E;

static uint8_t      btn_state      = BTN_IDLE;
static uint8_t      btn_last_state = 0;
static TimerHandle_t btn_debounce_timer = NULL;
static TimerHandle_t btn_state_timer    = NULL;
static TaskHandle_t btn_task_handler = NULL;

static inline uint8_t hal_gpio_read(void)
{
    return HAL_GPIO_ReadPin(KEY_1_GPIO_Port, KEY_1_Pin);
}

static void key_short_press()
{
    hal_uart_printf("[Key] short press\r\n");
    Alarm_SendEvent(ALARM_EVT_KEY1_SHORT);
}

static void key_long_press()
{

}

static void key_long_long_press()
{

}

static void key_state_handler(TimerHandle_t xTimer)
{
    (void)xTimer;
    switch (btn_state)
    {
        case BTN_IDLE:
            btn_state = BTN_PRESSED;
            key_short_press();
            xTimerChangePeriod(btn_state_timer,
                               pdMS_TO_TICKS(BTN_LONG_PRESS_TIME - BTN_SHORT_PRESS_TIME),
                               0);
            break;

        case BTN_PRESSED:
            btn_state = BTN_PRESSED_LONG;
            key_long_press();
            xTimerChangePeriod(btn_state_timer,
                               pdMS_TO_TICKS(BTN_LONG_LONG_PRESS_TIME - BTN_LONG_PRESS_TIME),
                               0);
            break;

        case BTN_PRESSED_LONG:
            btn_state = BTN_PRESSED_LONG_LONG;
            key_long_long_press();
            xTimerStop(btn_state_timer, 0);
            break;

        case BTN_PRESSED_LONG_LONG:
            break;

        default:
            break;
    }
}

static void btn_debounce_handler(TimerHandle_t xTimer)
{
    (void)xTimer;
    if (hal_gpio_read() == btn_last_state)
    {
        if (btn_last_state == 0)
        {
            btn_state = BTN_IDLE;
            xTimerChangePeriod(btn_state_timer, pdMS_TO_TICKS(BTN_SHORT_PRESS_TIME), 0);
            xTimerStart(btn_state_timer, 0);
        }
        else
        {
            xTimerStop(btn_state_timer, 0);
            btn_state = BTN_IDLE;
        }
    }
}

static void key_isr_handler(uint8_t key_num, uint8_t state)
{
    (void)key_num;
    btn_last_state = state;
    xTimerStartFromISR(btn_debounce_timer, NULL);
}

void app_key_init(void)
{
    btn_state      = BTN_IDLE;
    btn_last_state = hal_gpio_read();

    if(btn_debounce_timer == NULL)
    {
        btn_debounce_timer = xTimerCreate("BtnDebounce",
                                          pdMS_TO_TICKS(50),
                                          pdFALSE,
                                          NULL,
                                          btn_debounce_handler);

        if(btn_debounce_timer == NULL)
        {
            hal_uart_printf("btn debounce timer create failed");
            return;
        }
    }

    if(btn_state_timer == NULL)
    {
        btn_state_timer = xTimerCreate("BtnState",
                                       pdMS_TO_TICKS(BTN_SHORT_PRESS_TIME),
                                       pdFALSE,
                                       NULL,
                                       key_state_handler);
        
        if(btn_state_timer == NULL)
        {
            hal_uart_printf("btn state timer create failed");
            return;
        }
    }


    if(btn_task_handler == NULL)
    {
        xTaskCreate(app_key_task, "key_task", 256, NULL, 1, &btn_task_handler);
    }

    key_exti_callback_register(key_isr_handler);
}


static void app_key_task(void *arg)
{
    (void)arg;

    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
