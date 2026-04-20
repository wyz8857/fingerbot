#ifndef __PROTOCOL_H
#define __PROTOCOL_H

#include "stdint.h"

#define PROTOCOL_BUF_SIZE 256
#define STATUS_SUCCESS 0       // 压力触发成功
#define STATUS_NO_PRESSURE 100 // 未按压到
#define STATUS_BUSY 101        // 设备忙

// 消息类型定义
typedef enum
{
    MSG_TYPE_CONTROL = 0,  // 控制指令
    MSG_TYPE_STATUS = 1,   // 状态上报
    MSG_TYPE_HEARTBEAT = 2 // 心跳
} msg_type_t;

// 控制指令数据结构
typedef struct
{
    uint16_t angle;
    uint16_t duration;
} control_msg_t;

// 状态上报数据结构
typedef struct
{
    int16_t code;
    char msg[64];
} status_msg_t;

// 协议解析状态
typedef struct
{
    uint8_t buf[PROTOCOL_BUF_SIZE];
    uint16_t index;
    uint8_t recv_flag; // 1表示接收到完整一帧
} protocol_parser_t;

void protocol_init(void);
void protocol_send_control(uint16_t angle, uint16_t duration);
void protocol_send_status(int16_t code, const char *msg);
void protocol_send_heartbeat(void);
void protocol_uart_rx_handler(uint8_t data); // 需在串口接收中断/轮询中调用
int protocol_parse(control_msg_t *ctrl);     // 解析出控制指令，返回1表示有新指令
void protocol_send_state(int16_t code, uint16_t angle);

#endif
