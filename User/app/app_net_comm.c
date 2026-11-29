#include "app_net_comm.h"
#include "main.h"
#include "hal_uart.h"
#include "app_led.h"
#include "app_buzzer.h"
#include "app_alarm.h"
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"


#define HTTP_HOST_IP    "192.168.4.116"
#define HTTP_HOST_PORT     8080
#define HTTP_PATH          "/api/report"
#define HTTP_STATE_PATH    "/api/state"        /* GET 轮询的接口路径 */
#define HTTP_DEVICE_ID     "esp01s"
#define HTTP_REQ_BUF_MAX   256

#define COM_FAIL_RETRY_MAX      3
#define HTTP_BODY_MAX           64                  /* 请求体缓冲 */
static void app_net_comm_rsp_data_handler();

static QueueHandle_t xNetCommQueue = NULL;
static TaskHandle_t xNetCommTaskHandler = NULL;
static uint8_t state;
static uint8_t retry_cnt;
static char http_req_buf[HTTP_REQ_BUF_MAX];     /* 组装好的完整 HTTP 报文 */
static uint16_t http_req_len = 0;               /* 报文实际字节数 */
static uint8_t rsp_json_data[128];      /* 合并行内 JSON ≤ ~110B，128 够 */
COMM_DEVICE_REQ_INFO_T req_info;
COMM_DEVICE_REQ_INFO_T pending_req;
uint8_t last_req_idx = 0;
uint8_t has_pending = 0;

static COMM_DEVICE_REQ_INFO_T req_info_list[COMM_DEVICE_ID_NUM] = {
    {COMM_DEVICE_ID_IR, COMM_REQ_TYPE_POST, {0}},
	{COMM_DEVICE_ID_LED, COMM_REQ_TYPE_GET, {0}},
	{COMM_DEVICE_ID_BUZZER, COMM_REQ_TYPE_GET, {0}},
};


void app_net_comm_init(void)
{
    if(xNetCommQueue == NULL)
    {
        xNetCommQueue = xQueueCreate(10, sizeof(COMM_DEVICE_REQ_INFO_T));
        if(xNetCommQueue == NULL)
        {
            hal_uart_printf("net comm queue create failed");
        }
    }

    if(xNetCommTaskHandler == NULL)
    {
        xTaskCreate(app_net_comm_task, "net_comm", 256, NULL, 2, &xNetCommTaskHandler);
        if(xNetCommTaskHandler == NULL)
        {
            hal_uart_printf("net comm task create failed");
        }
    }
}

void app_net_comm_send_cmd(COMM_DEVICE_REQ_INFO_T req_info)
{
    if (xNetCommQueue != NULL)
    {
        xQueueSend(xNetCommQueue, &req_info, 0);
    }
}

void app_net_comm_trigger_report(void)
{
    COMM_DEVICE_REQ_INFO_T req;


    req.device_id = COMM_DEVICE_ID_IR;          /* 上报固定走 IR 通道 */
    req.req_type  = COMM_REQ_TYPE_POST;
    memset(req.data, 0, sizeof(req.data));
    xQueueSend(xNetCommQueue, &req, 0);
}

bool app_net_comm_trigger_get(COMM_DEVICE_ID_E device_id)
{
    COMM_DEVICE_REQ_INFO_T req;

    if(xNetCommQueue == NULL)
    {
        return false;
    }

    req.device_id = device_id;
    req.req_type  = COMM_REQ_TYPE_GET;
    memset(req.data, 0, sizeof(req.data));

    return (xQueueSend(xNetCommQueue, &req, 0) == pdPASS);
}

#define CASE_M(x) case x: return #x

char* dev_idx_to_str(uint8_t dev_idx)
{
    switch(dev_idx)
    {
        case COMM_DEVICE_ID_IR: return "IR";
        case COMM_DEVICE_ID_LED: return "LED";
        case COMM_DEVICE_ID_BUZZER: return "BUZZER";
        default: return "UNKNOWN";
    }
}

/* 发送并等待回复：cmd 按原样发送（strlen 精确长度，不加任何后缀）。
 * AT 命令由调用方自带 "\r\n" 行结尾；HTTP 报文等裸数据不带，保证与
 * CIPSEND 声明的长度一致。cmd 内不得含 '\0'。 */
