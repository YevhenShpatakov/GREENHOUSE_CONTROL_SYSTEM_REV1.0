/*------------------------------------------------------------------------------
    DHT22 temperature & humidity sensor AM2302 (DHT22) driver for ESP32
    Jun 2017:  Ricardo Timmermann, new for DHT22    
    Code Based on Adafruit Industries and Sam Johnston and Coffe & Beer. Please help
    to improve this code. 
    
    This example code is in the Public Domain (or CC0 licensed, at your option.)
    Unless required by applicable law or agreed to in writing, this
    software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
    CONDITIONS OF ANY KIND, either express or implied.
    PLEASE KEEP THIS CODE IN LESS THAN 0XFF LINES. EACH LINE MAY CONTAIN ONE BUG !!!
---------------------------------------------------------------------------------*/

#include "soc/gpio_num.h"
#define LOG_LOCAL_LEVEL ESP_LOG_VERBOSE

#include <stdio.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"

#include "DHT22.h"

// == global defines =============================================

static const char* TAG = "DHT";

// globalny pin – teraz jako gpio_num_t
gpio_num_t DHTgpio = GPIO_NUM_27;      
float      humidity    = 0.0f;
float      temperature = 0.0f;

// == set the DHT used pin =======================================

void setDHTgpio(gpio_num_t gpio_num)
{
    // zapamiętujemy numer pinu używany przez resztę drivera
    DHTgpio = gpio_num;

    // zresetuj konfigurację pinu do stanu domyślnego
    gpio_reset_pin(DHTgpio);

    // nie ustawiamy tutaj kierunku – readDHT() robi to każdorazowo:
    // gpio_set_direction(DHTgpio, GPIO_MODE_OUTPUT);
    // gpio_set_direction(DHTgpio, GPIO_MODE_INPUT);
    //
    // jeśli korzystasz z zewnętrznego rezystora pull-up (zalecane dla DHT),
    // nie trzeba włączać wewnętrznego pull-upa.
}

// == get temp & hum =============================================

float getHumidity(void)    { return humidity;    }
float getTemperature(void) { return temperature; }

// == error handler ===============================================

void errorHandler(int response)
{
    switch (response) {
        case DHT_TIMEOUT_ERROR:
            ESP_LOGE(TAG, "DHT Timeout error\n");
            break;

        case DHT_CHECKSUM_ERROR:
            ESP_LOGE(TAG, "CheckSum error\n");
            break;

        case DHT_OK:
            break;

        default:
            ESP_LOGE(TAG, "Unknown error\n");
            break;
    }
}

/*-------------------------------------------------------------------------------
;
;   get next state 
;
;   I don't like this logic. It needs some interrupt blocking / priority
;   to ensure it runs in realtime.
;
;--------------------------------------------------------------------------------*/

int getSignalLevel(int usTimeOut, bool state)
{
    int uSec = 0;

    while (gpio_get_level(DHTgpio) == state) {
        if (uSec > usTimeOut)
            return -1;

        ++uSec;
        esp_rom_delay_us(1);   // 1 µs delay
    }

    return uSec;
}

/*----------------------------------------------------------------------------
;
;   read DHT22 sensor
;   copy/paste from AM2302/DHT22 Docu:
;   DATA: Hum = 16 bits, Temp = 16 Bits, check-sum = 8 Bits
;   Example: MCU has received 40 bits data from AM2302 as
;   0000 0010 1000 1100 0000 0001 0101 1111 1110 1110
;   16 bits RH data + 16 bits T data + check sum
;   1) we convert 16 bits RH data from binary system to decimal system, 0000 0010 1000 1100 → 652
;      Binary system Decimal system: RH=652/10=65.2%RH
;   2) we convert 16 bits T data from binary system to decimal system, 0000 0001 0101 1111 → 351
;      Binary system Decimal system: T=351/10=35.1°C
;   When highest bit of temperature is 1, it means the temperature is below 0 degree Celsius.
;----------------------------------------------------------------------------*/

int readDHT(void)
{
    int uSec = 0;

    const int MAXdhtData = 5;
    uint8_t   dhtData[MAXdhtData];
    uint8_t   byteInx = 0;
    uint8_t   bitInx  = 7;

    for (int k = 0; k < MAXdhtData; k++) {
        dhtData[k] = 0;
    }

    // == Send start signal to DHT sensor ==========================

    gpio_set_direction(DHTgpio, GPIO_MODE_OUTPUT);

    // pull down for 3 ms for a smooth and nice wake up 
    gpio_set_level(DHTgpio, 0);
    esp_rom_delay_us(3000);

    // pull up for 25 us for a gentle asking for data
    gpio_set_level(DHTgpio, 1);
    esp_rom_delay_us(25);

    gpio_set_direction(DHTgpio, GPIO_MODE_INPUT);     // change to input mode
  
    // == DHT will keep the line low for ~80 us and then high for ~80 us ==

    // bardziej tolerancyjne progi czasowe (jitter od Wi-Fi / RTOS)
    uSec = getSignalLevel(200, 0);   // LOW, wcześniej 85
    if (uSec < 0) return DHT_TIMEOUT_ERROR;

    uSec = getSignalLevel(200, 1);   // HIGH, wcześniej 85
    if (uSec < 0) return DHT_TIMEOUT_ERROR;

    // == No errors, read the 40 data bits ==========================
    for (int k = 0; k < 40; k++) {

        // -- starts new data transmission with >50 us low signal
        uSec = getSignalLevel(120, 0);   // LOW, wcześniej 56
        if (uSec < 0) return DHT_TIMEOUT_ERROR;

        // -- check to see if after >70us rx data is a 0 or a 1
        uSec = getSignalLevel(200, 1);   // HIGH, wcześniej 75
        if (uSec < 0) return DHT_TIMEOUT_ERROR;

        // add the current read to the output data
        if (uSec > 40) {                 // próg detekcji „1” zostaje ten sam
            dhtData[byteInx] |= (1 << bitInx);
        }

        // index to next byte
        if (bitInx == 0) {
            bitInx = 7;    // restart at MSB
            ++byteInx;     // next byte
        } else {
            --bitInx;
        }
    }

    // == get humidity from Data[0] & Data[1] =======================

    humidity  = dhtData[0];
    humidity *= 0x100;           // << 8
    humidity += dhtData[1];
    humidity /= 10;

    // == get temp from Data[2] & Data[3] ===========================

    temperature  = dhtData[2] & 0x7F;
    temperature *= 0x100;        // << 8
    temperature += dhtData[3];
    temperature /= 10;

    if (dhtData[2] & 0x80)       // negative temp
        temperature *= -1;

    // == verify if checksum is ok ==================================

    if (dhtData[4] ==
        ((dhtData[0] + dhtData[1] + dhtData[2] + dhtData[3]) & 0xFF)) {
        return DHT_OK;
    } else {
        return DHT_CHECKSUM_ERROR;
    }
    
}
