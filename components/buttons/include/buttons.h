// buttons.h – prosta obsługa klawiatury drabinkowej na ADC
#pragma once

#include "esp_adc/adc_oneshot.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BTN_NONE   = 0,
    BTN_LEFT   = 1,
    BTN_UP     = 2,
    BTN_DOWN   = 3,
    BTN_RIGHT  = 4,
    BTN_SELECT = 5
} button_t;

esp_err_t  buttons_init(void);
button_t   buttons_read(void);
const char *buttons_name(button_t b);

// NOWE:
adc_oneshot_unit_handle_t buttons_get_adc_handle(void);

#ifdef __cplusplus
}
#endif
