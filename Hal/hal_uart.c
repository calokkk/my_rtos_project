#include "hal_uart.h"
#include "main.h"
#include "usart.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>


#define RECV_BUF_MAX    200
static void esp_recv_buffer(u8 data);

typedef void (*uart_frame_callback)(uint8_t *buf,uint8_t len);
uart_frame_callback uart_frame_cb = NULL;

u8 recv_buf[RECV_BUF_MAX];
u8 read_idx, write_idx, data_len;
static uint8_t rx_byte_from_pc; // PC->USART2
static uint8_t rx_byte_from_esp; //ESP->USART1
uint8_t protocol_type = 0;

/* RAW 直通模式：收到 AT+CIPSEND=<n> 后，后续 n 个字节不经解析、
 * 原样直通 ESP01S（用于发送 HTTP 报文等裸数据），发完自动退出 */
static u16 raw_tx_remaining = 0;

#define ESP_BUF_MAX     128
#define ESP_LINE_NUM    4
static u8  esp_line[ESP_LINE_NUM][ESP_BUF_MAX];
static u16 esp_line_len[ESP_LINE_NUM];
static u8  esp_wr_idx = 0;                  /* 下一个待写入槽 */
static volatile u8 esp_rd_idx = 0;          /* 最旧未读槽 */
static volatile u8 esp_line_cnt = 0;        /* 未读行数 */
static u16 esp_pos = 0;                     /* 当前写槽内位置 */

void hal_uart_init()
{
    HAL_UART_Receive_IT(&huart2, &rx_byte_from_pc, 1);
    HAL_UART_Receive_IT(&huart1, &rx_byte_from_esp, 1);
}


// 发送单个字节
void hal_uart_send_byte(u8 data)
{
    HAL_UART_Transmit(&huart2, &data, 1, HAL_MAX_DELAY);
}

// 发送字节数组
void hal_uart_send_buffer(u8 *data, u16 len)
{
    HAL_UART_Transmit(&huart2, data, len, HAL_MAX_DELAY);
}

// 发送字符串
void hal_uart_send_string(const char *str)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)str, strlen(str), HAL_MAX_DELAY);
}

// 实现printf风格的日志函数
int hal_uart_printf(const char *format, ...)
{
    char buffer[128];
    va_list args;
    va_start(args, format);
    int ret = vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    if (ret > 0) hal_uart_send_string(buffer);
    return ret;
}

// 重定向printf到UART
int fputc(int ch, FILE *f)
{
    hal_uart_send_byte((uint8_t)ch);
    return ch;
}

void hal_esp01s_send_buffer(u8 *data, u16 len)
{
    HAL_UART_Transmit(&huart1, data, len, 100);         /* 数据 → ESP（USART1） */
}

void hal_esp01s_send_string(const char *str)
{
    hal_esp01s_send_buffer((u8 *)str, strlen(str));
}

// protocol => AA len d1 d2 d3 BB        （二进制协议帧，交回调处理）
// protocol => AT...<CR><LF>             （AT 指令行，整行转发给 ESP01S）
void uart_recv_buffer(u8 data)
{
    /* RAW 直通：CIPSEND 声明的 n 个裸数据字节，不经解析原样发 ESP01S */
    if(raw_tx_remaining > 0)
    {
        hal_esp01s_send_buffer(&data, 1);
        raw_tx_remaining--;
        return;
    }

    // 1. 缓冲区溢出保护（写入前检查）
    if(read_idx >= RECV_BUF_MAX)
    {
        // AT 行超长：先把已收到的内容发出去，保证数据流不丢
        if(protocol_type == 2)
        {
            hal_esp01s_send_buffer(recv_buf, read_idx);
        }
        read_idx = 0;
        data_len = 0;
        protocol_type = 0;
        return;
    }

    // 2. 等待帧头
    if(read_idx == 0 && (data != 0xAA) && (data != 'A'))
    {
        protocol_type = 0;
        return;
    }

    // 3. 存入数据
    recv_buf[read_idx++] = data;

    // 4. 刚收到长度字段（第2个字节），解析并检查
    if(read_idx == 2)
    {
        if(recv_buf[0] == 0xAA)
        {
            data_len = data;
            // 长度有效性检查：最小3（AA,len,BB），最大不超过缓冲区
            if(data_len < 3 || data_len > RECV_BUF_MAX)
            {
                read_idx = 0;   // 长度无效，丢弃整帧
                data_len = 0;
                return;
            }
            protocol_type = 1;
            return;
        }

        if(recv_buf[0] == 'A' && recv_buf[1] == 'T')
        {
            protocol_type = 2;
            return;
        }
        else
        {
            read_idx = 0;
            data_len = 0;
            return;
        }
    }


    // 5a. 0xAA 二进制帧：按长度 + 帧尾判断
    if(protocol_type == 1)
    {
        if(read_idx == data_len)
        {
            // 检查帧尾
            if(recv_buf[data_len - 1] == 0xBB && uart_frame_cb != NULL)
            {
                // 处理完整帧
                uart_frame_cb(recv_buf, data_len);
            }

            read_idx = 0;
        }
        return;
    }

    // 5b. AT 指令行：以 '\n' 结尾，整行（含 CRLF）通过 USART1 转发给 ESP01S
    if(data == '\n')
    {
        hal_esp01s_send_buffer(recv_buf, read_idx);

        /* 识别 AT+CIPSEND=<n>：进入 RAW 直通模式，
         * 后续 n 个字节为裸数据（如 HTTP 报文），不再按 AT/0xAA 解析 */
        if(read_idx > 11 && memcmp(recv_buf, "AT+CIPSEND=", 11) == 0)
        {
            u16 n = 0;
            for(u16 i = 11; i < read_idx; i++)
            {
                if(recv_buf[i] < '0' || recv_buf[i] > '9') break;
                n = (u16)(n * 10 + (recv_buf[i] - '0'));
            }
            if(n > 0)
            {
                raw_tx_remaining = n;
            }
        }

        read_idx = 0;
        protocol_type = 0;
    }
}

