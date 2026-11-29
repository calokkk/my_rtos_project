#ifndef _GLOBAL_TASK_H_
#define _GLOBAL_TASK_H_

#include <stdbool.h>
#include "FreeRTOS.h"
#include "queue.h"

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

typedef void (*global_func_cb_t)(void *ptr, uint16_t param1, uint16_t param2, uint16_t param3);

void global_task_init(void);
void global_task_submod_callback_register(SUBMOD_ID_E submod_id, global_func_cb_t func);

bool global_normal_task_send_msg(GLOBAL_TASK_MSG_T *msg);
bool global_high_task_send_msg(GLOBAL_TASK_MSG_T *msg);
bool global_low_task_send_msg(GLOBAL_TASK_MSG_T *msg);

#endif
