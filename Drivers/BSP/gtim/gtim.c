#include "gtim.h"

TIM_HandleTypeDef g_timx_pwm_chy_handle;
uint16_t current_pulse = ANGLE_TO_PULSE(90); // 初始90度
servo_move_t servo_move = {0, 0, 0, 0, 0};

// 定时器PWM初始化
void gtim_timx_pwm_chy_init(uint16_t arr, uint16_t psc)
{
    TIM_OC_InitTypeDef timx_oc_pwm_chy = {0};

    g_timx_pwm_chy_handle.Instance = GTIM_TIMX_PWM;
    g_timx_pwm_chy_handle.Init.Prescaler = psc;
    g_timx_pwm_chy_handle.Init.CounterMode = TIM_COUNTERMODE_UP;
    g_timx_pwm_chy_handle.Init.Period = arr;
    HAL_TIM_PWM_Init(&g_timx_pwm_chy_handle);

    timx_oc_pwm_chy.OCMode = TIM_OCMODE_PWM1;
    timx_oc_pwm_chy.Pulse = current_pulse;
    timx_oc_pwm_chy.OCPolarity = TIM_OCPOLARITY_HIGH;
    HAL_TIM_PWM_ConfigChannel(&g_timx_pwm_chy_handle, &timx_oc_pwm_chy, GTIM_TIMX_PWM_CHY);
    HAL_TIM_PWM_Start(&g_timx_pwm_chy_handle, GTIM_TIMX_PWM_CHY);
}

// 底层MSP初始化（仅一次）
void HAL_TIM_PWM_MspInit(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == GTIM_TIMX_PWM)
    {
        GPIO_InitTypeDef gpio_init_struct;
        __HAL_RCC_GPIOF_CLK_ENABLE();
        __HAL_RCC_TIM10_CLK_ENABLE();

        gpio_init_struct.Pin = GTIM_TIMX_PWM_CHY_GPIO_PIN;
        gpio_init_struct.Mode = GPIO_MODE_AF_PP;
        gpio_init_struct.Pull = GPIO_PULLUP;
        gpio_init_struct.Speed = GPIO_SPEED_FREQ_HIGH;
        gpio_init_struct.Alternate = GTIM_TIMX_PWM_CHY_GPIO_AF;
        HAL_GPIO_Init(GTIM_TIMX_PWM_CHY_GPIO_PORT, &gpio_init_struct);
    }
}

// 启动非阻塞移动
void servo_start_move(uint16_t target_angle, uint16_t move_time_ms)
{
    uint16_t target_pulse = ANGLE_TO_PULSE(target_angle);
    if (target_pulse == current_pulse)
    {
        servo_move.is_moving = 0;
        return;
    }
    servo_move.start_pulse = current_pulse;
    servo_move.target_pulse = target_pulse;
    servo_move.start_time = HAL_GetTick();
    servo_move.duration = move_time_ms;
    servo_move.is_moving = 1;
}

// 更新移动（需在主循环周期调用）
void servo_update(void)
{
    uint32_t now, elapsed; // 声明放在最前面

    if (!servo_move.is_moving)
        return;

    now = HAL_GetTick();
    elapsed = now - servo_move.start_time;

    if (elapsed >= servo_move.duration)
    {
        current_pulse = servo_move.target_pulse;
        __HAL_TIM_SET_COMPARE(&g_timx_pwm_chy_handle, GTIM_TIMX_PWM_CHY, current_pulse);
        servo_move.is_moving = 0;
    }
    else
    {
        int32_t delta = servo_move.target_pulse - servo_move.start_pulse;
        uint16_t new_pulse = servo_move.start_pulse + (delta * elapsed) / servo_move.duration;
        if (new_pulse != current_pulse)
        {
            current_pulse = new_pulse;
            __HAL_TIM_SET_COMPARE(&g_timx_pwm_chy_handle, GTIM_TIMX_PWM_CHY, current_pulse);
        }
    }
}

// 可选：保留原有的步进式移动（非阻塞步进，但按固定步长）
void servo_slow_move(void)
{
    static uint16_t target_pulse_local = ANGLE_TO_PULSE(90);
    if (current_pulse < target_pulse_local)
    {
        current_pulse += 10;
        if (current_pulse > target_pulse_local)
            current_pulse = target_pulse_local;
        __HAL_TIM_SET_COMPARE(&g_timx_pwm_chy_handle, GTIM_TIMX_PWM_CHY, current_pulse);
    }
    else if (current_pulse > target_pulse_local)
    {
        current_pulse -= 10;
        if (current_pulse < target_pulse_local)
            current_pulse = target_pulse_local;
        __HAL_TIM_SET_COMPARE(&g_timx_pwm_chy_handle, GTIM_TIMX_PWM_CHY, current_pulse);
    }
}

/**
 * @brief 停止舵机移动，保持当前位置
 */
void servo_stop(void)
{
    if (servo_move.is_moving)
    {
        servo_move.is_moving = 0;
        // 当前脉宽已经是停止时的位置，无需再设置
    }
}