// I2C_LCD12864.c  (wersja z minimalnymi opóźnieniami)

#include "I2C_LCD12864.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_rom_sys.h"

#include "driver/i2c.h"        /* legacy I2C driver */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lcdBase.h"

static const char *TAG = "lcd12864_legacy";

// --- LCD TIMING (tunable) -------------------------------------------------
// Impuls E i małe odstępy (min ok. 450 ns) – zostawiamy 1 µs.
#define LCD_T_E_US          1

// Typowe komendy (Function Set, Entry Mode, Display ON, Set GDRAM Addr).
// Dla wielu kontrolerów 10–20 µs wystarcza; wcześniej miałeś 72 µs.
#define LCD_T_CMD_US        72

// Dłuższe komendy: Clear Display / Return Home – wymagają ~1.6 ms.
#define LCD_T_CLEAR_US      10

// Drobne opóźnienia w init między zmianami linii sterujących.
#define LCD_T_INIT_STEP_US  5
// --------------------------------------------------------------------------


/* ── proste helpers I2C (legacy) ───────────────────────────── */

static esp_err_t mcp_write8(int port, uint8_t addr, uint8_t reg, uint8_t v)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (addr<<1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write_byte(cmd, v,   true);
    i2c_master_stop(cmd);
    esp_err_t e = i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(20)); // było 200 ms
    i2c_cmd_link_delete(cmd);
    return e;
}

static esp_err_t mcp_write16(int port, uint8_t addr, uint8_t reg, uint8_t a, uint8_t b)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (addr<<1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write_byte(cmd, a,   true);
    i2c_master_write_byte(cmd, b,   true);
    i2c_master_stop(cmd);
    esp_err_t e = i2c_master_cmd_begin(port, cmd, pdMS_TO_TICKS(20)); // było 200 ms
    i2c_cmd_link_delete(cmd);
    return e;
}

/* zapis kontrolny i danych zgodnie z Twoją mapą pinów */
static inline esp_err_t write_gpio_a(i2c_lcd12864_t *dev, uint8_t v)
{
    return mcp_write8(dev->i2c_port, dev->i2c_addr, MCP_GPIO_A, v);
}
static inline esp_err_t write_gpio_b(i2c_lcd12864_t *dev, uint8_t v)
{
    return mcp_write8(dev->i2c_port, dev->i2c_addr, MCP_GPIO_B, v);
}

/* onParallelMode() – Twoja sekwencja, zredukowane pauzy */
static void onParallelMode(i2c_lcd12864_t *dev)
{
    write_gpio_a(dev, 0x24); esp_rom_delay_us(LCD_T_INIT_STEP_US);
    write_gpio_a(dev, 0x34); esp_rom_delay_us(LCD_T_INIT_STEP_US);
    write_gpio_a(dev, 0x14); esp_rom_delay_us(LCD_T_INIT_STEP_US);
}

/* transfer() – RS/D-I na PA7, R/W na PA6, E na PA5; dane na PB[7:0] */
static void transfer(i2c_lcd12864_t *dev, uint8_t type_, uint8_t data)
{
    uint8_t ctrl = 0x34;             /* PSB & RST pull-up, E=1 */
    if (!dev->bl_state) ctrl |= 0x02;/* PA1 active-low -> ON=0 => ustaw bit */
    write_gpio_a(dev, ctrl);

    if (type_ > 0) ctrl |= (1u<<7); else ctrl &= ~(1u<<7); /* D/I */
    ctrl &= ~(1u<<6); /* R/W=0 (write) */
    write_gpio_a(dev, ctrl);

    write_gpio_b(dev, data);
    esp_rom_delay_us(LCD_T_E_US);    // krótki setup przed opadającą krawędzią E

    ctrl &= ~(1u<<5); /* E=0 – latching */
    write_gpio_a(dev, ctrl);
    esp_rom_delay_us(LCD_T_E_US);    // krótki hold po opadającej krawędzi
}

/* ── INIT legacy (driver/i2c.h) ───────────────────────────── */

