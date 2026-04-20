#include "pwm.h"

static TIM_HandleTypeDef htim3;

/**
 * @brief 初始化 TIM3_CH1 (PA6) 输出 50Hz PWM
 *        用于驱动 SG90 舵机
 */
void TIM3_PWM_Init(void)
{
    TIM_OC_InitTypeDef sConfigOC = {0};

    // 清零句柄（必须）
    memset(&htim3, 0, sizeof(htim3));

    __HAL_RCC_TIM3_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GPIO_PIN_6;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF2_TIM3;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    htim3.Instance = TIM3;
    htim3.Init.Prescaler = 84 - 1;
    htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim3.Init.Period = 20000 - 1;
    htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    HAL_TIM_PWM_Init(&htim3);

    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 500;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_1);

    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
}

/**
 * @brief 设置舵机角度
 * @param angle 角度值 (0 ~ 180)
 */
void SG90_SetAngle(uint8_t angle)
{
    uint32_t pulse;

    /* 限制角度范围 */
    if (angle > 180)
        angle = 180;

    /* 计算脉宽：0度=0.5ms，180度=2.5ms */
    pulse = 500 + (uint32_t)((float)angle / 180.0f * 2000.0f);

    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, pulse);
}