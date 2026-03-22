// encoder.c

#include "encoder.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define PIN_S1   GPIO_NUM_15
#define PIN_S2   GPIO_NUM_2
#define PIN_KEY  GPIO_NUM_4

static const char *TAG = "encoder";

volatile int s_val         = 0;  // wartość enkodera (inkrementowana w ISR)
volatile int s_key_pressed = 0;  // flaga nowego wciśnięcia (ustawiana w ISR)

static volatile uint8_t s_prevS1      = 1;
static volatile bool    s_flag        = false;
static volatile int64_t s_last_key_us = 0;  // dla debouncera przycisku

// ───────────────────────── ISR dla enkodera ─────────────────────────

static void IRAM_ATTR isr_s1(void *arg)
{
    uint8_t curS1 = gpio_get_level(PIN_S1);
    if (curS1 != s_prevS1) {
        uint8_t curS2 = gpio_get_level(PIN_S2);

        if (s_flag) {
            if (curS2 == curS1) {
                s_val++;
            } else {
                s_val--;
            }
            s_flag = false;
        } else {
            s_flag = true;
        }

        s_prevS1 = curS1;
    }
}

// ──────────────────────── ISR dla przycisku ─────────────────────────

#define KEY_DEBOUNCE_MS 50

static void IRAM_ATTR isr_key(void *arg)
{
    int64_t now = esp_timer_get_time();
    if (now - s_last_key_us >= (int64_t)KEY_DEBOUNCE_MS * 1000) {
        s_last_key_us = now;
        s_key_pressed = 1;  // sygnał „pojawilo się nowe wciśnięcie”
    }
}

// ───────────────────────── Inicjalizacja ────────────────────────────

void encoder_init(void)
{
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << PIN_S1) | (1ULL << PIN_S2) | (1ULL << PIN_KEY),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&io));

    // typy przerwań
    ESP_ERROR_CHECK(gpio_set_intr_type(PIN_S1,  GPIO_INTR_ANYEDGE));
    ESP_ERROR_CHECK(gpio_set_intr_type(PIN_KEY, GPIO_INTR_NEGEDGE));

    static bool isr_installed = false;
    if (!isr_installed) {
        ESP_ERROR_CHECK(gpio_install_isr_service(0));
        isr_installed = true;
    }

    ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_S1,  isr_s1,  NULL));
    ESP_ERROR_CHECK(gpio_isr_handler_add(PIN_KEY, isr_key, NULL));

    s_prevS1 = gpio_get_level(PIN_S1);
}

// ───────────────────────── Task diagnostyczny ───────────────────────

void encoder_task(void)
{
    int last_val = s_val;

    while (1) {
        // przycisk
        if (s_key_pressed) {
            ESP_LOGI(TAG, "Key pressed (flag = 1)");
            s_key_pressed = 0;
        }

        // enkoder – log tylko przy zmianie
        if (s_val != last_val) {
            ESP_LOGI(TAG, "Encoder value = %d", s_val);
            last_val = s_val;
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// ────────────────────────── Funkcja enc_val() ───────────────────────

// Zwraca ostatnią znaną pozycję enkodera (stabilna wartość do wyświetlania)
int enc_val(void)
{
    static int last_val_enc = 0;

    if (s_val != last_val_enc) {
        last_val_enc = s_val;   // aktualizacja tylko przy zmianie
    }

    return last_val_enc;        // zawsze zwraca ostatnią wartość
}

// ────────────────────────── Funkcja sw_val() ────────────────────────
//
// 0 – jeszcze nic nie kliknięto / brak nowego kliknięcia
// 1 – ostatni rozpoznany klik był krótki (< 2000 ms)
// 2 – ostatni rozpoznany klik był długi (>= 2000 ms)
//
// Zwracana wartość jest „zatrzaskowana” – pozostaje 1 lub 2,
// dopóki nie pojawi się nowe kliknięcie.

int sw_val(void)
{
    // 0 – brak nowego kliknięcia
    // 1 – krótki klik   (< 2000 ms)
    // 2 – długi klik    (>= 2000 ms i < 5000 ms)
    // 3 – bardzo długi  (>= 5000 ms)

    static int     state   = 0;      // 0: IDLE, 1: WCIŚNIĘTY
    static int64_t t_start = 0;      // czas początku wciśnięcia [µs]

    int result  = 0;                             // to zwrócimy w tej iteracji
    int level   = gpio_get_level(PIN_KEY);       // 0 – wciśnięty, 1 – puszczony
    int64_t now = esp_timer_get_time();          // [µs]

    switch (state) {
    case 0: // IDLE – czekamy na nowe wciśnięcie z ISR
        if (s_key_pressed) {
            s_key_pressed = 0;                   // kasujemy flagę ISR (nowe wciśnięcie)
            if (level == 0) {                    // fizycznie przycisk wciśnięty
                state   = 1;
                t_start = now;
            }
        }
        break;

    case 1: // WCIŚNIĘTY – czekamy na puszczenie
        if (level == 1) {                        // przycisk puszczony
            int64_t dt_ms = (now - t_start) / 1000;  // µs → ms

            if (dt_ms >= 5000) {
                result = 3;                      // bardzo długi klik ≥ 5 s
            } else if (dt_ms >= 2000) {
                result = 2;                      // długi klik 2–5 s
            } else {
                result = 1;                      // krótki klik < 2 s
            }

            state = 0;                           // wracamy do IDLE
        }
        break;
    }

    return result;   // 0, 1, 2 lub 3 – niezerowe tylko w JEDNEJ iteracji po kliknięciu
}


