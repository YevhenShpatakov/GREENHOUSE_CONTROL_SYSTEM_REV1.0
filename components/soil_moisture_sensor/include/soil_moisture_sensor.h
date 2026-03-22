// soil_moisture_sensor.h
#pragma once

#include <stdint.h>
#include "esp_err.h"
#include "esp_adc/adc_oneshot.h"

#ifdef __cplusplus
extern "C" {
#endif

// Stałe „kalibracyjne” – wspólne dla wszystkich 3 czujników
#define SOIL_RAW_DRY_DEFAULT  3600   // 0% – sucha gleba / powietrze
#define SOIL_RAW_WET_DEFAULT  1300   // 100% – czujnik w wodzie

typedef enum {
    SOIL_SENSOR_1 = 0,
    SOIL_SENSOR_2 = 1,
    SOIL_SENSOR_3 = 2,
    SOIL_SENSOR_MAX
} soil_sensor_id_t;

esp_err_t soil_init_with_handle(adc_oneshot_unit_handle_t handle,
                                adc_channel_t ch1,
                                adc_channel_t ch2,
                                adc_channel_t ch3);

// Jednorazowy odczyt surowej próbki z danego czujnika (0..4095)
esp_err_t soil_read_raw(soil_sensor_id_t id, int *raw_out);

// Jednorazowy odczyt wilgotności gleby w [%] z danego czujnika
// Zwraca 0–100 [%], a <0.0f przy błędzie
float soil_val(soil_sensor_id_t id);

#ifdef __cplusplus
}
#endif
