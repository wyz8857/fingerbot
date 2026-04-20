#include "esp32_if.h"
#include "uart2.h"
#include "delay.h"
#include "usart.h"
#include "./config_flash/config_flash.h"
#include <string.h>
#include <stdio.h>

#define ESP32_CMD_TIMEOUT 5000

uint8_t esp32_send_cmd_wait_response(const uint8_t *cmd_data, uint16_t cmd_len,
                                     const char *expected_response, uint32_t timeout_ms)
{
    uint32_t start_tick;
    uint8_t rx_char;
    char response[128] = {0};
    uint16_t idx = 0;

    // 等待 TX 寄存器空（确保上一字节已发出）
    while (__HAL_UART_GET_FLAG(&g_uart2_handle, UART_FLAG_TXE) == RESET)
        ;

    printf("[ESP32] Sending: ");
    for (uint16_t i = 0; i < cmd_len; i++)
        printf("%02X ", cmd_data[i]);
    printf("\r\n");

    HAL_UART_Transmit(&g_uart2_handle, (uint8_t *)cmd_data, cmd_len, 100);

    start_tick = HAL_GetTick();
    while (HAL_GetTick() - start_tick < timeout_ms)
    {
        if (uart2_receive_byte_nonblock(&rx_char))
        {
            if (idx < sizeof(response) - 1)
            {
                response[idx++] = rx_char;
                response[idx] = '\0';
            }
            if (strstr(response, expected_response) != NULL)
            {
                printf("[ESP32] Response: %s", response);
                return 1;
            }
        }
        delay_ms(5);
    }

    printf("[ESP32] Timeout waiting for '%s', got %d bytes: %s\r\n", expected_response, idx, response);
    return 0;
}
void esp32_init_blufi(void)
{
    uint8_t retry_count = 0;
    char cmd_str[64];
    uint8_t cmd_data[64];
    uint16_t cmd_len;
    uint8_t rx_char;
    uint32_t start_tick;

    printf("\r\n=== Initializing ESP32 BluFi ===\r\n");

    // 1. 等待 ESP32 启动并输出 "ready"（超时 5 秒）
    start_tick = HAL_GetTick();
    uint8_t ready_received = 0;
    char boot_msg[64] = {0};
    uint8_t idx = 0;

    printf("Waiting for ESP32 ready...\r\n");
    while (HAL_GetTick() - start_tick < 5000)
    {
        if (HAL_UART_Receive(&g_uart2_handle, &rx_char, 1, 0) == HAL_OK)
        {
            if (idx < sizeof(boot_msg) - 1)
            {
                boot_msg[idx++] = rx_char;
                boot_msg[idx] = '\0';
            }
            if (strstr(boot_msg, "ready") != NULL)
            {
                ready_received = 1;
                break;
            }
        }
        delay_ms(10);
    }

    if (ready_received)
    {
        printf("ESP32 ready detected: %s\r\n", boot_msg);
    }
    else
    {
        printf("ESP32 ready not detected, proceeding anyway...\r\n");
    }

    // 2. 额外稳定延时（重要！）
    delay_ms(500);

    // 3. 清空残留缓冲区
    while (HAL_UART_Receive(&g_uart2_handle, &rx_char, 1, 0) == HAL_OK)
        ;

    // 4. 发送一个换行唤醒（模拟手动按回车）
    HAL_UART_Transmit(&g_uart2_handle, (uint8_t *)"\r\n", 2, 100);
    delay_ms(200);

    // 5. 开始 AT 命令序列
    while (1)
    {
        retry_count++;
        printf("--- Attempt %d ---\r\n", retry_count);

        // 发送 "AT\r\n"
        cmd_data[0] = 'A';
        cmd_data[1] = 'T';
        cmd_data[2] = '\r';
        cmd_data[3] = '\n';
        cmd_len = 4;
        if (!esp32_send_cmd_wait_response(cmd_data, cmd_len, "OK", ESP32_CMD_TIMEOUT))
        {
            delay_ms(1000);
            continue;
        }

        // 设置蓝牙名称
        snprintf(cmd_str, sizeof(cmd_str), "AT+BLUFINAME=\"%s\"\r\n", g_device_config.blufi_name);
        cmd_len = strlen(cmd_str);
        memcpy(cmd_data, cmd_str, cmd_len);
        if (!esp32_send_cmd_wait_response(cmd_data, cmd_len, "OK", ESP32_CMD_TIMEOUT))
        {
            delay_ms(1000);
            continue;
        }

        // 开启 BluFi
        snprintf(cmd_str, sizeof(cmd_str), "AT+BLUFI=1\r\n");
        cmd_len = strlen(cmd_str);
        memcpy(cmd_data, cmd_str, cmd_len);
        if (!esp32_send_cmd_wait_response(cmd_data, cmd_len, "OK", ESP32_CMD_TIMEOUT))
        {
            delay_ms(1000);
            continue;
        }

        printf("=== ESP32 BluFi initialized successfully! ===\r\n");
        printf("Bluetooth device name: %s\r\n\r\n", g_device_config.blufi_name);
        break;
    }
}