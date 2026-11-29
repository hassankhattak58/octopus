idf_component_register(SRCS "usb_hid.c" INCLUDE_DIRS "include" REQUIRES module_hid config PRIV_REQUIRES esp_tinyusb log)
