idf_component_register(SRCS "ble_hid_device.c" "esp_hid_gap.c" INCLUDE_DIRS "include"
    REQUIRES module_hid config PRIV_REQUIRES bt esp_hid esp_wifi esp_event nvs_flash log freertos)
