#ifndef UART_H
#define UART_H

#include "main.h"

typedef unsigned char u8;
typedef unsigned short u16;

// 回调函数类型
typedef void (*uart_frame_callback)(uint8_t *buf, uint8_t len);

void hal_uart_init(void);
void hal_uart_send_byte(u8 data);
void hal_uart_send_buffer(u8 *data, u16 len);
void hal_uart_send_string(const char *str);
int hal_uart_printf(const char *format, ...);
void uart_recv_buffer(u8 data);
void uart_frame_cb_register(uart_frame_callback cb);

/* USART1 -> ESP01S 透传发送 */
void hal_esp01s_send_buffer(u8 *data, u16 len);
void hal_esp01s_send_string(const char *str);

/* USART1 <- ESP01S 回复读取（ping-pong 行缓冲，任务侧调用） */
u16 hal_esp01s_get_line(char *dst, u16 maxlen);    /* 取一行，无新行返回 0 */
u16 hal_esp01s_get_partial(char *dst, u16 maxlen); /* 取未完结的半行 */
void hal_esp01s_flush_recv(void);                  /* 清空未读数据 */

#endif
