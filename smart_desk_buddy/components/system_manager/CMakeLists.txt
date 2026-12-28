idf_component_register(
    SRCS "system_manager.cpp"
    INCLUDE_DIRS "include"
    REQUIRES freertos nvs_flash esp_system diagnostics
)