static bool app_net_comm_at_send_cmd_wait_for(const char* cmd, const char* expect, uint32_t timeout)
{
    uint16_t cmd_len;
    uint8_t send_buf[200];
    char line[128];             /* 所有匹配关键字（OK/CONNECT/CLOSED...）均在单行内，查 line 即可 */
    uint16_t line_len = 0;
    TickType_t start_tick;

    if(cmd != NULL) // 发送AT命令, NULL则跳过发送，只检查
    {
        cmd_len = (uint16_t)strlen(cmd);
        if(cmd_len >= (uint16_t)(sizeof(send_buf) - 1))
        {
            return false;                       /* 超出发送缓冲，拒绝发送 */
        }
        memcpy(send_buf, cmd, cmd_len);
        send_buf[cmd_len] = '\0';               /* 保证下方 hal_uart_printf("%s") 不越界 */
        
        hal_esp01s_flush_recv(); // clear first
        hal_esp01s_send_buffer(send_buf, cmd_len);

        // hal_uart_printf("[%s] >> [esp]: %s\r\n",
        //                 dev_idx_to_str(req_info_list[last_req_idx].device_id),
        //                 send_buf);

    }

    /* 注意：rsp_json_data 是跨调用的"信箱"，这里不能清——
     * 清空只在 handler 消费后做，否则刚投递的 JSON 会被下一条命令的等待清掉 */
    start_tick = xTaskGetTickCount();

    while((xTaskGetTickCount() - start_tick) < pdMS_TO_TICKS(timeout))
    {
        // vTaskDelay(pdMS_TO_TICKS(10));
        // if((xTaskGetTickCount() - start_tick) > pdMS_TO_TICKS(2000))
        //     return true;
        line_len = hal_esp01s_get_line(line, sizeof(line) - 1);
        if(line_len > 0)
        {
            line[line_len] = '\0';
            // hal_uart_printf("[esp] >> [%s]: %s", dev_idx_to_str(req_info_list[last_req_idx].device_id), line);

            if(strstr(line, expect) != NULL)
            {
                return true;                            /* OK / SEND OK / CLOSED */
            }
            if(strstr(line, "ERROR") != NULL ||
               strstr(line, "busy") != NULL)
            {
                return false;                           /* 快速失败 */
            }

            char *p = strstr(line, "{\"code\":0,\"data");
            if(p != NULL)
            {
                uint16_t n = strlen(p);
                if(n >= sizeof(rsp_json_data)) n = sizeof(rsp_json_data) - 1;
                memcpy(rsp_json_data, p, n);
                rsp_json_data[n] = '\0';               /* 保证 NUL 结尾 */
            }
        }
        else
        {
            vTaskDelay(pdMS_TO_TICKS(10));              /* 让 CPU 等 ISR 收包 */
        }
    }

    hal_uart_printf("[esp] >> wait TIMEOUT: %s", expect);   /* 诊断：哪一步超时一目了然 */
    return false;
}

/* 按 req_type 组装 POST / GET 报文（长度自动校准），返回总长度，0=失败。
 * TODO: device/event/detail 后续按 pending_req.device_id 动态取 */
static uint16_t app_net_comm_build_http_body(COMM_REQ_TYPE_E req_type)
{
    char body[HTTP_BODY_MAX];
    int  body_len, req_len;

    if(req_type == COMM_REQ_TYPE_GET)
    {
        /* GET：查询本机控制状态，无请求体 */
        req_len = snprintf(http_req_buf, sizeof(http_req_buf),
                "GET %s?device=%s HTTP/1.1\r\n"
                "Host: %s\r\n"
                "Connection: close\r\n"
                "\r\n",
                HTTP_STATE_PATH, HTTP_DEVICE_ID, HTTP_HOST_IP);
    }
    else
    {
        /* POST：上报 JSON 数据 */
        body_len = snprintf(body, sizeof(body),
                "{\"device\":\"%s\",\"event\":\"%s\",\"detail\":\"%s\"}",
                HTTP_DEVICE_ID, "ALARM", "PIR");
        if(body_len <= 0 || body_len >= (int)sizeof(body))
        {
            return 0;
        }

        req_len = snprintf(http_req_buf, sizeof(http_req_buf),
                "POST %s HTTP/1.1\r\n"
                "Host: %s\r\n"
                "Content-Type: application/json\r\n"
                "Content-Length: %u\r\n"
                "Connection: close\r\n"
                "\r\n"
                "%s",
                HTTP_PATH, HTTP_HOST_IP, (unsigned)body_len, body);
    }

    if(req_len <= 0 || req_len >= (int)sizeof(http_req_buf))
    {
        return 0;
    }

    return (uint16_t)req_len;
}

