// ssr.c
#include "ssr.h"

static esp_err_t ssr_configure_pin(gpio_num_t gpio_num)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << gpio_num,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    esp_err_t err = gpio_config(&io_conf);
    if (err != ESP_OK) {
        return err;
    }

    // Domyślnie wyłącz przekaźnik (0 = OFF, 1 = ON)
    return gpio_set_level(gpio_num, 0);
}

esp_err_t ssr_init(void)
{
    esp_err_t err;

    err = ssr_configure_pin(SSR1_GPIO);
    if (err != ESP_OK) return err;

    err = ssr_configure_pin(SSR2_GPIO);
    if (err != ESP_OK) return err;

    err = ssr_configure_pin(SSR3_GPIO);
    if (err != ESP_OK) return err;

    return ESP_OK;
}

void SSR1(uint8_t state)
{
    // 0 = wyłączony, !=0 = włączony
    gpio_set_level(SSR1_GPIO, state ? 1 : 0);
}

void SSR2(uint8_t state)
{
    gpio_set_level(SSR2_GPIO, state ? 1 : 0);
}

void SSR3(uint8_t state)
{
    gpio_set_level(SSR3_GPIO, state ? 1 : 0);
}
