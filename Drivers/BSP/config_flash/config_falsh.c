#include "config_flash.h"
#include "stm32f4xx_hal.h"
#include <string.h>
#include <stdio.h>

device_config_t g_device_config;

// 解锁Flash
static void Flash_Unlock(void)
{
    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_OPERR | FLASH_FLAG_WRPERR |
                           FLASH_FLAG_PGAERR | FLASH_FLAG_PGPERR | FLASH_FLAG_PGSERR);
}

// 锁定Flash
static void Flash_Lock(void)
{
    HAL_FLASH_Lock();
}

// 擦除配置扇区
static uint8_t Flash_EraseConfigSector(void)
{
    FLASH_EraseInitTypeDef EraseInitStruct;
    uint32_t SectorError = 0;

    Flash_Unlock();
    EraseInitStruct.TypeErase = FLASH_TYPEERASE_SECTORS;
    EraseInitStruct.Sector = FLASH_SECTOR_11; // 0x080E0000
    EraseInitStruct.NbSectors = 1;
    EraseInitStruct.VoltageRange = FLASH_VOLTAGE_RANGE_3;

    if (HAL_FLASHEx_Erase(&EraseInitStruct, &SectorError) != HAL_OK)
    {
        Flash_Lock();
        return 0;
    }
    Flash_Lock();
    return 1;
}

// 写入配置
static uint8_t Flash_WriteConfig(device_config_t *pConfig)
{
    uint32_t *pSrc = (uint32_t *)pConfig;
    uint32_t addr = CONFIG_SECTOR_ADDR;
    uint32_t size_words = (sizeof(device_config_t) + 3) / 4;

    Flash_Unlock();
    for (uint32_t i = 0; i < size_words; i++)
    {
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, *pSrc) != HAL_OK)
        {
            Flash_Lock();
            return 0;
        }
        addr += 4;
        pSrc++;
    }
    Flash_Lock();
    return 1;
}

// 读取配置
static void Flash_ReadConfig(device_config_t *pConfig)
{
    uint32_t *pDst = (uint32_t *)pConfig;
    uint32_t addr = CONFIG_SECTOR_ADDR;
    uint32_t size_words = (sizeof(device_config_t) + 3) / 4;

    for (uint32_t i = 0; i < size_words; i++)
    {
        *pDst = *(__IO uint32_t *)addr;
        addr += 4;
        pDst++;
    }
}

void Config_LoadDefaults(void)
{
    g_device_config.magic = CONFIG_MAGIC;
    strcpy(g_device_config.mqtt_broker, SERVICE_IP);
    g_device_config.mqtt_port = 1883;
    strcpy(g_device_config.mqtt_clientid, "fingerbot_001");
    strcpy(g_device_config.mqtt_username, "fingerbot_001");
    strcpy(g_device_config.mqtt_password, "123456");
    strcpy(g_device_config.topic, "device/fingerbot_001/control");
    strcpy(g_device_config.blufi_name, "FingerBot");
    strcpy(g_device_config.wifi_ssid, "wyz"); // Wi-Fi SSID
    strcpy(g_device_config.wifi_pwd, "wyz.123456");
}

// 初始化配置（读取或创建默认）
void Config_Init(void)
{
    Flash_ReadConfig(&g_device_config);
    if (g_device_config.magic != CONFIG_MAGIC)
    {
        printf("No valid config found, creating default...\r\n");
        Config_LoadDefaults();
        Flash_EraseConfigSector();
        Flash_WriteConfig(&g_device_config);
    }
    else
    {
        printf("Config loaded from Flash.\r\n");
    }
    printf("MQTT Broker: %s:%d\r\n", g_device_config.mqtt_broker, g_device_config.mqtt_port);
    printf("Client ID: %s\r\n", g_device_config.mqtt_clientid);
}

// 保存当前配置到Flash
void Config_Save(void)
{
    Flash_EraseConfigSector();
    if (Flash_WriteConfig(&g_device_config))
    {
        printf("Config saved to Flash.\r\n");
    }
    else
    {
        printf("Config save failed!\r\n");
    }
}