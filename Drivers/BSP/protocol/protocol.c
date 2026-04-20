#include "protocol.h"
#include "uart2.h"
#include "usart.h"
#include <string.h>
#include <stdio.h>
#include "cJSON.h"

static protocol_parser_t parser;

void protocol_init(void)
{
    memset(&parser, 0, sizeof(parser));
}

// 发送JSON数据（阻塞方式，逐字节发送）
static void send_json_string(const char *json_str)
{
    while (*json_str)
    {
        uart2_send_byte((uint8_t)*json_str);
        json_str++;
    }
}

void protocol_send_control(uint16_t angle, uint16_t duration)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "control");
    cJSON_AddNumberToObject(root, "angle", angle);
    cJSON_AddNumberToObject(root, "duration", duration);
    char *json_str = cJSON_PrintUnformatted(root);
    send_json_string(json_str);
    send_json_string("\n"); // 以换行符作为帧结束
    cJSON_Delete(root);
    free(json_str);
}

void protocol_send_status(int16_t code, const char *msg)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "status");
    cJSON_AddNumberToObject(root, "code", code);
    cJSON_AddStringToObject(root, "msg", msg);
    char *json_str = cJSON_PrintUnformatted(root);
    send_json_string(json_str);
    send_json_string("\n");
    cJSON_Delete(root);
    free(json_str);
}

void protocol_send_heartbeat(void)
{
    const char *hb = "{\"type\":\"heartbeat\"}\n";
    send_json_string(hb);
}

// 在串口接收中断或轮询中，每收到一个字节调用此函数
void protocol_uart_rx_handler(uint8_t data)
{
    if (parser.index >= PROTOCOL_BUF_SIZE - 1)
    {
        parser.index = 0; // 溢出重置
        memset(parser.buf, 0, PROTOCOL_BUF_SIZE);
    }
    parser.buf[parser.index++] = data;
    if (data == '\n')
    {
        parser.buf[parser.index] = '\0';
        parser.recv_flag = 1;
        parser.index = 0;
    }
}

// 解析收到的JSON，提取控制指令
int protocol_parse(control_msg_t *ctrl)
{
    if (!parser.recv_flag)
        return 0;
    parser.recv_flag = 0;

    cJSON *root = cJSON_Parse((const char *)parser.buf);
    if (!root)
        return 0;

    cJSON *type = cJSON_GetObjectItem(root, "type");
    if (type && cJSON_IsString(type) && strcmp(type->valuestring, "control") == 0)
    {
        cJSON *angle = cJSON_GetObjectItem(root, "angle");
        cJSON *duration = cJSON_GetObjectItem(root, "duration");
        if (cJSON_IsNumber(angle))
        {
            ctrl->angle = (uint16_t)angle->valueint;
            // duration可选，默认为0
            ctrl->duration = cJSON_IsNumber(duration) ? (uint16_t)duration->valueint : 0;
            cJSON_Delete(root);
            return 1;
        }
    }
    cJSON_Delete(root);
    return 0;
}

void protocol_send_state(int16_t code, uint16_t angle)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "type", "state");
    cJSON_AddNumberToObject(root, "code", code);
    cJSON_AddNumberToObject(root, "angle", angle);
    char *json_str = cJSON_PrintUnformatted(root);
    send_json_string(json_str);
    send_json_string("\n");
    cJSON_Delete(root);
    cJSON_free(json_str);
}
