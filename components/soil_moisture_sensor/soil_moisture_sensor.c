// soil_moisture_sensor.c

#include "soil_moisture_sensor.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "SOIL";

static adc_oneshot_unit_handle_t s_adc_handle = NULL;
static adc_channel_t             s_channels[SOIL_SENSOR_MAX];
static bool                      s_inited = false;

// stałe kalibracyjne
static const int s_raw_dry = SOIL_RAW_DRY_DEFAULT;
static const int s_raw_wet = SOIL_RAW_WET_DEFAULT;

esp_err_t soil_init_with_handle(adc_oneshot_unit_handle_t handle,
                                adc_channel_t ch1,
                                adc_channel_t ch2,
                                adc_channel_t ch3)
{
    if (s_inited) {
        return ESP_OK;
    }
    if (handle == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    s_adc_handle = handle;

    // zapamiętanie kanałów
    s_channels[SOIL_SENSOR_1] = ch1;
    s_channels[SOIL_SENSOR_2] = ch2;
    s_channels[SOIL_SENSOR_3] = ch3;

    adc_oneshot_chan_cfg_t chan_cfg = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten    = ADC_ATTEN_DB_12,
    };

    esp_err_t ret;
    ret = adc_oneshot_config_channel(s_adc_handle, s_channels[SOIL_SENSOR_1], &chan_cfg);
    if (ret != ESP_OK) return ret;

    ret = adc_oneshot_config_channel(s_adc_handle, s_channels[SOIL_SENSOR_2], &chan_cfg);
    if (ret != ESP_OK) return ret;

    ret = adc_oneshot_config_channel(s_adc_handle, s_channels[SOIL_SENSOR_3], &chan_cfg);
    if (ret != ESP_OK) return ret;

    s_inited = true;
    ESP_LOGI(TAG, "Soil sensors initialized: SOIL1=%d, SOIL2=%d, SOIL3=%d",
             s_channels[SOIL_SENSOR_1],
             s_channels[SOIL_SENSOR_2],
             s_channels[SOIL_SENSOR_3]);

    return ESP_OK;
}

// stara wersja zostaje jako wrapper – do kodów standalone:
esp_err_t soil_init(adc_unit_t unit,
                    adc_channel_t ch1,
                    adc_channel_t ch2,
                    adc_channel_t ch3)
{
    if (s_inited) {
        return ESP_OK;
    }

    adc_oneshot_unit_init_cfg_t init_cfg = {
        .unit_id  = unit,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };

    esp_err_t ret = adc_oneshot_new_unit(&init_cfg, &s_adc_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "adc_oneshot_new_unit failed: %s", esp_err_to_name(ret));
        return ret;
    }

    return soil_init_with_handle(s_adc_handle, ch1, ch2, ch3);
}

esp_err_t soil_read_raw(soil_sensor_id_t id, int *raw_out)
{
    if (!s_inited || !s_adc_handle) {
        return ESP_ERR_INVALID_STATE;
    }
    if (id < 0 || id >= SOIL_SENSOR_MAX) {
        return ESP_ERR_INVALID_ARG;
    }

    int raw = 0;
    esp_err_t ret = adc_oneshot_read(s_adc_handle, s_channels[id], &raw);
    if (ret != ESP_OK) {
        return ret;
    }

    *raw_out = raw;
    return ESP_OK;
}

float soil_val(soil_sensor_id_t id)
{
    if (!s_inited || !s_adc_handle) {
        return -1.0f;
    }

    int raw = 0;
    if (soil_read_raw(id, &raw) != ESP_OK) {
        return -1.0f;
    }

    if (s_raw_dry == s_raw_wet) {
        return -1.0f;
    }

    float percent = 0.0f;

    // Obsługa obu kierunków charakterystyki (suchy > mokry lub odwrotnie)
    if (s_raw_dry < s_raw_wet) {
        percent = ((float)raw - (float)s_raw_dry) * 100.0f /
                  ((float)s_raw_wet - (float)s_raw_dry);
    } else {
        percent = ((float)s_raw_dry - (float)raw) * 100.0f /
                  ((float)s_raw_dry - (float)s_raw_wet);
    }

    if (percent < 0.0f)   percent = 0.0f;
    if (percent > 100.0f) percent = 100.0f;

    return percent;
}
