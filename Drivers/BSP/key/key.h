#ifndef __KEY_H
#define __KEY_H

#include "sys.h"

#define KEY0_PIN GPIO_PIN_4
#define KEY0_PORT GPIOE

void KEY_Init(void);
uint8_t KEY_Scan(void); // 返回按键状态（1表示按下）

#endif