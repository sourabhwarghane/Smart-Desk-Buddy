idf_component_register(
    SRCS "main.cpp"
    INCLUDE_DIRS "."
    REQUIRES diagnostics system_manager display_manager face_animation camera_manager wifi_manager cloud_api
)