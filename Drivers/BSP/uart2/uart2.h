#ifndef __UART2_H
#define __UART2_H

#include "sys.h"

#define UART2_RX_BUF_SIZE 512

extern UART_HandleTypeDef g_uart2_handle;

void uart2_init(uint32_t baudrate);
void uart2_send_byte(uint8_t ch);

uint8_t uart2_receive_byte_nonblock(uint8_t *ch);

void uart2_rx_isr(void);

int uart2_getc(void);
int uart2_available(void);
void uart2_flush(void);
int uart2_find_string(const char *str);
// 在现有声明的末尾添加
int wait_for_response(const char *expected, uint32_t timeout_ms);
int send_at_cmd(const char *cmd);
int wait_for_wifi_connected(uint32_t timeout_ms);
int auto_connect_wifi(const char *ssid, const char *pwd);

#endif /* __UART2_H */