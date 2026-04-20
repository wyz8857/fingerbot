#ifndef __PWM_H
#define __PWM_H

#include "sys.h"

void TIM3_PWM_Init(void);
void SG90_SetAngle(uint8_t angle); /* 0 ~ 180 度 */

#endif