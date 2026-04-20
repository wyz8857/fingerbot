#include "uart2.h"
#include "stm32f4xx_hal.h"
#include "usart.h"
#include <stdio.h>
#include <string.h>

UART_HandleTypeDef g_uart2_handle;

/* 环形缓冲区定义（私有） */
static uint8_t rx_buf[UART2_RX_BUF_SIZE];
static volatile uint16_t rx_head = 0; /* 写索引（中断写入） */
static volatile uint16_t rx_tail = 0; /* 读索引（主循环读取） */

/**
 * @brief   UART2 初始化函数
 * @param   baudrate: 波特率
 * @retval  无
 */
void uart2_init(uint32_t baudrate)
{
    g_uart2_handle.Instance = USART2;
    g_uart2_handle.Init.BaudRate = baudrate;
    g_uart2_handle.Init.WordLength = UART_WORDLENGTH_8B;
    g_uart2_handle.Init.StopBits = UART_STOPBITS_1;
    g_uart2_handle.Init.Parity = UART_PARITY_NONE;
    g_uart2_handle.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    g_uart2_handle.Init.Mode = UART_MODE_TX_RX;
    HAL_UART_Init(&g_uart2_handle); /* 会调用 HAL_UART_MspInit 配置引脚和中断 */

    uint16_t brr1 = USART1->BRR;
    uint16_t brr2 = USART2->BRR;
    printf("USART1 BRR = 0x%04X, USART2 BRR = 0x%04X\r\n", brr1, brr2);

    /* 启动第一次中断接收 */
    HAL_UART_Receive_IT(&g_uart2_handle, &rx_buf[rx_head], 1);
}

/**
 * @brief   发送单个字节（阻塞方式）
 * @param   ch: 要发送的字节
 * @retval  无
 */
void uart2_send_byte(uint8_t ch)
{
    while (__HAL_UART_GET_FLAG(&g_uart2_handle, UART_FLAG_TXE) == RESET)
        ;
    USART2->DR = ch;
}

/**
 * @brief   非阻塞读取一个字节（从环形缓冲区读取，兼容旧代码）
 * @param   ch: 存放读取字节的指针
 * @retval  1: 成功读取; 0: 缓冲区空
 */
uint8_t uart2_receive_byte_nonblock(uint8_t *ch)
{
    if (rx_head == rx_tail)
        return 0; /* 缓冲区空 */
    *ch = rx_buf[rx_tail];
    rx_tail = (rx_tail + 1) % UART2_RX_BUF_SIZE;
    return 1;
}

/**
 * @brief   中断服务回调函数（由 HAL_UART_RxCpltCallback 调用）
 * @note    该函数在中断上下文中执行，将已接收的字节存入环形缓冲区，
 *          并重新启动下一次接收中断。
 */
void uart2_rx_isr(void)
{
    uint16_t next_head = (rx_head + 1) % UART2_RX_BUF_SIZE;

    /* 防止缓冲区溢出：如果写指针追上读指针，则丢弃最旧的数据（简单策略） */
    if (next_head != rx_tail)
    {
        rx_head = next_head;
    }
    /* 重新启动中断接收（注意：此时 USART2->DR 中的数据已由 HAL 自动存入 rx_buf[rx_head]） */
    HAL_UART_Receive_IT(&g_uart2_handle, &rx_buf[rx_head], 1);
}

/**
 * @brief   从环形缓冲区读取一个字节（非阻塞）
 * @retval  读取的字节 (0~255)，若缓冲区空则返回 -1
 */
int uart2_getc(void)
{
    if (rx_head == rx_tail)
        return -1;
    uint8_t ch = rx_buf[rx_tail];
    rx_tail = (rx_tail + 1) % UART2_RX_BUF_SIZE;
    return ch;
}

/**
 * @brief   获取环形缓冲区中可读字节数
 * @retval  可读字节数
 */
int uart2_available(void)
{
    return (rx_head - rx_tail + UART2_RX_BUF_SIZE) % UART2_RX_BUF_SIZE;
}

/**
 * @brief   清空环形缓冲区
 */
void uart2_flush(void)
{
    rx_tail = rx_head;
}

/**
 * @brief   在环形缓冲区中查找指定字符串（非破坏性，不移动读指针）
 * @param   str: 待查找的字符串
 * @retval  1: 找到; 0: 未找到
 */
int uart2_find_string(const char *str)
{
    uint16_t len = strlen(str);
    if (len == 0)
        return 0;

    uint16_t avail = uart2_available();
    if (avail < len)
        return 0;

    for (uint16_t i = 0; i <= avail - len; i++)
    {
        uint16_t j;
        for (j = 0; j < len; j++)
        {
            uint8_t ch_buf = rx_buf[(rx_tail + i + j) % UART2_RX_BUF_SIZE];
            if (ch_buf != (uint8_t)str[j])
                break;
        }
        if (j == len)
            return 1;
    }
    return 0;
}

