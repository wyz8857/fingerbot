#include "mqtt_if.h"
#include "./config_flash/config_flash.h"
#include "uart2.h"
#include "delay.h"
#include "usart.h"
#include "./esp32_if/esp32_if.h"
#include <string.h>
#include <stdio.h>

static uint8_t mqtt_connected = 0;
static char urc_buffer[512];
static uint16_t urc_idx = 0;
static char last_payload[256];

// 等待URC字符串
static uint8_t wait_for_urc(const char *expected, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    while (HAL_GetTick() - start < timeout_ms)
    {
        if (strstr(urc_buffer, expected) != NULL)
            return 1;
        delay_ms(10);
    }
    return 0;
}

// URC处理（在串口接收循环中调用）
void MQTT_ProcessURC(uint8_t data)
{
    if (urc_idx < sizeof(urc_buffer) - 1)
    {
        urc_buffer[urc_idx++] = data;
        urc_buffer[urc_idx] = '\0';
    }

    if (data == '\n')
    {
        // 打印完整URC，方便观察
        printf("[URC] %s", urc_buffer);

        if (strstr(urc_buffer, "+MQTTCONNECTED") != NULL)
        {
            mqtt_connected = 1;
            printf("MQTT Connected!\r\n");
        }
        else if (strstr(urc_buffer, "+MQTTDISCONNECTED") != NULL)
        {
            mqtt_connected = 0;
            printf("MQTT Disconnected!\r\n");
        }
        else if (strstr(urc_buffer, "+MQTTSUBRECV") != NULL)
        {
            // 提取payload
            char *p = strchr(urc_buffer, ',');
            if (p)
                p = strchr(p + 1, ',');
            if (p)
                p = strchr(p + 1, ',');
            if (p)
            {
                strcpy(last_payload, p + 1);
                char *nl = strchr(last_payload, '\n');
                if (nl)
                    *nl = '\0';
                printf("MQTT CMD received: %s\r\n", last_payload);
            }
        }
        urc_idx = 0;
        memset(urc_buffer, 0, sizeof(urc_buffer));
    }
}

// 初始化MQTT用户配置
void MQTT_Init(void)
{
    char cmd[128];
    snprintf(cmd, sizeof(cmd),
             "AT+MQTTUSERCFG=%d,1,\"%s\",\"%s\",\"%s\",0,0,\"\"\r\n",
             MQTT_LINK_ID,
             g_device_config.mqtt_clientid,
             g_device_config.mqtt_username,
             g_device_config.mqtt_password);

    uart2_flush();
    printf("[CMD] %s", cmd);
    HAL_UART_Transmit(&g_uart2_handle, (uint8_t *)cmd, strlen(cmd), 100);

    // 等待 OK 或超时（容忍失败）
    uint32_t start = HAL_GetTick();
    while (HAL_GetTick() - start < 3000)
    {
        int ch;
        while ((ch = uart2_getc()) != -1)
        {
            HAL_UART_Transmit(&g_uart1_handle, (uint8_t *)&ch, 1, 10);
        }
        if (uart2_find_string("OK"))
        {
            printf("MQTT user config OK.\r\n");
            return;
        }
        delay_ms(50);
    }
    printf("MQTT user config may already exist (ignored).\r\n");
}

// 连接MQTT Broker
void MQTT_Connect(void)
{
    char cmd[128];
    snprintf(cmd, sizeof(cmd),
             "AT+MQTTCONN=%d,\"%s\",%d,1\r\n",
             MQTT_LINK_ID,
             g_device_config.mqtt_broker,
             g_device_config.mqtt_port);

    // 清空缓冲区，发送连接命令
    uart2_flush();
    printf("[CMD] %s", cmd);
    HAL_UART_Transmit(&g_uart2_handle, (uint8_t *)cmd, strlen(cmd), 100);

    // 等待连接成功URC（最多10秒）
    uint32_t start = HAL_GetTick();
    mqtt_connected = 0;
    while (HAL_GetTick() - start < 10000)
    {
        // 处理接收到的数据，触发URC解析
        int ch;
        while ((ch = uart2_getc()) != -1)
        {
            MQTT_ProcessURC((uint8_t)ch);
            HAL_UART_Transmit(&g_uart1_handle, (uint8_t *)&ch, 1, 10);
        }
        if (mqtt_connected)
        {
            printf("MQTT Connected!\r\n");
            return;
        }
        delay_ms(50);
    }
    printf("MQTT Connection timeout.\r\n");
}

// 订阅控制主题
void MQTT_Subscribe(void)
{
    if (!mqtt_connected)
        return;
    char cmd[128];
    snprintf(cmd, sizeof(cmd),
             "AT+MQTTSUB=%d,\"%s\",1\r\n",
             MQTT_LINK_ID,
             g_device_config.topic); // <-- 改为 topic
    send_at_cmd(cmd);
}

// 转义JSON字符串中的双引号
static void escape_json(const char *src, char *dst, size_t dst_size)
{
    size_t i = 0, j = 0;
    while (src[i] && j < dst_size - 1)
    {
        if (src[i] == '"')
        {
            if (j + 2 >= dst_size)
                break;
            dst[j++] = '\\';
            dst[j++] = '"';
        }
        else
        {
            dst[j++] = src[i];
        }
        i++;
    }
    dst[j] = '\0';
}

void MQTT_Publish(const char *topic, const char *payload)
{
    if (!mqtt_connected)
        return;

    uint16_t len = strlen(payload);

    char cmd[128];
    snprintf(cmd, sizeof(cmd),
             "AT+MQTTPUBRAW=%d,\"%s\",%d,1,0\r\n",
             MQTT_LINK_ID, topic, len);

    uart2_flush();
    printf("[CMD] %s", cmd);
    HAL_UART_Transmit(&g_uart2_handle, (uint8_t *)cmd, strlen(cmd), 100);

    // 等待 '>' 提示符
    uint32_t start = HAL_GetTick();
    int ch;
    while (HAL_GetTick() - start < 3000)
    {
        while ((ch = uart2_getc()) != -1)
        {
            if (ch == '>')
                goto send_payload;
        }
        delay_ms(10);
    }
    printf("MQTTPUBRAW timeout waiting for '>'\r\n");
    return;

send_payload:
    // 直接发送原始 payload，无需转义
    HAL_UART_Transmit(&g_uart2_handle, (uint8_t *)payload, len, 100);
    printf("[PAYLOAD] %s\r\n", payload);
}

uint8_t MQTT_IsConnected(void)
{
    return mqtt_connected;
}

// 提取最新指令的payload，返回1表示有新指令
uint8_t MQTT_HasNewCommand(char *payload, uint16_t max_len)
{
    if (last_payload[0] != '\0')
    {
        strncpy(payload, last_payload, max_len);
        last_payload[0] = '\0';
        return 1;
    }
    return 0;
}