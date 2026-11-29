/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OCTOPUS_CONFIG_SCHEMA_VERSION 1
#define OCTOPUS_CONFIG_MAX_JSON 1536

typedef struct {
    char device_name[33];
    char log_level[8];
    char default_mode[8];
    char keyboard_layout[8];
    uint16_t typing_interval_ms;
    uint16_t demonstration_delay_ms;
    uint16_t button_debounce_ms;
    bool led_enabled;
    uint8_t led_brightness;
    char usb_product_name[33];
    char ble_device_name[21];
    bool wifi_enabled;
    bool hid_enabled;
    bool auto_backup;
} octopus_config_t;

void octopus_config_defaults(octopus_config_t *config);
bool octopus_config_init(void);
void octopus_config_get(octopus_config_t *out);
bool octopus_config_validate_json(const char *json, size_t length,
                                  octopus_config_t *out, char *error, size_t error_size);
bool octopus_config_update_json(const char *json, size_t length, char *error, size_t error_size);
bool octopus_config_restore_defaults(char *error, size_t error_size);
bool octopus_config_export_json(char *out, size_t size);