/**
 * @brief   等待环形缓冲区中出现指定字符串，同时将数据透传到电脑
 * @param   expected: 期望出现的字符串
 * @param   timeout_ms: 超时时间（毫秒）
 * @retval  1: 成功, 0: 超时
 */
int wait_for_response(const char *expected, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    char resp_buf[128] = {0};
    int idx = 0;
    int ch;

    while (HAL_GetTick() - start < timeout_ms)
    {
        while ((ch = uart2_getc()) != -1)
        {
            HAL_UART_Transmit(&g_uart1_handle, (uint8_t *)&ch, 1, 10);
            if (idx < sizeof(resp_buf) - 1)
            {
                resp_buf[idx++] = ch;
                resp_buf[idx] = '\0';
            }
            if (strstr(resp_buf, expected) != NULL)
            {
                return 1;
            }
        }
        delay_ms(5);
    }
    printf("Timeout waiting for '%s'\r\n", expected);
    return 0;
}

/**
 * @brief   发送AT命令并等待OK响应
 * @param   cmd: AT命令字符串（需包含 \r\n 结尾）
 * @retval  1: 成功, 0: 失败
 */
int send_at_cmd(const char *cmd)
{
    uart2_flush(); // 清空环形缓冲区，丢弃旧数据
    printf("[CMD] %s", cmd);
    HAL_UART_Transmit(&g_uart2_handle, (uint8_t *)cmd, strlen(cmd), 100);
    return wait_for_response("OK", 3000);
}

/**
 * @brief   等待Wi-Fi连接成功（检测到 "WIFI GOT IP" 或超时）
 * @param   timeout_ms: 超时时间（毫秒）
 * @retval  1: 连接成功, 0: 超时
 */
int wait_for_wifi_connected(uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    int ch;
    while (HAL_GetTick() - start < timeout_ms)
    {
        while ((ch = uart2_getc()) != -1)
        {
            HAL_UART_Transmit(&g_uart1_handle, (uint8_t *)&ch, 1, 10);
        }
        if (uart2_find_string("WIFI GOT IP"))
        {
            return 1;
        }
        delay_ms(100);
    }
    return 0;
}

/**
 * @brief   自动连接Wi-Fi（使用配置中的SSID和密码）
 * @retval  1: 连接成功, 0: 失败
 */
int auto_connect_wifi(const char *ssid, const char *pwd)
{
    char cmd[96];
    int ch;
    char line_buf[128];
    int idx = 0;
    uint32_t start;

    // 设置为 Station 模式
    if (!send_at_cmd("AT+CWMODE=1\r\n"))
    {
        printf("Set Station mode failed.\r\n");
        return 0;
    }

    // 构造连接命令
    snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"\r\n", ssid, pwd);
    printf("[CMD] %s", cmd);
    uart2_flush();
    HAL_UART_Transmit(&g_uart2_handle, (uint8_t *)cmd, strlen(cmd), 100);

    // 状态标志
    int got_ip = 0;
    int got_ok = 0;
    int error = 0;
    start = HAL_GetTick();

    // 清空行缓冲区
    memset(line_buf, 0, sizeof(line_buf));
    idx = 0;

    while (HAL_GetTick() - start < 30000) // 总超时30秒
    {
        while ((ch = uart2_getc()) != -1)
        {
            HAL_UART_Transmit(&g_uart1_handle, (uint8_t *)&ch, 1, 10);

            if (ch == '\n')
            {
                line_buf[idx] = '\0'; // 一行结束
                // 分析这一行
                if (strstr(line_buf, "WIFI GOT IP") != NULL)
                {
                    got_ip = 1;
                }
                else if (strstr(line_buf, "OK") != NULL)
                {
                    got_ok = 1;
                }
                else if (strstr(line_buf, "ERROR") != NULL || strstr(line_buf, "FAIL") != NULL)
                {
                    error = 1;
                }
                // 打印行内容（可选，便于调试）
                // printf("Line: %s\r\n", line_buf);
                idx = 0;
                memset(line_buf, 0, sizeof(line_buf));
            }
            else if (ch != '\r')
            {
                if (idx < sizeof(line_buf) - 1)
                {
                    line_buf[idx++] = (char)ch;
                }
            }
        }

        // 判断结果
        if (error)
        {
            printf("Wi-Fi connection command failed.\r\n");
            return 0;
        }
        if (got_ip)
        {
            printf("Wi-Fi connected and IP obtained.\r\n");
            send_at_cmd("AT+SYSSTORE=1\r\n");
            return 1;
        }
        // 如果已经收到 OK 但还没 IP，继续等待 IP
        // 注意：通常 IP 在 OK 之前出现，所以这个判断顺序 OK

        delay_ms(10);
    }

    printf("Timeout waiting for Wi-Fi connection.\r\n");
    return 0;
}