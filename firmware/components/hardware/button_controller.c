/* SPDX-License-Identifier: MIT */
#include "button_controller.h"
#include "ble_hid.h"
#include "device_status.h"
#include "script_engine.h"
#include "script_storage.h"
#include "usb_hid.h"
#include "octopus_config.h"
#include <string.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "OCTOPUS_BUTTON";
static octopus_script_catalog_t s_catalog;
static octopus_script_t s_script;
static TaskHandle_t s_execution_task;

static const octopus_keyboard_transport_t *active_transport(void)
{
    octopus_config_t settings;
    octopus_config_get(&settings);
    if (!settings.hid_enabled) return NULL;
    if (!strcmp(settings.default_mode, "USB"))
        return octopus_usb_transport()->ready() ? octopus_usb_transport() : NULL;
    if (!strcmp(settings.default_mode, "BLE"))
        return octopus_ble_transport()->ready() ? octopus_ble_transport() : NULL;
    if (octopus_usb_transport()->ready()) return octopus_usb_transport();
    if (octopus_ble_transport()->ready()) return octopus_ble_transport();
    return NULL;
}

static void execute_task(void *argument)
{
    const octopus_keyboard_transport_t *transport = argument;
    const char *name = transport == octopus_usb_transport() ? "notepad.txt" : "hello.txt";
    octopus_script_error_t error = {0};
    octopus_status_set(OCTOPUS_VALIDATING, name);
    bool valid = octopus_storage_load(name, &s_script, &error);
    if (octopus_engine_cancel_requested()) {
        octopus_status_set(OCTOPUS_IDLE, "Cancelled");
    } else if (!valid) {
        ESP_LOGE(TAG, "%s line %u: %s", name, error.line, error.message);
        octopus_status_set(OCTOPUS_ERROR, error.message);
    } else if (!transport->ready()) {
        octopus_status_set(OCTOPUS_ERROR, "Transport disconnected");
    } else {
        octopus_config_t settings;
        octopus_config_get(&settings);
        unsigned remaining = settings.demonstration_delay_ms;
        while (remaining && !octopus_engine_cancel_requested()) {
            unsigned step = remaining > 10 ? 10 : remaining;
            vTaskDelay(pdMS_TO_TICKS(step) ? pdMS_TO_TICKS(step) : 1);
            remaining -= step;
        }
        ESP_LOGI(TAG, "Running %s over %s (%u actions)", name, transport->name, (unsigned)s_script.action_count);
        octopus_status_set(OCTOPUS_RUNNING, name);
        bool completed = !octopus_engine_cancel_requested() && octopus_engine_execute(&s_script, transport);
        bool cancelled = octopus_engine_cancel_requested();
        octopus_status_set(completed || cancelled ? OCTOPUS_IDLE : OCTOPUS_ERROR,
                           cancelled ? "Cancelled" : completed ? "Completed" : "Transport/report failed");
    }
    transport->release_all();
    s_execution_task = NULL;
    vTaskDelete(NULL);
}

static void start_execution(void)
{
    if (s_execution_task) {
        if (octopus_status_get() == OCTOPUS_VALIDATING || octopus_status_get() == OCTOPUS_RUNNING) {
            octopus_engine_request_cancel();
            ESP_LOGI(TAG, "Cancellation requested by button");
        }
        return;
    }
    if (!s_catalog.count) return;
    const octopus_keyboard_transport_t *transport = active_transport();
    if (!transport) { ESP_LOGW(TAG, "No USB or BLE keyboard host connected"); return; }
    octopus_engine_reset_cancel();
    octopus_status_set(OCTOPUS_VALIDATING,
                       transport == octopus_usb_transport() ? "notepad.txt" : "hello.txt");
    if (xTaskCreate(execute_task, "script_exec", 6144, (void *)transport, 5, &s_execution_task) != pdPASS) {
        octopus_status_set(OCTOPUS_ERROR, "Cannot create execution task");
    }
}

static void button_task(void *argument)
{
    (void)argument;
    const gpio_num_t pin = (gpio_num_t)CONFIG_OCTOPUS_TRIGGER_GPIO;
    gpio_config_t config = {
        .pin_bit_mask = 1ULL << pin,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&config));
    bool was_pressed = gpio_get_level(pin) == 0;
    while (true) {
        bool pressed = gpio_get_level(pin) == 0;
        if (pressed && !was_pressed) {
            octopus_config_t settings;
            octopus_config_get(&settings);
            vTaskDelay(pdMS_TO_TICKS(settings.button_debounce_ms));
            pressed = gpio_get_level(pin) == 0;
            if (pressed) start_execution();
        }
        was_pressed = pressed;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void octopus_button_controller_init(void)
{
    octopus_status_set(OCTOPUS_IDLE, "Initializing");
    if (!octopus_storage_init(&s_catalog)) octopus_status_set(OCTOPUS_ERROR, "No scripts available");
    ESP_LOGI(TAG, "Click to execute; click again during execution to cancel");
    BaseType_t created = xTaskCreate(button_task, "button", 3072, NULL, 6, NULL);
    ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
