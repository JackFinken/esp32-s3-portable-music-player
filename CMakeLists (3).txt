idf_component_register(
    SRCS
        "untitled1.c"
        "flac_bridge.cpp"
    INCLUDE_DIRS "."
    REQUIRES
        esp_lcd
        esp_driver_spi
        esp_driver_gpio
        esp_driver_i2s
        esp_driver_i2c
        esp_driver_usb_serial_jtag
        esp_timer
        fatfs
        sdmmc
        esp_driver_sdmmc
        micro-flac
)
