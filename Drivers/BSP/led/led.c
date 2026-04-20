#include "led.h"
#include "stm32f4xx_hal.h"

void LED_Init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOF_CLK_ENABLE();
    gpio.Pin = LED0_PIN | LED1_PIN;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOF, &gpio);
    LED0_Off();
    LED1_Off();
}

void LED0_On(void) { HAL_GPIO_WritePin(LED0_PORT, LED0_PIN, GPIO_PIN_RESET); }
void LED0_Off(void) { HAL_GPIO_WritePin(LED0_PORT, LED0_PIN, GPIO_PIN_SET); }
void LED0_Toggle(void) { HAL_GPIO_TogglePin(LED0_PORT, LED0_PIN); }

void LED1_On(void) { HAL_GPIO_WritePin(LED1_PORT, LED1_PIN, GPIO_PIN_RESET); }
void LED1_Off(void) { HAL_GPIO_WritePin(LED1_PORT, LED1_PIN, GPIO_PIN_SET); }
void LED1_Toggle(void) { HAL_GPIO_TogglePin(LED1_PORT, LED1_PIN); }