#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_sntp.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Flagi do oczekiwania na IP */
extern EventGroupHandle_t s_wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0

/* Start stacji Wi-Fi i rejestracja handlerów; blokuje się dopiero w main na EventGroup */
void wifi_init_sta(const char *ssid, const char *pass);

/* Uruchomienie SNTP z trzema serwerami pool.ntp.org */
void sntp_start(void);

#ifdef __cplusplus
}
#endif
