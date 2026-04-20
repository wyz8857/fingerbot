#if 0
#include "stm32f4xx_hal.h"
#include "sys.h"
#include "delay.h"
#include "usart.h"
#include "uart2.h"
#include "./adc/adc.h"
#include "./pwm/pwm.h"
#include "./key/key.h"
#include "malloc.h"
#include "cJSON.h"

int main(void)
{
    uint8_t rx_char1, rx_char2;
    uint32_t now;

    HAL_Init();
    sys_stm32_clock_init(336, 8, 2, 7);
    delay_init(168);

    usart_init(115200); // 电脑通信
    uart2_init(115200); // ESP32通信
    KEY_Init();
    LED_Init();
    Config_Init();

    printf("\r\n=== Enhanced Passthrough Mode ===\r\n");
    printf("Press KEY0 to send 'AT\\r\\n' automatically.\r\n");
    printf("You can also type commands manually.\r\n\r\n");

    printf("PWM test: setting angle 90...\r\n");
    SG90_SetAngle(90);
    delay_ms(2000);
    SG90_SetAngle(0);
    printf("PWM test done.\r\n");

    // 同时打印 TIM3 的关键寄存器值
    printf("TIM3_CR1=0x%08lX, TIM3_CCER=0x%08lX, TIM3_CCR1=%lu\r\n",
           TIM3->CR1, TIM3->CCER, TIM3->CCR1);

    // 等待ESP32稳定
    delay_ms(2000);

    while (1)
    {
        // 1. 电脑 -> ESP32（透传）
        if (HAL_UART_Receive(&g_uart1_handle, &rx_char1, 1, 0) == HAL_OK)
        {
            HAL_UART_Transmit(&g_uart2_handle, &rx_char1, 1, 10);
        }

        // 2. ESP32 -> 电脑（透传）
        int ch;
        while ((ch = uart2_getc()) != -1) // 连续读取环形缓冲区直到空
        {
            HAL_UART_Transmit(&g_uart1_handle, (uint8_t *)&ch, 1, 10);
        }

        // 3. 按键自动发送功能（方便重复测试）

        if (KEY_Scan())
        {
            printf("KEY pressed, rotating to 90 deg\r\n");
            SG90_SetAngle(90);
            delay_ms(2000);
            SG90_SetAngle(0);
        }
        delay_ms(10);
    }
}
#else

#include "stm32f4xx_hal.h"
#include "sys.h"
#include "delay.h"
#include "usart.h"
#include "uart2.h"
#include "./key/key.h"
#include "./led/led.h"
#include "./config_flash/config_flash.h"
#include "./mqtt_if/mqtt_if.h"
#include "./protocol/protocol.h"
#include "cJSON.h"
#include "malloc.h"
#include "./adc/adc.h"
#include "./pwm/pwm.h"
#include <string.h>
#include <stdio.h>

// 舵机参数
#define PRESSURE_THRESHOLD 15
#define ROTATE_SPEED 45.0f // 度/秒
#define ADC_FILTER_SAMPLES 8

// 状态机状态
typedef enum
{
    STATE_IDLE = 0,
    STATE_ROTATING,
    STATE_HOLDING,
    STATE_RETURNING
} servo_state_t;

servo_state_t g_state = STATE_IDLE;
uint8_t g_current_angle = 0;
uint16_t g_target_angle = 0;
uint32_t g_hold_duration = 0;
uint32_t g_hold_start = 0;
uint32_t g_last_step = 0;
float g_angle_accum = 0.0f;
uint16_t g_adc_value = 0;

static uint16_t adc_samples[ADC_FILTER_SAMPLES] = {0};
static uint8_t adc_sample_idx = 0;
static uint8_t adc_sample_count = 0;

uint8_t rx_char1;
int ch;

// LED闪烁函数
static void led_blink_5_times(void)
{
    for (int i = 0; i < 5; i++)
    {
        LED0_On();
        delay_ms(500);
        LED0_Off();
        delay_ms(500);
    }
}

static uint16_t adc_get_filtered(void)
{
    uint32_t sum = 0;
    uint8_t count = (adc_sample_count < ADC_FILTER_SAMPLES) ? adc_sample_count : ADC_FILTER_SAMPLES;
    if (count == 0)
        return 0;
    for (uint8_t i = 0; i < count; i++)
    {
        sum += adc_samples[i];
    }
    return (uint16_t)(sum / count);
}