static bool app_net_comm_send_http_body(void)
{
    /* 发完即返回：SEND OK 挤在响应突发里常被 FIFO 挤掉，等它 = 白等 3s + 误入重试。
     * 报文数据无条件发出（Recv 81 bytes 即回执），响应统一由 WAIT_RSP 收集 */
    hal_esp01s_send_buffer((uint8_t *)http_req_buf, http_req_len);
    return true;
}

static bool app_net_comm_send_connect_cmd(void)
{
    char cmd[64];

    snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"TCP\",\"%s\",%u\r\n",
             HTTP_HOST_IP, HTTP_HOST_PORT);
    return app_net_comm_at_send_cmd_wait_for(cmd, "CONNECT", 4000);   /* 挂死的连接等再久也不会好，4s 早掐早重试 */
}

static bool app_net_comm_send_len_cmd(uint16_t len)
{
    char cmd[24];

    snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%u\r\n", len);
    return app_net_comm_at_send_cmd_wait_for(cmd, "OK", 3000);
}

bool app_net_comm_get_ip()
{
    return true;
}

/* 硬件复位 ESP01S：PB12 接 RST，低电平有效。
 * 必须在任务上下文调用（内部有 vTaskDelay），上电任务启动后执行一次 */
static void esp01s_hw_reset(void)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_RESET);
    vTaskDelay(pdMS_TO_TICKS(100));                 /* 拉低 ≥100us 即可，100ms 稳妥 */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_SET);
    hal_uart_printf("esp01s: hw reset done, waiting ready...\r\n");
    vTaskDelay(pdMS_TO_TICKS(2000));                /* 等 ESP 重启完成，期间不发任何指令 */
    app_net_comm_at_send_cmd_wait_for("ATE0\r\n", "OK", 1000);
}

