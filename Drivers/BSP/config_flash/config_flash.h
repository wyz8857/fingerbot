#ifndef __CONFIG_FLASH_H
#define __CONFIG_FLASH_H

#include "stdint.h"

// 配置数据存储扇区（使用最后128KB扇区）
#define CONFIG_SECTOR_NUM 11
#define CONFIG_SECTOR_ADDR 0x080E0000
#define SERVICE_IP "106.53.106.171"

// 魔术字，用于判断配置是否有效
#define CONFIG_MAGIC 0xDEADBEEF

// 设备配置结构体
#pragma pack(push, 1)
typedef struct
{
    uint32_t magic;         // 魔术字
    char mqtt_broker[64];   // MQTT服务器IP/域名
    uint16_t mqtt_port;     // MQTT端口
    char mqtt_clientid[32]; // 客户端ID
    char mqtt_username[32]; // 用户名
    char mqtt_password[32]; // 密码
    char topic[64];         // 订阅和发布共用主题
    char blufi_name[16];    // 蓝牙名称
    char wifi_ssid[32];     // Wi-Fi SSID
    char wifi_pwd[32];      // Wi-Fi 密码
} device_config_t;
#pragma pack(pop)

extern device_config_t g_device_config;

void Config_Init(void);
void Config_Save(void);
void Config_LoadDefaults(void);

#endif