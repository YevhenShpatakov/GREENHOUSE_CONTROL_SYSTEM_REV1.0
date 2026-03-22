#pragma once

// ===== Wi-Fi =====
#define WIFI_SSID   "Virus Detected"
#define WIFI_PASS   "SLAVA_UKRAINI"

// ===== ThingSpeak =====
#define TS_BASE_URL       "http://api.thingspeak.com"
#define TS_WRITE_API_KEY  "Q7YOB2SDQ4WPWZJ7"
#define TS_WRITE_API_KEY2  "ZTRLGJM69UA5XS75"

// ===== Strefy czasowe (POSIX TZ) =====
#define TZ_EU_KYIV    "EET-2EEST,M3.5.0/3,M10.5.0/4"
#define TZ_EU_WARSAW  "CET-1CEST,M3.5.0/2,M10.5.0/3"

// ===== NTP =====
#define NTP0 "pool.ntp.org"
#define NTP1 "time.google.com"
#define NTP2 "pl.pool.ntp.org"

// ===== I2C (LCD1602 na PCF8574) =====
#define I2C_MASTER_NUM             I2C_NUM_0
#define I2C_MASTER_SCL_IO          GPIO_NUM_22
#define I2C_MASTER_SDA_IO          GPIO_NUM_21
#define I2C_MASTER_FREQ_HZ         400000
#define I2C_MASTER_RX_BUF_DISABLE  0
#define I2C_MASTER_TX_BUF_DISABLE  0