void app_net_comm_task(void *arg)
{
    esp01s_hw_reset();                  /* 上电先复位 ESP 模块，恢复到干净状态 */
    state = NET_COMM_STATE_WAIT_GOT_IP;

    while(1)
    {
        if((state == NET_COMM_STATE_IDLE) && (has_pending == 0))
        {
            if(xQueueReceive(xNetCommQueue, &req_info, pdMS_TO_TICKS(1000)))
            {
                if(req_info.req_type == COMM_REQ_TYPE_POST)
                {
                    state = NET_COMM_STATE_CHECK_IP;
                    has_pending = 1;
                    pending_req = req_info;
                }
            }
            else
            {
                for(uint8_t i=0; i<COMM_DEVICE_ID_NUM; i++)
                {
                    uint8_t idx = (last_req_idx + i) % COMM_DEVICE_ID_NUM;

                    if(req_info_list[idx].req_type == COMM_REQ_TYPE_GET)
                    {
                        last_req_idx = (idx+1) % COMM_DEVICE_ID_NUM;
                        pending_req = req_info_list[idx];
                        has_pending = 1;
                        state = NET_COMM_STATE_CHECK_IP;
                        break;
                    }
                }
            }
        }

        switch(state)
        {
            case NET_COMM_STATE_IDLE:
                has_pending = 0;
                break;

            case NET_COMM_STATE_WAIT_GOT_IP:
                if(app_net_comm_at_send_cmd_wait_for(NULL, "GOT IP", 15000))
                {
                    state = NET_COMM_STATE_IDLE;
                }
                else
                {
                    esp01s_hw_reset();
                }
                break;

            case NET_COMM_STATE_CHECK_IP:
                if(app_net_comm_get_ip())
                {
                    state = NET_COMM_STATE_CONNETCTING;
                }
                else
                {
                    state = NET_COMM_STATE_SEND_RETRY;
                }
                break;

            case NET_COMM_STATE_CONNETCTING:
            {
                if(app_net_comm_send_connect_cmd())
                {
                    state = NET_COMM_STATE_SEND_LEN;
                }
                else
                {
                    state = NET_COMM_STATE_SEND_RETRY;
                }
                break;
            }

            case NET_COMM_STATE_SEND_LEN:
            {
                http_req_len = app_net_comm_build_http_body(pending_req.req_type);
                if(http_req_len > 0 && app_net_comm_send_len_cmd(http_req_len))
                {
                    if(pending_req.req_type == COMM_REQ_TYPE_GET)
                    {
                        state = NET_COMM_STATE_SEND_GET;
                    }
                    else
                    {
                        state = NET_COMM_STATE_SEND_POST;
                    }
                }
                else
                {
                    state = NET_COMM_STATE_SEND_RETRY;
                }
                break;
            }

            case NET_COMM_STATE_SEND_POST:
            {
                if(app_net_comm_send_http_body())
                {
                    state = NET_COMM_STATE_WAIT_RSP;
                }
                else
                {
                    state = NET_COMM_STATE_SEND_RETRY;
                }
                break;
            }

            case NET_COMM_STATE_SEND_GET:
            {
                if(app_net_comm_send_http_body())
                {
                    state = NET_COMM_STATE_WAIT_RSP;
                }
                else
                {
                    state = NET_COMM_STATE_SEND_RETRY;
                }
                break;
            }

            case NET_COMM_STATE_WAIT_RSP:
            {
                //data handler
                app_net_comm_at_send_cmd_wait_for(NULL, "CLOSED", 2000);
                app_net_comm_rsp_data_handler();
                state = NET_COMM_STATE_IDLE;
                vTaskDelay(pdMS_TO_TICKS(50));      /* 给 ESP 一点释放时间 */
                break;
            }

            case NET_COMM_STATE_SEND_RETRY:
            {
                if(retry_cnt >= COM_FAIL_RETRY_MAX)
                {
                    retry_cnt = 0;
                    state = NET_COMM_STATE_IDLE;
                    break;
                }

                app_net_comm_at_send_cmd_wait_for("AT+CIPCLOSE\r\n", "OK", 2000);
                retry_cnt++;
                state = NET_COMM_STATE_CHECK_IP;
                break;
            }
        }
    }
}

static void app_net_comm_rsp_data_handler()
{
    uint8_t led_state = 0, buzzer_state = 0;
    int ret;
    /* 注意：服务器 GET 响应无 "ir" 字段，ir 的 parse 恒返回 -1，ir_state 恒为 0 */

    hal_uart_printf("rsp_json_data: %s\r\n", rsp_json_data);

    if(Alarm_GetMode() == ALARM_MODE_ALARM)
    {
        return;
    }

    ret = app_net_comm_rsp_state_parse(rsp_json_data, COMM_DEVICE_ID_LED, &led_state);
    if(ret == 0)
    {
        LED_SendCmd(led_state ? LED_ON : LED_OFF);
    }

    ret = app_net_comm_rsp_state_parse(rsp_json_data, COMM_DEVICE_ID_BUZZER, &buzzer_state);
    if(ret == 0)
    {
        Buzzer_msg_send(buzzer_state ? BUZZER_CMD_ON : BUZZER_CMD_OFF);
    }

    hal_uart_printf("led:%d buzzer:%d\r\n", led_state, buzzer_state);
}
static int app_net_comm_rsp_state_parse(const char *rsp_buf, uint8_t dev_id, uint8_t *state)
{
    const char *dev_key;
    const char *word = 0;

    switch(dev_id)
    {
        case COMM_DEVICE_ID_IR:
        {
            dev_key = "\"ir\":";
            break;
        }

        case COMM_DEVICE_ID_LED:
        {
            dev_key = "\"led\":";
            break;
        }

        case COMM_DEVICE_ID_BUZZER:
        {
            dev_key = "\"buzzer\":";
            break;
        }

        default:
            return -1;
    }

    word = strstr(rsp_buf, dev_key);

    if(word == NULL)
    {
        return -1;
    }

    word += strlen(dev_key);

    if(*word != '0' && *word != '1')
    {
        return -1;
    }

    *state = (*word == '1') ? 1 : 0;

    return 0;
}