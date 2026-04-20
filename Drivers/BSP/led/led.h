#ifndef __LED_H
#define __LED_H

#include "sys.h"

#define LED0_PIN GPIO_PIN_9
#define LED0_PORT GPIOF
#define LED1_PIN GPIO_PIN_10
#define LED1_PORT GPIOF

void LED_Init(void);
void LED0_On(void);
void LED0_Off(void);
void LED0_Toggle(void);
void LED1_On(void);
void LED1_Off(void);
void LED1_Toggle(void);

#endif