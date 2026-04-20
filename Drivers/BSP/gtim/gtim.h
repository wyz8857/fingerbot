#ifndef __GTIM_H
#define __GTIM_H

#include "stm32f4xx_hal.h"

/***************************** 用户配置 *****************************/
#define GTIM_TIMX_PWM_CHY_GPIO_PORT GPIOF
#define GTIM_TIMX_PWM_CHY_GPIO_PIN GPIO_PIN_6
#define GTIM_TIMX_PWM_CHY_GPIO_AF GPIO_AF3_TIM10

#define GTIM_TIMX_PWM TIM10
#define GTIM_TIMX_PWM_CHY TIM_CHANNEL_1

// 角度与脉宽转换 (0~180度 -> 500~2500us)
#define ANGLE_TO_PULSE(angle) (500 + (uint32_t)((angle) * 2000) / 180)
#define PULSE_TO_ANGLE(pulse) (((pulse) - 500) * 180 / 2000)
/*******************************************************************/

// 舵机移动控制结构体
typedef struct
{
    uint16_t target_pulse; // 目标脉宽
    uint16_t start_pulse;  // 起始脉宽
    uint32_t start_time;   // 起始时间(ms)
    uint32_t duration;     // 移动总时间(ms)
    uint8_t is_moving;     // 是否正在移动
} servo_move_t;

// 外部全局变量
extern TIM_HandleTypeDef g_timx_pwm_chy_handle;
extern uint16_t current_pulse;
extern servo_move_t servo_move;

// 函数声明
void gtim_timx_pwm_chy_init(uint16_t arr, uint16_t psc);
void servo_slow_move(void); // 步进式移动（保留）
void servo_start_move(uint16_t target_angle, uint16_t move_time_ms);
void servo_update(void);
void servo_stop(void); // 停止当前移动，保持当前位置

#endif