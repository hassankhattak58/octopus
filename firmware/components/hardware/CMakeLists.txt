idf_component_register(SRCS "button_controller.c" INCLUDE_DIRS "include"
    REQUIRES core config module_hid storage transport_usb transport_ble
    PRIV_REQUIRES esp_driver_gpio log freertos)