void uart_frame_cb_register(uart_frame_callback cb)
{
    uart_frame_cb = cb;
}

/* ESP01S 回显：USART1 收到的字节攒成行，整行经 UART2 打印到 PC */
static void esp_recv_buffer(u8 data)
{
    if(data == '\n')
    {
        if(esp_pos < ESP_BUF_MAX)
        {
            esp_line[esp_wr_idx][esp_pos++] = data;
        }
        esp_line_len[esp_wr_idx] = esp_pos;
        if(esp_line_cnt < ESP_LINE_NUM)
        {
            esp_line_cnt++;                 /* 未满：入队 */
        }
        else
        {
            esp_rd_idx = (esp_rd_idx + 1) % ESP_LINE_NUM;   /* 满：丢最旧行 */
        }
        esp_wr_idx = (esp_wr_idx + 1) % ESP_LINE_NUM;       /* wr 始终前进 */
        esp_pos = 0;
        return;
    }

    if(esp_pos >= ESP_BUF_MAX)
    {
        esp_pos = 0;
    }
    esp_line[esp_wr_idx][esp_pos++] = data;
}

/* ===== 任务侧读取接口（新增）===== */

/* 取一行 ESP 回复（读出即清 ready），返回行长度；无新行返回 0 */
u16 hal_esp01s_get_line(char *dst, u16 maxlen)
{
    u16 len = 0;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    if(esp_line_cnt > 0)
    {
        len = esp_line_len[esp_rd_idx];
        if(len > maxlen)
        {
            len = maxlen;
        }
        memcpy(dst, esp_line[esp_rd_idx], len);
        esp_rd_idx = (esp_rd_idx + 1) % ESP_LINE_NUM;
        esp_line_cnt--;
    }
    __set_PRIMASK(primask);
    return len;
}

/* 取未以 '\n' 结尾的半行（+IPD 的 JSON 尾巴可能没有换行）。
 * 只拷贝不清除：ISR 还在填，任务侧靠超时兜底拼接 */
u16 hal_esp01s_get_partial(char *dst, u16 maxlen)
{
    u16 len = esp_pos;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    if(len > maxlen)
    {
        len = maxlen;
    }
    memcpy(dst, esp_line[esp_wr_idx], len);
    __set_PRIMASK(primask);
    return len;
}

/* 丢弃所有未读数据（发新指令前调用，避免旧回复误匹配） */
void hal_esp01s_flush_recv(void)
{
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    esp_rd_idx = esp_wr_idx;                /* wr 槽作废，从它重收 */
    esp_line_cnt = 0;
    esp_pos = 0;
    __set_PRIMASK(primask);
}

/* 接收完成回调（中断里直接处理：解析/转发/回显） */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        uart_recv_buffer(rx_byte_from_pc);
        HAL_UART_Receive_IT(&huart2, &rx_byte_from_pc, 1);   /* 重新挂载 */
    }
    else if (huart->Instance == USART1)
    {
        esp_recv_buffer(rx_byte_from_esp);
        HAL_UART_Receive_IT(&huart1, &rx_byte_from_esp, 1);  /* 重新挂载 */
    }
}

/* UART 错误回调：ISR 内阻塞发送期间新字节到来会触发 ORE 溢出，
 * HAL 检测到 ORE 会执行 EndRxTransfer 关闭接收中断，若不重新挂载，
 * 该串口将永久失联（表现为“发什么都没反应”）。此处清错误并恢复接收。 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        __HAL_UART_CLEAR_OREFLAG(huart);                 /* 读 SR 再读 DR，清 ORE */
        huart->ErrorCode = HAL_UART_ERROR_NONE;
        HAL_UART_Receive_IT(&huart1, &rx_byte_from_esp, 1);
    }
    else if (huart->Instance == USART2)
    {
        __HAL_UART_CLEAR_OREFLAG(huart);
        huart->ErrorCode = HAL_UART_ERROR_NONE;
        HAL_UART_Receive_IT(&huart2, &rx_byte_from_pc, 1);
    }
}
