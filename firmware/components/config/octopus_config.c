/* SPDX-License-Identifier: MIT */
#include "octopus_config.h"
#include <stdio.h>
#include <string.h>
#include "cJSON.h"
#include "esp_log.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"

static const char *TAG = "OCTOPUS_CONFIG";
static octopus_config_t s_config;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;

void octopus_config_defaults(octopus_config_t *c)
{
    memset(c, 0, sizeof(*c));
    strcpy(c->device_name, "Octopus");
    strcpy(c->log_level, "INFO");
    strcpy(c->default_mode, "AUTO");
    strcpy(c->keyboard_layout, "US");
    c->typing_interval_ms = 35;
    c->button_debounce_ms = 25;
    c->led_enabled = true;
    c->led_brightness = 50;
    strcpy(c->usb_product_name, "Octopus USB Keyboard");
    strcpy(c->ble_device_name, "Octopus Kbd");
    c->hid_enabled = true;
}

void octopus_config_get(octopus_config_t *out)
{
    if (!out) return;
    taskENTER_CRITICAL(&s_lock);
    *out = s_config;
    taskEXIT_CRITICAL(&s_lock);
}

static void set_active(const octopus_config_t *config)
{
    taskENTER_CRITICAL(&s_lock);
    s_config = *config;
    taskEXIT_CRITICAL(&s_lock);
    esp_log_level_t level = ESP_LOG_INFO;
    if (!strcmp(config->log_level, "ERROR")) level = ESP_LOG_ERROR;
    else if (!strcmp(config->log_level, "WARN")) level = ESP_LOG_WARN;
    else if (!strcmp(config->log_level, "DEBUG")) level = ESP_LOG_DEBUG;
    esp_log_level_set("*", level);
}

static bool fail(char *error, size_t size, const char *message)
{
    if (error && size) snprintf(error, size, "%s", message);
    return false;
}

static bool unique_fields(const cJSON *object, char *error, size_t size)
{
    if (!object) return true;
    for (const cJSON *field = object->child; field; field = field->next) {
        for (const cJSON *other = field->next; other; other = other->next) {
            if (field->string && other->string && !strcmp(field->string, other->string))
                return fail(error, size, "Duplicate JSON field");
        }
    }
    return true;
}

static bool known_fields(const cJSON *object, const char *allowed,
                         char *error, size_t size)
{
    if (!object) return true;
    for (const cJSON *field = object->child; field; field = field->next) {
        if (!field->string || strlen(field->string) > 40)
            return fail(error, size, "Unknown JSON field");
        char token[44];
        snprintf(token, sizeof(token), "|%s|", field->string);
        if (!strstr(allowed, token)) return fail(error, size, "Unknown JSON field");
    }
    return true;
}

static bool object_or_missing(const cJSON *root, const char *name, const cJSON **out,
                              char *error, size_t size)
{
    *out = cJSON_GetObjectItemCaseSensitive(root, name);
    if (*out && !cJSON_IsObject(*out)) return fail(error, size, "Expected JSON object");
    return true;
}

static bool string_field(const cJSON *root, const char *key, char *out, size_t capacity,
                         const char *choices, char *error, size_t size)
{
    if (!root) return true;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!v) return true;
    if (!cJSON_IsString(v) || !v->valuestring) return fail(error, size, "Expected string");
    size_t length = strlen(v->valuestring);
    if (!length || length >= capacity) return fail(error, size, "String length out of range");
    for (size_t i = 0; i < length; ++i) {
        unsigned char ch = (unsigned char)v->valuestring[i];
        if (ch < 32 || ch > 126 || ch == '"' || ch == '\\')
            return fail(error, size, "Unsupported string character");
    }
    if (choices) {
        char token[40];
        if (length + 2 > sizeof(token)) return fail(error, size, "Invalid enum value");
        snprintf(token, sizeof(token), "|%s|", v->valuestring);
        if (!strstr(choices, token)) return fail(error, size, "Invalid enum value");
    }
    memcpy(out, v->valuestring, length + 1);
    return true;
}

static bool int_field(const cJSON *root, const char *key, unsigned min, unsigned max,
                      unsigned *out, char *error, size_t size)
{
    if (!root) return true;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!v) return true;
    if (!cJSON_IsNumber(v) || v->valuedouble < min || v->valuedouble > max ||
        v->valuedouble != (double)v->valueint) return fail(error, size, "Integer out of range");
    *out = (unsigned)v->valueint;
    return true;
}

