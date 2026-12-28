idf_component_register(
    SRCS "display_manager.cpp"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_spi esp_driver_gpio esp_lcd
)