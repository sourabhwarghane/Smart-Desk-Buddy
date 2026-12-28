idf_component_register(
    SRCS "diagnostics.cpp"
    INCLUDE_DIRS "include"
    REQUIRES esp_hw_support spi_flash esp_system
)