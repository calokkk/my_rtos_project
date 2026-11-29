#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "hal_uart.h"
#include "global_task.h"


#define HIGH_PRIORITY   2
#define NORMAL_PRIORITY 1
#define LOW_PRIORITY    0
#define GLOBAL_TASK_STACK_SIZE  256

#define GLOBAL_TASK_QUEUE_LENGTH 5

static TaskHandle_t normalGlobalTaskHandler = NULL;
static TaskHandle_t highGlobalTaskHandler = NULL;
static TaskHandle_t lowGlobalTaskHandler = NULL;

static QueueHandle_t normalGlobalQueue = NULL;
static QueueHandle_t highGlobalQueue = NULL;
static QueueHandle_t lowGlobalQueue = NULL;

static uint8_t normal_msg_cnt;
static uint8_t high_msg_cnt;
static uint8_t low_msg_cnt;

static global_func_cb_t submod_func[SUBMOD_ID_MAX] = {NULL};

void global_task_submod_callback_register(SUBMOD_ID_E submod_id, global_func_cb_t func)
{
    if(submod_id >= SUBMOD_ID_MAX)
    {
        hal_uart_printf("register fn fail\n");
        return;
    }

    submod_func[submod_id] = func;
}

static void global_normal_task(void *pvParameters)
{
    (void)pvParameters;
    GLOBAL_TASK_MSG_T msg;

    while (1)
    {
        if(xQueueReceive(normalGlobalQueue, &msg, portMAX_DELAY) == pdPASS)
        {
            normal_msg_cnt--;
            if(msg.mod_id < SUBMOD_ID_MAX && submod_func[msg.mod_id] != NULL)
            {
                submod_func[msg.mod_id](msg.ptr, msg.param1, msg.param2, msg.param3);
            }
        }
    }
}

static void global_high_task(void *pvParameters)
{
    (void)pvParameters;
    GLOBAL_TASK_MSG_T msg;

    while (1)
    {
        if(xQueueReceive(highGlobalQueue, &msg, portMAX_DELAY) == pdPASS)
        {
            high_msg_cnt--;
            if(msg.mod_id < SUBMOD_ID_MAX && submod_func[msg.mod_id] != NULL)
            {
                submod_func[msg.mod_id](msg.ptr, msg.param1, msg.param2, msg.param3);
            }
        }
    }
}

static void global_low_task(void *pvParameters)
{
    (void)pvParameters;
    GLOBAL_TASK_MSG_T msg;

    while (1)
    {
        if(xQueueReceive(lowGlobalQueue, &msg, portMAX_DELAY) == pdPASS)
        {
            low_msg_cnt--;
            if(msg.mod_id < SUBMOD_ID_MAX && submod_func[msg.mod_id] != NULL)
            {
                submod_func[msg.mod_id](msg.ptr, msg.param1, msg.param2, msg.param3);
            }
        }
    }
}

void global_task_init(void)
{
    if(normalGlobalQueue == NULL)
    {
        normalGlobalQueue = xQueueCreate(GLOBAL_TASK_QUEUE_LENGTH, sizeof(GLOBAL_TASK_MSG_T));
    }

    if(highGlobalQueue == NULL)
    {
        highGlobalQueue = xQueueCreate(GLOBAL_TASK_QUEUE_LENGTH, sizeof(GLOBAL_TASK_MSG_T));
    }

    if(lowGlobalQueue == NULL)
    {
        lowGlobalQueue = xQueueCreate(GLOBAL_TASK_QUEUE_LENGTH, sizeof(GLOBAL_TASK_MSG_T));
    }

    if(normalGlobalQueue == NULL || highGlobalQueue == NULL || lowGlobalQueue == NULL)
    {
        hal_uart_printf("create global queue failed\n");
        return;
    }

    if(normalGlobalTaskHandler == NULL)
    {
        if(xTaskCreate(global_normal_task, "global_normal_task", GLOBAL_TASK_STACK_SIZE, NULL, NORMAL_PRIORITY, &normalGlobalTaskHandler) != pdPASS)
        {
            hal_uart_printf("create global_normal_task failed\n");
        }
    }

    if(highGlobalTaskHandler == NULL)
    {
        if(xTaskCreate(global_high_task, "global_high_task", GLOBAL_TASK_STACK_SIZE, NULL, HIGH_PRIORITY, &highGlobalTaskHandler) != pdPASS)
        {
            hal_uart_printf("create global_high_task failed\n");
        }
    }

    if(lowGlobalTaskHandler == NULL)
    {
        if(xTaskCreate(global_low_task, "global_low_task", GLOBAL_TASK_STACK_SIZE, NULL, LOW_PRIORITY, &lowGlobalTaskHandler) != pdPASS)
        {
            hal_uart_printf("create global_low_task failed\n");
        }
    }
}

bool global_normal_task_send_msg(GLOBAL_TASK_MSG_T *msg)
{
    if(normalGlobalQueue == NULL || msg == NULL)
    {
        return false;
    }

    if(normal_msg_cnt >= GLOBAL_TASK_QUEUE_LENGTH)
    {
        hal_uart_printf("normalGlobalQueue is full\n");
        return false;
    }

    if(xQueueSend(normalGlobalQueue, msg, pdMS_TO_TICKS(50)) == pdPASS)
    {
        normal_msg_cnt++;
        return true;
    }

    return false;
}

bool global_high_task_send_msg(GLOBAL_TASK_MSG_T *msg)
{
    if(highGlobalQueue == NULL || msg == NULL)
    {
        return false;
    }

    if(high_msg_cnt >= GLOBAL_TASK_QUEUE_LENGTH)
    {
        hal_uart_printf("highGlobalQueue is full\n");
        return false;
    }

    if(xQueueSend(highGlobalQueue, msg, pdMS_TO_TICKS(50)) == pdPASS)
    {
        high_msg_cnt++;
        return true;
    }

    return false;
}

bool global_low_task_send_msg(GLOBAL_TASK_MSG_T *msg)
{
    if(lowGlobalQueue == NULL || msg == NULL)
    {
        return false;
    }

    if(low_msg_cnt >= GLOBAL_TASK_QUEUE_LENGTH)
    {
        hal_uart_printf("lowGlobalQueue is full\n");
        return false;
    }

    if(xQueueSend(lowGlobalQueue, msg, pdMS_TO_TICKS(50)) == pdPASS)
    {
        low_msg_cnt++;
        return true;
    }

    return false;
}
