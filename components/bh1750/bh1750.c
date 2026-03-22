#include <stdio.h>
#include <esp_log.h>
#include <driver/i2c.h>
#include "bh1750.h"

static const char *TAG = "BH1750";

#define I2C_FREQ_HZ 400000

#define OPCODE_POWER_DOWN       0x00
#define OPCODE_POWER_ON         0x01
#define OPCODE_CONTINUOUS_HIGH  0x10
#define OPCODE_ONE_TIME_HIGH    0x20

/* PINS dla „init_ex” – tak jak w Twoim main.c */
#define BH1750_I2C_PORT   I2C_NUM_0
#define BH1750_I2C_SDA    GPIO_NUM_21
#define BH1750_I2C_SCL    GPIO_NUM_22

static esp_err_t send_command(i2c_dev_t *dev, uint8_t cmd)
{
    return i2c_master_write_to_device(dev->port, dev->addr, &cmd, 1, pdMS_TO_TICKS(100));
}

esp_err_t bh1750_init_desc(i2c_dev_t *dev, uint8_t addr,
                           i2c_port_t port, gpio_num_t sda_gpio, gpio_num_t scl_gpio)
{
    if (!dev) return ESP_ERR_INVALID_ARG;

    dev->port = port;
    dev->addr = addr;

    /* Możesz przechowywać config jeśli chcesz go ewentualnie użyć później */
    dev->i2c_conf.mode = I2C_MODE_MASTER;
    dev->i2c_conf.sda_io_num = sda_gpio;
    dev->i2c_conf.scl_io_num = scl_gpio;
    dev->i2c_conf.sda_pullup_en = GPIO_PULLUP_ENABLE;
    dev->i2c_conf.scl_pullup_en = GPIO_PULLUP_ENABLE;
    dev->i2c_conf.master.clk_speed = I2C_FREQ_HZ;

    ESP_LOGI(TAG, "BH1750 descriptor init: addr=0x%02X, port=%d", addr, port);
    return ESP_OK;
}

esp_err_t bh1750_free_desc(i2c_dev_t *dev)
{
    if (!dev) return ESP_ERR_INVALID_ARG;

    ESP_LOGI(TAG, "BH1750 descriptor freed.");
    return ESP_OK;
}

esp_err_t bh1750_power_down(i2c_dev_t *dev)
{
    return send_command(dev, OPCODE_POWER_DOWN);
}

esp_err_t bh1750_power_on(i2c_dev_t *dev)
{
    return send_command(dev, OPCODE_POWER_ON);
}

esp_err_t bh1750_setup(i2c_dev_t *dev, bh1750_mode_t mode, bh1750_resolution_t resolution)
{
    uint8_t opcode;

    if (mode == BH1750_MODE_CONTINUOUS)
    {
        opcode = OPCODE_CONTINUOUS_HIGH;
    }
    else
    {
        opcode = OPCODE_ONE_TIME_HIGH;
    }

    /* Możesz rozwinąć obsługę resolution, teraz jest „na sztywno” jak w oryginale */
    (void)resolution;

    return send_command(dev, opcode);
}

uint16_t bh1750_read(i2c_dev_t *dev)
{
    if (!dev) return 0xFFFF;   // 0xFFFF – kod błędu

    uint8_t  buf[2] = {0};
    uint16_t level  = 0;

    esp_err_t err = i2c_master_read_from_device(dev->port,
                                                dev->addr,
                                                buf,
                                                2,
                                                pdMS_TO_TICKS(100));
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to read from sensor: %s", esp_err_to_name(err));
        return 0xFFFF;         // błąd odczytu
    }

    level = (buf[0] << 8) | buf[1];
    level = (level * 10) / 12; // przeliczenie na lx (jak w Twoim kodzie)

    return level;
}

/* ──────────────────────────────────────────────── */
/* NOWE: init „w stylu LCD12864”                   */
/* ──────────────────────────────────────────────── */

esp_err_t i2c_bh1750_init_ex(i2c_dev_t *dev,
                             uint8_t addr,
                             uint32_t scl_hz)
{
    if (!dev) return ESP_ERR_INVALID_ARG;

    /* 1) Konfiguracja I2C – działa samodzielnie w projekcie bez LCD */
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = BH1750_I2C_SDA,
        .scl_io_num = BH1750_I2C_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = scl_hz
    };

    esp_err_t err;

    err = i2c_param_config(BH1750_I2C_PORT, &conf);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "i2c_param_config failed: %s", esp_err_to_name(err));
        return err;
    }

    err = i2c_driver_install(BH1750_I2C_PORT, I2C_MODE_MASTER, 0, 0, 0);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "i2c_driver_install failed: %s", esp_err_to_name(err));
        return err;
    }

    /* 2) Deskryptor + konfiguracja BH1750 (to co wcześniej robiłeś w main.c) */
    err = bh1750_init_desc(dev, addr, BH1750_I2C_PORT,
                           BH1750_I2C_SDA, BH1750_I2C_SCL);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "bh1750_init_desc failed: %s", esp_err_to_name(err));
        return err;
    }

    err = bh1750_power_on(dev);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "bh1750_power_on failed: %s", esp_err_to_name(err));
        return err;
    }

    err = bh1750_setup(dev, BH1750_MODE_CONTINUOUS, BH1750_RES_HIGH);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "bh1750_setup failed: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "BH1750 init_ex OK: addr=0x%02X, port=%d, freq=%" PRIu32 " Hz",
             addr, BH1750_I2C_PORT, scl_hz);

    return ESP_OK;
}
