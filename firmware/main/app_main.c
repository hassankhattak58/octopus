/* SPDX-License-Identifier: MIT */
#include "ble_hid.h"
#include "button_controller.h"
#include "octopus_config.h"
#include "usb_hid.h"
#include "esp_log.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include <stdio.h>
#include <string.h>

/* Local COM/UART administration. No remote control listener is installed. */
static void config_console_task(void *unused)
{
    (void)unused;
    char line[OCTOPUS_CONFIG_MAX_JSON + 16];
    char response[OCTOPUS_CONFIG_MAX_JSON + 1];
    char error[96];
    esp_err_t rc = uart_driver_install(UART_NUM_0, 2048, 0, 0, NULL, 0);
    if (rc != ESP_OK && rc != ESP_ERR_INVALID_STATE) {
        ESP_LOGE("OCTOPUS_CFG", "UART0 RX unavailable: %s", esp_err_to_name(rc));
        vTaskDelete(NULL);
        return;
    }
    size_t length = 0;
    bool overflow = false;
    while (true) {
        uint8_t ch;
        if (uart_read_bytes(UART_NUM_0, &ch, 1, pdMS_TO_TICKS(100)) != 1) continue;
        if (ch != '\n') {
            if (ch == '\r') continue;
            if (length + 1 < sizeof(line) && !overflow) line[length++] = (char)ch;
            else overflow = true;
            continue;
        }
        if (overflow) {
            puts("OCTOPUS_CFG ERR input line too long");
            length = 0;
            overflow = false;
            continue;
        }
        line[length] = 0;
        if (!strcmp(line, "CFG GET")) {
            if (octopus_config_export_json(response, sizeof(response)))
                printf("OCTOPUS_CFG DATA %s\n", response);
            else puts("OCTOPUS_CFG ERR export failed");
        } else if (!strcmp(line, "CFG INFO")) {
            printf("OCTOPUS_CFG INFO target=esp32s3 schema=%d idf=%s mode=local-uart\n",
                   OCTOPUS_CONFIG_SCHEMA_VERSION, esp_get_idf_version());
        } else if (!strcmp(line, "CFG DEFAULTS")) {
            if (octopus_config_restore_defaults(error, sizeof(error))) puts("OCTOPUS_CFG OK defaults restored");
            else printf("OCTOPUS_CFG ERR %s\n", error);
        } else if (length > 8 && !strncmp(line, "CFG SET ", 8)) {
            if (octopus_config_update_json(line + 8, length - 8, error, sizeof(error)))
                puts("OCTOPUS_CFG OK settings saved");
            else printf("OCTOPUS_CFG ERR %s\n", error);
        } else {
            puts("OCTOPUS_CFG ERR unknown command");
        }
        fflush(stdout);
        length = 0;
    }
}

void app_main(void)
{
    esp_err_t rc = nvs_flash_init();
    if (rc == ESP_ERR_NVS_NO_FREE_PAGES || rc == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGE("OCTOPUS", "NVS requires recovery; configuration was not erased automatically");
        return;
    }
    ESP_ERROR_CHECK(rc);
    if (!octopus_config_init())
        ESP_LOGW("OCTOPUS", "Stored configuration unavailable; defaults active");
    if (xTaskCreate(config_console_task, "config_console", 8192, NULL, 3, NULL) != pdPASS)
        ESP_LOGE("OCTOPUS", "Configuration console unavailable");
    octopus_usb_hid_init();
    octopus_button_controller_init();
    octopus_ble_hid_init();
}
