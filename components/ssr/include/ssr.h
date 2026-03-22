// ssr.h
#pragma once

#include "driver/gpio.h"
#include "esp_err.h"

// Mapowanie przekaźników SSR -> GPIO
#define SSR1_GPIO   GPIO_NUM_16
#define SSR2_GPIO   GPIO_NUM_17
#define SSR3_GPIO   GPIO_NUM_5

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Inicjalizacja GPIO dla trzech przekaźników.
 * Ustawia wszystkie jako wyłączone (0).
 */
esp_err_t ssr_init(void);

/**
 * Sterowanie poszczególnymi przekaźnikami.
 * SSRx(0) – wyłączony, SSRx(1) – włączony.
 */
void SSR1(uint8_t state);
void SSR2(uint8_t state);
void SSR3(uint8_t state);

#ifdef __cplusplus
}
#endif
