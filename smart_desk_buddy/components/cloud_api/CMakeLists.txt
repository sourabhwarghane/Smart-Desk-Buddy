idf_component_register(
    SRCS "cloud_api.cpp"
    INCLUDE_DIRS "include"
    REQUIRES esp_http_client mbedtls esp_psram
)