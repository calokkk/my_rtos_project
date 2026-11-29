#ifndef APP_NET_COMM_H
#define APP_NET_COMM_H
#include <stdint.h>
#include <stdbool.h>

typedef enum{
    NET_COMM_STATE_IDLE,
    NET_COMM_STATE_WAIT_GOT_IP,
    NET_COMM_STATE_CHECK_IP,
    NET_COMM_STATE_CONNETCTING,
    NET_COMM_STATE_SEND_LEN,
    NET_COMM_STATE_SEND_POST,
    NET_COMM_STATE_SEND_GET,
    NET_COMM_STATE_WAIT_RSP_LEN,
    NET_COMM_STATE_WAIT_RSP_DATA,
    NET_COMM_STATE_WAIT_RSP,
    NET_COMM_STATE_SEND_RETRY,
}NET_COMM_STATE_E;

typedef enum{
    COMM_DEVICE_ID_IR,
    COMM_DEVICE_ID_LED,
    COMM_DEVICE_ID_BUZZER,
    COMM_DEVICE_ID_NUM,
}COMM_DEVICE_ID_E;

typedef enum{
    COMM_REQ_TYPE_POST,
    COMM_REQ_TYPE_GET,
    COMM_REQ_TYPE_NUM,    
}COMM_REQ_TYPE_E;

typedef struct{
    COMM_DEVICE_ID_E device_id;
    COMM_REQ_TYPE_E req_type;

    uint8_t data[5];
}COMM_DEVICE_REQ_INFO_T;

void app_net_comm_init(void);
void app_net_comm_send_cmd(COMM_DEVICE_REQ_INFO_T req_info);   /* 类型要么前向声明要么把枚举/结构体挪进头文件 */
void app_net_comm_task(void *arg);
void app_net_comm_trigger_report(void);
bool app_net_comm_trigger_get(COMM_DEVICE_ID_E device_id);
#endif