static bool bool_field(const cJSON *root, const char *key, bool *out, char *error, size_t size)
{
    if (!root) return true;
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(root, key);
    if (!v) return true;
    if (!cJSON_IsBool(v)) return fail(error, size, "Expected boolean");
    *out = cJSON_IsTrue(v);
    return true;
}

bool octopus_config_validate_json(const char *json, size_t length,
                                  octopus_config_t *out, char *error, size_t size)
{
    if (!json || !out || !length || length > OCTOPUS_CONFIG_MAX_JSON || memchr(json, 0, length))
        return fail(error, size, "Invalid configuration size or NUL byte");
    for (size_t i = 0; i + 5 < length; ++i) {
        if (json[i] == '\\' && (json[i + 1] == 'u' || json[i + 1] == 'U') &&
            json[i + 2] == '0' && json[i + 3] == '0' &&
            json[i + 4] == '0' && json[i + 5] == '0')
            return fail(error, size, "Escaped NUL is not allowed");
    }
    const char *end = NULL;
    cJSON *root = cJSON_ParseWithLengthOpts(json, length, &end, false);
    if (!root || !cJSON_IsObject(root) || end != json + length) {
        cJSON_Delete(root);
        return fail(error, size, "Invalid JSON or trailing data");
    }
    const cJSON *version = cJSON_GetObjectItemCaseSensitive(root, "schema_version");
    if (!cJSON_IsNumber(version) || version->valuedouble != OCTOPUS_CONFIG_SCHEMA_VERSION) {
        cJSON_Delete(root);
        return fail(error, size, "Unsupported schema_version");
    }
    octopus_config_t c;
    octopus_config_defaults(&c);
    const cJSON *device, *keyboard, *button, *led, *usb, *bluetooth, *wifi, *modules, *storage;
    bool ok = unique_fields(root, error, size) &&
        object_or_missing(root, "device", &device, error, size) &&
        object_or_missing(root, "keyboard", &keyboard, error, size) &&
        object_or_missing(root, "button", &button, error, size) &&
        object_or_missing(root, "led", &led, error, size) &&
        object_or_missing(root, "usb", &usb, error, size) &&
        object_or_missing(root, "bluetooth", &bluetooth, error, size) &&
        object_or_missing(root, "wifi", &wifi, error, size) &&
        object_or_missing(root, "modules", &modules, error, size) &&
        object_or_missing(root, "storage", &storage, error, size);
    if (ok) ok = unique_fields(device, error, size) && unique_fields(keyboard, error, size) &&
        unique_fields(button, error, size) && unique_fields(led, error, size) &&
        unique_fields(usb, error, size) && unique_fields(bluetooth, error, size) &&
        unique_fields(wifi, error, size) && unique_fields(modules, error, size) &&
        unique_fields(storage, error, size);
    if (ok) ok = known_fields(root, "|schema_version|device|keyboard|button|led|usb|bluetooth|wifi|modules|storage|", error, size) &&
        known_fields(device, "|name|log_level|default_mode|", error, size) &&
        known_fields(keyboard, "|layout|typing_interval_ms|demonstration_delay_ms|", error, size) &&
        known_fields(button, "|debounce_ms|", error, size) &&
        known_fields(led, "|enabled|brightness|", error, size) &&
        known_fields(usb, "|product_name|", error, size) &&
        known_fields(bluetooth, "|device_name|", error, size) &&
        known_fields(wifi, "|enabled|", error, size) &&
        known_fields(modules, "|hid_enabled|", error, size) &&
        known_fields(storage, "|auto_backup|", error, size);
    unsigned interval = c.typing_interval_ms, delay = c.demonstration_delay_ms;
    unsigned debounce = c.button_debounce_ms, brightness = c.led_brightness;
    if (ok) ok = string_field(device, "name", c.device_name, sizeof(c.device_name), NULL, error, size) &&
        string_field(device, "log_level", c.log_level, sizeof(c.log_level), "|ERROR|WARN|INFO|DEBUG|", error, size) &&
        string_field(device, "default_mode", c.default_mode, sizeof(c.default_mode), "|AUTO|USB|BLE|", error, size) &&
        string_field(keyboard, "layout", c.keyboard_layout, sizeof(c.keyboard_layout), "|US|", error, size) &&
        int_field(keyboard, "typing_interval_ms", 10, 1000, &interval, error, size) &&
        int_field(keyboard, "demonstration_delay_ms", 0, 5000, &delay, error, size) &&
        int_field(button, "debounce_ms", 10, 250, &debounce, error, size) &&
        bool_field(led, "enabled", &c.led_enabled, error, size) &&
        int_field(led, "brightness", 0, 100, &brightness, error, size) &&
        string_field(usb, "product_name", c.usb_product_name, sizeof(c.usb_product_name), NULL, error, size) &&
        string_field(bluetooth, "device_name", c.ble_device_name, sizeof(c.ble_device_name), NULL, error, size) &&
        bool_field(wifi, "enabled", &c.wifi_enabled, error, size) &&
        bool_field(modules, "hid_enabled", &c.hid_enabled, error, size) &&
        bool_field(storage, "auto_backup", &c.auto_backup, error, size);
    if (ok) {
        c.typing_interval_ms = interval;
        c.demonstration_delay_ms = delay;
        c.button_debounce_ms = debounce;
        c.led_brightness = brightness;
        *out = c;
    }
    cJSON_Delete(root);
    return ok;
}

