#ifndef __BH1750_H__
#define __BH1750_H__

#include <stdint.h>
#include <driver/i2c.h>
#include <esp_err.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BH1750_ADDR_LO 0x23 //!< I2C address when ADDR pin floating/low
#define BH1750_ADDR_HI 0x5C //!< I2C address when ADDR pin high

/* Dla wygody – domyślny adres, jak w Twoim przykładzie */
#define BH1750_ADDR    BH1750_ADDR_LO

typedef enum
{
    BH1750_MODE_ONE_TIME = 0, //!< One time measurement
    BH1750_MODE_CONTINUOUS    //!< Continuous measurement
} bh1750_mode_t;

typedef enum
{
    BH1750_RES_LOW = 0,  //!< 4 lx resolution, measurement time is usually 16 ms
    BH1750_RES_HIGH,     //!< 1 lx resolution, measurement time is usually 120 ms
    BH1750_RES_HIGH2     //!< 0.5 lx resolution, measurement time is usually 120 ms
} bh1750_resolution_t;

/* Prosty deskryptor urządzenia – jak w oryginale */
typedef struct
{
    i2c_port_t port;
    uint8_t addr;
    i2c_config_t i2c_conf;
} i2c_dev_t;

/* Funkcje „niskopoziomowe” – jak były */
esp_err_t bh1750_init_desc(i2c_dev_t *dev, uint8_t addr,
                           i2c_port_t port, gpio_num_t sda_gpio, gpio_num_t scl_gpio);
esp_err_t bh1750_free_desc(i2c_dev_t *dev);
esp_err_t bh1750_power_down(i2c_dev_t *dev);
esp_err_t bh1750_power_on(i2c_dev_t *dev);
esp_err_t bh1750_setup(i2c_dev_t *dev, bh1750_mode_t mode, bh1750_resolution_t resolution);
uint16_t bh1750_read(i2c_dev_t *dev);


/* NOWE: wrapper „w stylu LCD12864” – robi I2C + init sensora */
esp_err_t i2c_bh1750_init_ex(i2c_dev_t *dev,
                             uint8_t addr,
                             uint32_t scl_hz);

#ifdef __cplusplus
}
#endif

#endif /* __BH1750_H__ */
