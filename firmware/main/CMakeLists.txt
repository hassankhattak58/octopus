idf_component_register(SRCS "app_main.c"
    REQUIRES config hardware transport_usb transport_ble
    PRIV_REQUIRES nvs_flash freertos log esp_system esp_driver_uart)
