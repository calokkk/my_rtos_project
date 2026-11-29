#ifndef APP_LED_H
#define APP_LED_H

#include "FreeRTOS.h"
#include "queue.h"

typedef enum
{
    LED_ON,
    LED_OFF,
    LED_BLINK,
}LED_CMD_E;

void app_led_init(void);
void LED_SendCmd(LED_CMD_E cmd);
void LED_state_set(uint8_t state);

#endif
