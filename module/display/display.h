#ifndef _DISPLAY_H_
#define _DISPLAY_H_

/* 显示子设备ID */
typedef enum{
    DISPLAY_SUB_DEV_ID_OLED,
    DISPLAY_SUB_DEV_ID_LED,
    DISPLAY_SUB_DEV_ID_MAX
}DISPLAY_SUB_DEV_ID_E;

/* OLED 子命令
 * 消息字段约定（GLOBAL_TASK_MSG_T）:
 *   param1 = DISPLAY_SUB_DEV_ID_OLED
 *   param2 = OLED_SHOW_xxx
 *   param3 = 位置，统一为 (line<<4) | column
 *   ptr    = OLED_SHOW_STRING 时为字符串指针(须静态/全局存储期，字面量常量可用)
 *            OLED_SHOW_NUMBER 时为指向数值变量(uint8_t)的指针(须静态/全局存储期)
 */
typedef enum{
    OLED_SHOW_STRING,
    OLED_SHOW_NUMBER,
    OLED_SHOW_CLEAR,
    OLED_SHOW_IMAGE,
}OLED_SHOW_E;

/* 显示子模块初始化：向 global_task 注册回调，须在 global_task_init() 之后调用 */
void submod_display_init(void);

#endif
