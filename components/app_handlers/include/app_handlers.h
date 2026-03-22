#pragma once
#include <sys/time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_event.h"

// EventGroup zdefiniowany w main.c (tu tylko extern)
extern EventGroupHandle_t s_wifi_events;
#define WIFI_CONNECTED_BIT BIT0

// Handlery
void wifi_ip_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data);
void sntp_sync_cb(struct timeval *tv);