// 上报状态到MQTT（状态码，消息）
static void report_status(int code)
{
    char payload[64];
    snprintf(payload, sizeof(payload), "{\"type\":\"status\",\"code\":%d}", code);
    MQTT_Publish(g_device_config.topic, payload);
    printf("Reported: %s\r\n", payload);
}
// 解析JSON控制指令
static int parse_control_json(const char *json, uint16_t *angle, uint16_t *duration)
{
    cJSON *root = cJSON_Parse(json);
    if (!root)
        return 0;
    cJSON *type = cJSON_GetObjectItem(root, "type");
    if (!type || !cJSON_IsString(type) || strcmp(type->valuestring, "control") != 0)
    {
        cJSON_Delete(root);
        return 0;
    }
    cJSON *a = cJSON_GetObjectItem(root, "angle");
    cJSON *d = cJSON_GetObjectItem(root, "duration");
    if (cJSON_IsNumber(a))
        *angle = (uint16_t)a->valueint;
    if (cJSON_IsNumber(d))
        *duration = (uint16_t)d->valueint;
    cJSON_Delete(root);
    return 1;
}

int main(void)
{
    HAL_Init();
    sys_stm32_clock_init(336, 8, 2, 7);
    delay_init(168);
    usart_init(115200);
    uart2_init(115200);
    KEY_Init();
    LED_Init();
    ADC1_Init();
    TIM3_PWM_Init();
    Config_Init();
    protocol_init();
    uint8_t wifi_connected = 0;

    cJSON_Hooks hooks;
    hooks.malloc_fn = cJSON_mymalloc;
    hooks.free_fn = cJSON_myfree;
    cJSON_InitHooks(&hooks);

    printf("\r\n=== Smart Servo with MQTT ===\r\n");
    delay_ms(2000);

    if (!send_at_cmd("AT\r\n"))
    {
        printf("AT failed.\r\n");
        while (1)
            ;
    }
    const char *name = (strlen(g_device_config.blufi_name) > 0) ? g_device_config.blufi_name : "FingerBot";
    char cmd[64];
    snprintf(cmd, sizeof(cmd), "AT+BLUFINAME=\"%s\"\r\n", name);
    if (!send_at_cmd(cmd))
    {
        printf("Set BluFi name failed.\r\n");
    }
    if (!send_at_cmd("AT+BLUFI=1\r\n"))
    {
        printf("Enable BluFi failed.\r\n");
        while (1)
            ;
    }
    printf("BluFi ready. Device: %s\r\n", name);

    // ---------- 2. 自动连接Wi-Fi（使用预设凭证）----------
    printf("Auto-connecting to Wi-Fi: %s\r\n", g_device_config.wifi_ssid);
    if (auto_connect_wifi(g_device_config.wifi_ssid, g_device_config.wifi_pwd))
    {
        printf("Wi-Fi connected! IP obtained.\r\n");
        wifi_connected = 1;
    }
    else
    {
        printf("Auto Wi-Fi connection failed.\r\n");
        // 如果自动连接失败，可以等待手机配网（回退方案）
        printf("Waiting for Wi-Fi configuration via EspBluFi (timeout 60s)...\r\n");
        if (wait_for_wifi_connected(60000))
        {
            printf("Wi-Fi connected via BluFi!\r\n");
            wifi_connected = 1;
        }
        else
        {
            printf("Wi-Fi connection timeout. MQTT disabled.\r\n");
            wifi_connected = 0;
            LED0_On(); // 常亮表示Wi-Fi连接失败
        }
    }

    // ---------- MQTT 连接 ----------
    printf("Initializing MQTT...\r\n");
    MQTT_Init();
    delay_ms(500);
    MQTT_Connect();
    uint32_t conn_start = HAL_GetTick();
    while (!MQTT_IsConnected() && (HAL_GetTick() - conn_start < 10000))
    {
        // 处理URC数据
        while ((ch = uart2_getc()) != -1)
        {
            MQTT_ProcessURC((uint8_t)ch);
            HAL_UART_Transmit(&g_uart1_handle, (uint8_t *)&ch, 1, 10);
        }
        delay_ms(50);
    }
    if (MQTT_IsConnected())
    {
        printf("MQTT Connected, subscribing...\r\n");
        MQTT_Subscribe();
    }
    else
    {
        printf("MQTT Connection failed.\r\n");
        LED0_On(); // 常亮表示MQTT连接失败
    }

    SG90_SetAngle(0);
    led_blink_5_times();
    printf("=== System Ready ===\r\n");

    uint32_t last_heartbeat = HAL_GetTick();
    char payload_buf[256];

    while (1)
    {
        // ----- 透传：电脑 <-> ESP32 -----
        if (HAL_UART_Receive(&g_uart1_handle, &rx_char1, 1, 0) == HAL_OK)
        {
            HAL_UART_Transmit(&g_uart2_handle, &rx_char1, 1, 10);
        }
        while ((ch = uart2_getc()) != -1)
        {
            MQTT_ProcessURC((uint8_t)ch);
            HAL_UART_Transmit(&g_uart1_handle, (uint8_t *)&ch, 1, 10);
        }

        // ----- 处理MQTT下发指令 -----
        if (MQTT_HasNewCommand(payload_buf, sizeof(payload_buf)))
        {
            printf("MQTT CMD: %s\r\n", payload_buf);
            uint16_t angle = 0, duration = 0;
            if (parse_control_json(payload_buf, &angle, &duration))
            {
                if (g_state == STATE_IDLE)
                {
                    g_target_angle = (angle > 0 && angle <= 180) ? angle : 90;
                    g_hold_duration = (duration > 0) ? duration : 2000;
                    g_state = STATE_ROTATING;
                    g_current_angle = 0;
                    SG90_SetAngle(0);
                    g_last_step = HAL_GetTick();
                    g_angle_accum = 0.0f;
                    printf("Start rotation to %d deg, hold %d ms\r\n", g_target_angle, g_hold_duration);
                }
            }
        }

        // ----- 舵机状态机 -----
        uint16_t raw_adc = ADC1_GetValue();
        adc_samples[adc_sample_idx] = raw_adc;
        adc_sample_idx = (adc_sample_idx + 1) % ADC_FILTER_SAMPLES;
        if (adc_sample_count < ADC_FILTER_SAMPLES)
        {
            adc_sample_count++;
        }
        g_adc_value = adc_get_filtered();
        switch (g_state)
        {
        case STATE_ROTATING:
            if (HAL_GetTick() - g_last_step >= 20)
            {
                g_last_step = HAL_GetTick();
                g_angle_accum += ROTATE_SPEED * 0.02f;
                uint8_t step = (uint8_t)g_angle_accum;
                if (step > 0)
                {
                    g_angle_accum -= step;
                    g_current_angle += step;
                    if (g_current_angle > g_target_angle)
                        g_current_angle = g_target_angle;
                    SG90_SetAngle(g_current_angle);
                    printf("Angle: %d, ADC: %d\r\n", g_current_angle, g_adc_value);
                }
                // 检测压力阈值（>15）
                if (g_adc_value > PRESSURE_THRESHOLD)
                {
                    printf("Pressure detected at %d deg!\r\n", g_current_angle);
                    g_state = STATE_HOLDING;
                    g_hold_start = HAL_GetTick();
                    break;
                }
                // 到达目标角度且ADC一直小于等于15
                if (g_current_angle >= g_target_angle)
                {
                    printf("Target reached without pressure.\r\n");
                    report_status(100);
                    SG90_SetAngle(0);
                    g_state = STATE_RETURNING;
                }
            }
            break;

        case STATE_HOLDING:
            if (HAL_GetTick() - g_hold_start >= g_hold_duration)
            {
                printf("Hold finished, returning.\r\n");
                report_status(0);
                SG90_SetAngle(0);
                g_state = STATE_RETURNING;
            }
            break;

        case STATE_RETURNING:
            delay_ms(500);
            g_state = STATE_IDLE;
            break;

        default:
            break;
        }

        // 心跳（每30秒）
        if (HAL_GetTick() - last_heartbeat >= 30000)
        {
            last_heartbeat = HAL_GetTick();
            MQTT_Publish(g_device_config.topic, "{\"type\":\"heartbeat\"}");
        }

        // 按键触发本地测试（短按）
        if (KEY_Scan())
        {
            if (g_state == STATE_IDLE)
            {
                g_target_angle = 90;
                g_hold_duration = 2000;
                g_state = STATE_ROTATING;
                g_current_angle = 0;
                SG90_SetAngle(90);
                g_last_step = HAL_GetTick();
                g_angle_accum = 0.0f;
                printf("Local KEY0 triggered.\r\n");
            }
        }

        delay_ms(10);
    }
}
#endif