esp_err_t i2c_lcd12864_init(i2c_lcd12864_t *dev,
                            int port, int sda, int scl,
                            uint32_t freq_hz, uint8_t addr)
{
    if (!dev) return ESP_ERR_INVALID_ARG;

    dev->i2c_port = port;
    dev->i2c_addr = addr ? addr : 0x20;
    dev->scl_hz   = (freq_hz ? freq_hz : 1000000);
    dev->bl_active_low = true;
    dev->bl_state = 1;   /* startowo OFF */

    /* Konfiguracja legacy I2C */
    i2c_config_t c = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = sda,
        .scl_io_num = scl,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = dev->scl_hz
    };
    ESP_RETURN_ON_ERROR(i2c_param_config(port, &c), TAG, "i2c_param_config");
    ESP_RETURN_ON_ERROR(i2c_driver_install(port, I2C_MODE_MASTER, 0, 0, 0), TAG, "i2c_driver_install");

    /* MCP23017: IOCON, pull-up, kierunki, polaryzacje */
    ESP_RETURN_ON_ERROR(mcp_write8 (dev->i2c_port, dev->i2c_addr, MCP_IOCON, 0b00100000), TAG, "IOCON");
    ESP_RETURN_ON_ERROR(mcp_write16(dev->i2c_port, dev->i2c_addr, MCP_GPPU_A, 0xFF, 0xFF), TAG, "GPPU AB");

    ESP_RETURN_ON_ERROR(mcp_write8 (dev->i2c_port, dev->i2c_addr, MCP_IODIR_A, 0x00), TAG, "IODIR_A");
    ESP_RETURN_ON_ERROR(mcp_write8 (dev->i2c_port, dev->i2c_addr, MCP_GPPU_A , 0xFF), TAG, "GPPU_A");
    ESP_RETURN_ON_ERROR(mcp_write8 (dev->i2c_port, dev->i2c_addr, MCP_IPOL_A , 0x00), TAG, "IPOL_A");

    ESP_RETURN_ON_ERROR(mcp_write8 (dev->i2c_port, dev->i2c_addr, MCP_IODIR_B, 0x00), TAG, "IODIR_B");
    ESP_RETURN_ON_ERROR(mcp_write8 (dev->i2c_port, dev->i2c_addr, MCP_GPPU_B , 0xFF), TAG, "GPPU_B");
    ESP_RETURN_ON_ERROR(mcp_write8 (dev->i2c_port, dev->i2c_addr, MCP_IPOL_B , 0x00), TAG, "IPOL_B");

    /* tryb równoległy, reset i podstawowa inicjalizacja LCD */
    esp_rom_delay_us(10);
    ESP_RETURN_ON_ERROR(write_gpio_a(dev, 0x10), TAG, "PSB=1");
    ESP_RETURN_ON_ERROR(write_gpio_b(dev, 0x00), TAG, "PORTB=0");
    esp_rom_delay_us(20);
    ESP_RETURN_ON_ERROR(write_gpio_a(dev, 0x14), TAG, "PSB=1 & RST=1");

    onParallelMode(dev);

    // Zwykłe komendy – skrócone do ~12 µs
    transfer(dev, 0, 0x34); esp_rom_delay_us(LCD_T_CMD_US);
    transfer(dev, 0, 0x30); esp_rom_delay_us(LCD_T_CMD_US);
    transfer(dev, 0, 0x0C); esp_rom_delay_us(LCD_T_CMD_US);

    // Clear – zostaje długie (1.6 ms)
    transfer(dev, 0, 0x01); esp_rom_delay_us(LCD_T_CLEAR_US);

    transfer(dev, 0, 0x06); esp_rom_delay_us(LCD_T_CMD_US);

    transfer(dev, 0, 0x34); esp_rom_delay_us(LCD_T_CMD_US);
    transfer(dev, 0, 0x36); esp_rom_delay_us(LCD_T_CMD_US);
    transfer(dev, 0, 0x80); esp_rom_delay_us(LCD_T_CMD_US);
    transfer(dev, 0, 0x80); // adres 0, lewa strona

    lcd_base_clear_buffer();

    ESP_LOGI(TAG, "LCD12864 init OK (legacy), addr=0x%02X", dev->i2c_addr);
    return ESP_OK;
}

/* ── WRAPPER NG → LEGACY (bez zmian) ──────────────────────── */
esp_err_t i2c_lcd12864_init_ex(i2c_lcd12864_t *dev,
                               uint8_t mcp_addr,
                               uint32_t scl_hz)
{
     /* nie używamy */
    const int port = I2C_NUM_0;
    const int sda  = 21;
    const int scl  = 22;
    return i2c_lcd12864_init(dev, port, sda, scl, scl_hz, mcp_addr);
}

/* ── Funkcje publiczne (bez zmian merytorycznych) ─────────── */

void i2c_lcd12864_fill_buffer(i2c_lcd12864_t *dev, bool fill_type)
{
    (void)dev;
    lcd_base_fill_buffer(fill_type);
}
void i2c_lcd12864_clear_buffer(i2c_lcd12864_t *dev)
{
    (void)dev;
    lcd_base_clear_buffer();
}

void i2c_lcd12864_clear(i2c_lcd12864_t *dev, bool type_clear, bool fill_type)
{
    if (type_clear == 0) {
        for (uint8_t i = 0; i < 32; i++) {
            transfer(dev, 0, 0x80 | i);
            transfer(dev, 0, 0x80);
            for (uint8_t j = 0; j < 32; j++) transfer(dev, 1, fill_type ? 0xFF : 0x00);
        }
    } else {
        for (uint8_t count = 0; count <= 8; count += 8) {
            for (uint8_t i = 0; i < 32; i++) {
                transfer(dev, 0, 0x80 | i);
                transfer(dev, 0, 0x80 | count);
                for (uint8_t j = 0; j < 16; j++) transfer(dev, 1, fill_type ? 0xFF : 0x00);
            }
        }
    }
}

void i2c_lcd12864_send_buffer(i2c_lcd12864_t *dev, bool type_flush)
{
    uint8_t tmp=0;
    if (type_flush == 0) {
        for (uint8_t row=0; row<32; row++) {
            transfer(dev,0,0x80|row);
            transfer(dev,0,0x80);
            for (uint8_t b=0;b<16;b++){ tmp=lcd_base_frame()[row][b]; transfer(dev,1,tmp); }
            for (uint8_t b=0;b<16;b++){ tmp=lcd_base_frame()[row+32][b]; transfer(dev,1,tmp); }
        }
    } else {
        for (uint8_t row=0; row<64; row++) {
            if (row<32){ transfer(dev,0,0x80|row); transfer(dev,0,0x80); }
            else       { transfer(dev,0,0x80|(row-32)); transfer(dev,0,0x80|8); }
            for (uint8_t b=0;b<16;b++){ tmp=lcd_base_frame()[row][b]; transfer(dev,1,tmp); }
        }
    }
}

/* podświetlenie: PA1 active-low */
void i2c_lcd12864_setBL_off(i2c_lcd12864_t *dev)
{
    dev->bl_state = 1;
    write_gpio_a(dev, 0x14); /* BL=1 (OFF) */
}
void i2c_lcd12864_setBL_on(i2c_lcd12864_t *dev)
{
    dev->bl_state = 0;
    write_gpio_a(dev, 0x16); /* BL=0 (ON) */
}
