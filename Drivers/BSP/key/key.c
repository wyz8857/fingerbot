#include "key.h"
#include "delay.h"

void KEY_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOE_CLK_ENABLE();

    GPIO_InitStruct.Pin = KEY0_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP; // KEY0 按下为低电平，外接上拉
    HAL_GPIO_Init(KEY0_PORT, &GPIO_InitStruct);
}

/**
 * @brief 扫描按键，带消抖
 * @retval 1: 按键按下（从松开到按下）
 */
uint8_t KEY_Scan(void)
{
    static uint8_t key_up = 1; // 按键松开标志
    if (key_up && HAL_GPIO_ReadPin(KEY0_PORT, KEY0_PIN) == GPIO_PIN_RESET)
    {
        delay_ms(20); // 消抖
        key_up = 0;
        if (HAL_GPIO_ReadPin(KEY0_PORT, KEY0_PIN) == GPIO_PIN_RESET)
            return 1;
    }
    else if (HAL_GPIO_ReadPin(KEY0_PORT, KEY0_PIN) == GPIO_PIN_SET)
    {
        key_up = 1;
    }
    return 0;
}