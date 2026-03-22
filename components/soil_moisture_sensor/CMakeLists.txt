idf_component_register(SRCS "soil_moisture_sensor.c"
                    INCLUDE_DIRS "include"
                    REQUIRES esp_timer esp_adc driver
                    )

