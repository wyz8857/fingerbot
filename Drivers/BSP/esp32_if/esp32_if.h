#ifndef __ESP32_IF_H
#define __ESP32_IF_H

#include "stdint.h"

void esp32_init_blufi(void);
uint8_t esp32_send_cmd_wait_response(const uint8_t *cmd_data, uint16_t cmd_len, const char *expected_response, uint32_t timeout_ms);

#endif