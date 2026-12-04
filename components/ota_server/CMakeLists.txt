idf_component_register(SRCS "ota_server.c"
                       INCLUDE_DIRS "include"
                       REQUIRES audio_health app_update dsp_processor wifi_interface lightsnapcast)
