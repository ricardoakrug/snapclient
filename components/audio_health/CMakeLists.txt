idf_component_register(SRCS "audio_health.c" "recovery_policy.c" "audio_output.c" "control_output.c"
                       INCLUDE_DIRS "include"
                       REQUIRES lwip driver esp_timer esp_wifi esp_system esp_app_format)