bool octopus_config_init(void)
{
    octopus_config_t defaults;
    octopus_config_defaults(&defaults);
    set_active(&defaults);
    nvs_handle_t handle;
    esp_err_t rc = nvs_open("octopus_cfg", NVS_READONLY, &handle);
    if (rc == ESP_ERR_NVS_NOT_FOUND) return true;
    if (rc != ESP_OK) return false;
    char json[OCTOPUS_CONFIG_MAX_JSON + 1];
    size_t size = sizeof(json);
    rc = nvs_get_str(handle, "settings", json, &size);
    nvs_close(handle);
    if (rc == ESP_ERR_NVS_NOT_FOUND) return true;
    if (rc != ESP_OK || size < 2 || size > sizeof(json)) return false;
    char error[96];
    octopus_config_t loaded;
    if (!octopus_config_validate_json(json, size - 1, &loaded, error, sizeof(error))) {
        ESP_LOGW(TAG, "Stored settings rejected; factory defaults active: %s", error);
        return false;
    }
    set_active(&loaded);
    return true;
}

bool octopus_config_update_json(const char *json, size_t length, char *error, size_t size)
{
    octopus_config_t candidate;
    if (!octopus_config_validate_json(json, length, &candidate, error, size)) return false;
    nvs_handle_t handle;
    esp_err_t rc = nvs_open("octopus_cfg", NVS_READWRITE, &handle);
    if (rc == ESP_OK) {
        char copy[OCTOPUS_CONFIG_MAX_JSON + 1];
        memcpy(copy, json, length);
        copy[length] = 0;
        rc = nvs_set_str(handle, "settings", copy);
        if (rc == ESP_OK) rc = nvs_commit(handle);
        nvs_close(handle);
    }
    if (rc != ESP_OK) return fail(error, size, "NVS write failed");
    set_active(&candidate);
    return true;
}

bool octopus_config_restore_defaults(char *error, size_t size)
{
    nvs_handle_t handle;
    esp_err_t rc = nvs_open("octopus_cfg", NVS_READWRITE, &handle);
    if (rc == ESP_OK) {
        rc = nvs_erase_key(handle, "settings");
        if (rc == ESP_ERR_NVS_NOT_FOUND) rc = ESP_OK;
        if (rc == ESP_OK) rc = nvs_commit(handle);
        nvs_close(handle);
    }
    if (rc != ESP_OK) return fail(error, size, "NVS reset failed");
    octopus_config_t defaults;
    octopus_config_defaults(&defaults);
    set_active(&defaults);
    return true;
}

bool octopus_config_export_json(char *out, size_t size)
{
    octopus_config_t c;
    octopus_config_get(&c);
    int n = snprintf(out, size,
        "{\"schema_version\":1,\"device\":{\"name\":\"%s\",\"log_level\":\"%s\",\"default_mode\":\"%s\"},"
        "\"keyboard\":{\"layout\":\"%s\",\"typing_interval_ms\":%u,\"demonstration_delay_ms\":%u},"
        "\"button\":{\"debounce_ms\":%u},\"led\":{\"enabled\":%s,\"brightness\":%u},"
        "\"usb\":{\"product_name\":\"%s\"},\"bluetooth\":{\"device_name\":\"%s\"},"
        "\"wifi\":{\"enabled\":%s},\"modules\":{\"hid_enabled\":%s},"
        "\"storage\":{\"auto_backup\":%s}}",
        c.device_name, c.log_level, c.default_mode, c.keyboard_layout,
        c.typing_interval_ms, c.demonstration_delay_ms, c.button_debounce_ms,
        c.led_enabled ? "true" : "false", c.led_brightness, c.usb_product_name,
        c.ble_device_name, c.wifi_enabled ? "true" : "false", c.hid_enabled ? "true" : "false",
        c.auto_backup ? "true" : "false");
    return n >= 0 && (size_t)n < size;
}
