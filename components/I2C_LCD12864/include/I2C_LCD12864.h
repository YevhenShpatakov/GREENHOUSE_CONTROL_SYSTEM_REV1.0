#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

/* Używamy NG-typu uchwytu tylko w sygnaturze wrappera */
#include "driver/i2c_master.h"

/* MCP23017 rejestry */
typedef enum {
  MCP23_PORT_A = 0,
  MCP23_PORT_B = 1
} mcp23_port_t;

typedef enum {
  MCP_IODIR_A = 0x00, MCP_IODIR_B = 0x01,
  MCP_IPOL_A  = 0x02, MCP_IPOL_B  = 0x03,
  MCP_GPINTEN_A=0x04, MCP_GPINTEN_B=0x05,
  MCP_DEFVAL_A =0x06, MCP_DEFVAL_B =0x07,
  MCP_INTCON_A =0x08, MCP_INTCON_B =0x09,
  MCP_IOCON    =0x0A,
  MCP_GPPU_A   =0x0C, MCP_GPPU_B  =0x0D,
  MCP_INTF_A   =0x0E, MCP_INTF_B  =0x0F,
  MCP_INTCAP_A =0x10, MCP_INTCAP_B=0x11,
  MCP_GPIO_A   =0x12, MCP_GPIO_B  =0x13,
  MCP_OLAT_A   =0x14, MCP_OLAT_B  =0x15
} mcp23_reg_t;

/* Uchwyt sterownika LCD12864 przez MCP23017 (legacy I2C) */
typedef struct {
  int      i2c_port;        /* I2C_NUM_0 */
  uint8_t  i2c_addr;        /* 0x20 .. 0x27 */
  uint32_t scl_hz;          /* np. 100 kHz */
  bool     bl_active_low;   /* PA1 active-low */
  uint8_t  bl_state;        /* 0=ON, 1=OFF (dla active-low) */
} i2c_lcd12864_t;

/* --- API publiczne --- */

/* Legacy-init: używa starego drivera I2C z IDF (driver/i2c.h) */
esp_err_t i2c_lcd12864_init(i2c_lcd12864_t *dev,
                            int port, int sda, int scl,
                            uint32_t freq_hz, uint8_t addr);

/* Wrapper NG → legacy: ignoruje 'bus' i woła i2c_lcd12864_init() */
esp_err_t i2c_lcd12864_init_ex(i2c_lcd12864_t *dev,
                               uint8_t mcp_addr,
                               uint32_t scl_hz);

void i2c_lcd12864_fill_buffer(i2c_lcd12864_t *dev, bool fill_type);
void i2c_lcd12864_clear_buffer(i2c_lcd12864_t *dev);
void i2c_lcd12864_clear(i2c_lcd12864_t *dev, bool type_clear, bool fill_type);
void i2c_lcd12864_send_buffer(i2c_lcd12864_t *dev, bool type_flush);
void i2c_lcd12864_setBL_on(i2c_lcd12864_t *dev);
void i2c_lcd12864_setBL_off(i2c_lcd12864_t *dev);
