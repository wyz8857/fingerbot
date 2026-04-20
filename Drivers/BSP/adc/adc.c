#include "adc.h"
#include "delay.h"

static ADC_HandleTypeDef hadc1;

/**
 * @brief 初始化 ADC1 通道5 (PA5)
 */
void ADC1_Init(void)
{
    ADC_ChannelConfTypeDef sConfig = {0};

    /* 1. 使能时钟 */
    __HAL_RCC_ADC1_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    /* 2. 配置 PA1 为模拟输入 */
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GPIO_PIN_5;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* 3. ADC 基本配置 */
    hadc1.Instance = ADC1;
    hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4; /* 84MHz/4 = 21MHz */
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode = DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE; /* 单次转换 */
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 1;
    hadc1.Init.DMAContinuousRequests = DISABLE;
    hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    HAL_ADC_Init(&hadc1);

    /* 4. 配置通道 */
    sConfig.Channel = ADC_CHANNEL_5; /* PA1 -> ADC1_IN1 */
    sConfig.Rank = 1;
    sConfig.SamplingTime = ADC_SAMPLETIME_480CYCLES; /* 采样时间，提高稳定性 */
    HAL_ADC_ConfigChannel(&hadc1, &sConfig);
}

/**
 * @brief 获取 ADC 转换值 (阻塞方式)
 * @retval 12位ADC原始值 (0~4095)
 */
uint16_t ADC1_GetValue(void)
{
    HAL_ADC_Start(&hadc1);                               /* 启动转换 */
    if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) /* 等待转换完成 */
    {
        return HAL_ADC_GetValue(&hadc1);
    }
    return 0;
}