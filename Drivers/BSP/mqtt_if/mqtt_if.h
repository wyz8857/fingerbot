#ifndef __MQTT_IF_H
#define __MQTT_IF_H

#include "stdint.h"

#define MQTT_LINK_ID 0

void MQTT_Init(void);
void MQTT_Connect(void);
void MQTT_Subscribe(void);
void MQTT_Publish(const char *topic, const char *payload);
void MQTT_ProcessURC(uint8_t data); // 处理URC上报
uint8_t MQTT_IsConnected(void);
uint8_t MQTT_HasNewCommand(char *payload, uint16_t max_len); // 提取新指令

#endif