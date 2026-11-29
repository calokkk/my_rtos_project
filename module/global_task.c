#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "timers.h"


#define HIGH_PRIORITY   2
#define NORMAL_PRIORITY 1
#define LOW_PRIORITY    0

#define GLOBAL_TASK_QUEUE_LENGTH 5

typedef enum{
    SUBMOD_ID_DISPLAY = 0,
    SUBMOD_ID_AUDIO,
    SUBMOD_ID_NETWORK,
    SUBMOD_ID_MAX
}SUBMOD_ID_E;

typedef struct{
    uint8_t mod_id;
    void *ptr;
    uint16_t param1;
    uint16_t param2;
    uint16_t param3;
}GLOBAL_TASK_MSG_T;

typedef void (*global_func_cb_t)(void *, uint16_t, uint16_t, uint16_t);

static TaskHandle_t normalGlobalTaskHandler = NULL;
static TaskHandle_t highGlobalTaskHandler = NULL;
static TaskHandle_t lowGlobalTaskHandler = NULL;

static QueueHandle_t normalGlobalQueue = NULL;
static QueueHandle_t highGlobalQueue = NULL;
static QueueHandle_t lowGlobalQueue = NULL;

static uint8_t normal_msg_cnt;
static uint8_t high_msg_cnt;
static uint8_t low_msg_cnt;

static global_func_cb_t submod_func[SUBMOD_ID_MAX];

void global_task_submod_callback_register(SUBMOD_ID_E submod_id, global_func_cb_t func)
{
    if(submod_id >= SUBMOD_ID_MAX)
    {
        hal_uart_printf("register fn fail\n");
        return;
    }

    submod_func[submod_id] = func;
}

void global_normal_task(void *pvParameters)
{
    if(normalGlobalTaskHandler == NULL)
    {
        if(xTaskCreate(global_normal_task, "global_normal_task", 1024, NULL, NORMAL_PRIORITY, &normalGlobalTaskHandler) != pdPASS)
        {
            hal_uart_printf("create global_normal_task failed\n");
            return;
        }
    }

    if(normalGlobalQueue == NULL)
    {
        if(xQueueCreate(GLOBAL_TASK_QUEUE_LENGTH, sizeof(GLOBAL_TASK_MSG_T)) != pdPASS)
        {
            hal_uart_printf("create normalGlobalQueue failed\n");
            return;
        }
    }

    while (1)
    {
        GLOBAL_TASK_MSG_T msg;

        if(xQueueReceive(normalGlobalQueue, &msg, portMAX_DELAY) == pdPASS)
        {
            normal_msg_cnt--;
            if((msg.mod_id < SUBMOD_ID_MAX) && (submod_func[msg.mod_id] != NULL))
            {
                submod_func[msg.mod_id](msg.ptr, msg.param1, msg.param2, msg.param3);
            }
        }
    }
}

bool global_normal_task_send_msg(GLOBAL_TASK_MSG_T *msg)
{
    if(normalGlobalQueue == NULL)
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

void global_high_task(void *pvParameters)
{
    if(highGlobalTaskHandler == NULL)
    {
        if(xTaskCreate(global_high_task, "global_high_task", 1024, NULL, HIGH_PRIORITY, &highGlobalTaskHandler) != pdPASS)
        {
            hal_uart_printf("create global_high_task failed\n");
            return;
        }
    }

    if(highGlobalQueue == NULL)
    {
        if(xQueueCreate(GLOBAL_TASK_QUEUE_LENGTH, sizeof(GLOBAL_TASK_MSG_T)) != pdPASS)
        {
            hal_uart_printf("create highGlobalQueue failed\n");
            return;
        }
    }

    while (1)
    {
        GLOBAL_TASK_MSG_T msg;

        if(xQueueReceive(highGlobalQueue, &msg, portMAX_DELAY) == pdPASS)
        {
            high_msg_cnt--;
            if(msg.ptr != NULL)
            {
                msg.ptr(msg.param1, msg.param2, msg.param3);
            }
        }
    }
}

void global_low_task(void *pvParameters)
{
    if(lowGlobalTaskHandler == NULL)
    {
        if(xTaskCreate(global_low_task, "global_low_task", 1024, NULL, LOW_PRIORITY, &lowGlobalTaskHandler) != pdPASS)
        {
            hal_uart_printf("create global_low_task failed\n");
            return;
        }
    }

    if(lowGlobalQueue == NULL)
    {
        if(xQueueCreate(GLOBAL_TASK_QUEUE_LENGTH, sizeof(GLOBAL_TASK_MSG_T)) != pdPASS)
        {
            hal_uart_printf("create lowGlobalQueue failed\n");
            return;
        }
    }

    while (1)
    {
        GLOBAL_TASK_MSG_T msg;

        if(xQueueReceive(lowGlobalQueue, &msg, portMAX_DELAY) == pdPASS)
        {
            low_msg_cnt--;
            if(msg.func != NULL)
            {
                msg.func(msg.param1, msg.param2, msg.param3);
            }
        }
    }
}

bool global_high_task_send_msg(GLOBAL_TASK_MSG_T *msg)
{
    if(highGlobalQueue == NULL)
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
    if(lowGlobalQueue == NULL)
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