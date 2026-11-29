#ifndef APP_UART_H
#define APP_UART_H

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

void app_uart_init(void);
void app_uart_task(void *arg);

#endif
