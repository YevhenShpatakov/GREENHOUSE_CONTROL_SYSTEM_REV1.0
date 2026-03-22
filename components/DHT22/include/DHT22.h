/* 
    DHT22 temperature sensor driver
*/

#ifndef DHT22_H_  
#define DHT22_H_

#include <stdbool.h>
#include "driver/gpio.h"   // dla typu gpio_num_t

#define DHT_OK             0
#define DHT_CHECKSUM_ERROR -1
#define DHT_TIMEOUT_ERROR  -2

// == function prototypes =======================================

// teraz przyjmujemy gpio_num_t zamiast int
void  setDHTgpio(gpio_num_t gpio_num);

void  errorHandler(int response);
int   readDHT(void);
float getHumidity(void);
float getTemperature(void);
int   getSignalLevel(int usTimeOut, bool state);

#endif /* DHT22_H_ */
