// buttons.c – implementacja obsługi klawiatury drabinkowej na ADC (esp_adc/adc_oneshot.h)

#include "buttons.h"

#include "esp_log.h"
#include "esp_err.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_timer.h"

static const char *TAG = "BUTTONS";

// -----------------------------------------------------------------------------
// Konfiguracja sprzętu – GPIO25 = ADC2_CHANNEL_8
// W nowym sterowniku używamy: unit = ADC_UNIT_2, channel = ADC_CHANNEL_8
// -----------------------------------------------------------------------------
#define BUTTONS_ADC_UNIT     ADC_UNIT_1
#define BUTTONS_ADC_CHANNEL  ADC_CHANNEL_5   // fizycznie to samo co "ADC2_CHANNEL_8" w legacy

// -----------------------------------------------------------------------------
// Zakresy próbek z Twoich pomiarów (NIE ZMIENIAMY WARTOŚCI)
// -----------------------------------------------------------------------------
#define SELECT_MIN  3000
#define SELECT_MAX  3150

#define RIGHT_MIN   1950
#define RIGHT_MAX   2100

#define UP_MIN      300
#define UP_MAX      450

#define DOWN_MIN    1075
#define DOWN_MAX    1125

#define LEFT_MIN       0
#define LEFT_MAX      30

static bool s_inited = false;
static adc_oneshot_unit_handle_t s_adc_handle = NULL;

// -----------------------------------------------------------------------------
// API
// -----------------------------------------------------------------------------

esp_err_t buttons_init(void)
{
    if (s_inited) {
        return ESP_OK;
    }

    esp_err_t err;

    // Inicjalizacja jednostki ADC (oneshot)
    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = BUTTONS_ADC_UNIT,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    err = adc_oneshot_new_unit(&unit_cfg, &s_adc_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "adc_oneshot_new_unit failed: %s", esp_err_to_name(err));
        return err;
    }

    // Konfiguracja kanału (12 bit, tłumienie ~0–3.3 V)
    adc_oneshot_chan_cfg_t chan_cfg = {
        .bitwidth = ADC_BITWIDTH_DEFAULT, // 12 bit na ESP32
        .atten    = ADC_ATTEN_DB_12,      // zakres ok. 0–3.3 V
    };
    err = adc_oneshot_config_channel(s_adc_handle, BUTTONS_ADC_CHANNEL, &chan_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "adc_oneshot_config_channel failed: %s", esp_err_to_name(err));
        return err;
    }

    s_inited = true;
    ESP_LOGI(TAG, "buttons_init: ADC oneshot (unit=%d, channel=%d) configured",
             BUTTONS_ADC_UNIT, BUTTONS_ADC_CHANNEL);
    return ESP_OK;
}

button_t buttons_read(void)
{
    // Stan „podtrzymania” wyniku
    static button_t last_latched = BTN_NONE;
    static int64_t  latched_until_us = 0;

    if (!s_inited || s_adc_handle == NULL) {
        return BTN_NONE;
    }

    int raw = 0;
    esp_err_t err = adc_oneshot_read(s_adc_handle, BUTTONS_ADC_CHANNEL, &raw);
    if (err != ESP_OK) {
        // błąd odczytu → traktujemy jako brak przycisku (nie resetujemy latcha)
        int64_t now_err = esp_timer_get_time();
        if (last_latched != BTN_NONE && now_err <= latched_until_us) {
            return last_latched;
        }
        return BTN_NONE;
    }

    // Najpierw dekodujemy fizycznie wciśnięty przycisk
    button_t phys = BTN_NONE;
    if (raw >= LEFT_MIN   && raw <= LEFT_MAX)   phys = BTN_LEFT;
    else if (raw >= UP_MIN     && raw <= UP_MAX)     phys = BTN_UP;
    else if (raw >= DOWN_MIN   && raw <= DOWN_MAX)   phys = BTN_DOWN;
    else if (raw >= RIGHT_MIN  && raw <= RIGHT_MAX)  phys = BTN_RIGHT;
    else if (raw >= SELECT_MIN && raw <= SELECT_MAX) phys = BTN_SELECT;

    int64_t now = esp_timer_get_time();

    // Jeśli cokolwiek wciśnięte – ustaw latch na 1 s od TERAZ
    if (phys != BTN_NONE) {
        last_latched     = phys;
        latched_until_us = now + 1500000LL;   // 1 s w mikrosekundach
    }

    // Jeśli latch jest aktywny i nie wygasł → zwracamy podtrzymany przycisk
    if (last_latched != BTN_NONE && now <= latched_until_us) {
        return last_latched;
    }

    // Latch wygasł → czyścimy i zwracamy brak przycisku
    last_latched = BTN_NONE;
    return BTN_NONE;
}


const char *buttons_name(button_t b)
{
    switch (b) {
        case BTN_LEFT:   return "LEFT";
        case BTN_UP:     return "UP";
        case BTN_DOWN:   return "DOWN";
        case BTN_RIGHT:  return "RIGHT";
        case BTN_SELECT: return "SELECT";
        default:         return "NONE";
    }
}


adc_oneshot_unit_handle_t buttons_get_adc_handle(void)
{
    return s_adc_handle;
}


