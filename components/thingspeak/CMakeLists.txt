idf_component_register(SRCS "thingspeak.c"
                    INCLUDE_DIRS "include"
                    REQUIRES         app_config
        							sntp_util
        							esp_http_client
                    )
                    

