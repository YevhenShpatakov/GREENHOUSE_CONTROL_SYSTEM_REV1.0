#pragma once
#include "esp_err.h"

/* dotychczasowe funkcje – zostawiamy dla zgodności */
esp_err_t ts_send_two_fields_int(int v1, int v2);
esp_err_t ts_send_two_fields_float(float f1, float f2);

/* NOWA funkcja:
 * 3 czujniki DHT → 6 pól w jednym kanale ThingSpeak:
 *  field1,2 – T1, H1 (GPIO27)
 *  field3,4 – T2, H2 (GPIO14)
 *  field5,6 – T3, H3 (GPIO12)
 */
esp_err_t ts_send_six_fields_float(float t1, float h1,
                                   float t2, float h2,
                                   float t3, float h3);
esp_err_t ts_send_4_fields_float(float s1, float s2,
                                   float s3, float l);