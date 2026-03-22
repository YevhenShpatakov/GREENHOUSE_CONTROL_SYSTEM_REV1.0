#include "thingspeak.h"
#include "app_config.h"
#include "sntp_util.h"

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#include "esp_http_client.h"
#include "esp_log.h"

#include <stdio.h>

static const char *TAG = "thingspeak";

/* Czekamy aż Wi-Fi będzie połączone (s_wifi_event_group, WIFI_CONNECTED_BIT z sntp_util) */
static esp_err_t ts_wait_for_wifi(TickType_t timeout_ticks)
{
    if (s_wifi_event_group == NULL) {
        ESP_LOGE(TAG, "WiFi event group is NULL. Did you call wifi_init_sta()?");
        return ESP_FAIL;
    }

    EventBits_t bits = xEventGroupWaitBits(
        s_wifi_event_group,
        WIFI_CONNECTED_BIT,
        pdFALSE,   // nie kasujemy bitu
        pdTRUE,    // wymagamy wszystkich podanych bitów
        timeout_ticks
    );

    if ((bits & WIFI_CONNECTED_BIT) == 0) {
        ESP_LOGE(TAG, "WiFi not connected (timeout waiting for WIFI_CONNECTED_BIT)");
        return ESP_ERR_TIMEOUT;
    }

    return ESP_OK;
}

/* Wspólny helper do wykonywania GET na ThingSpeak */
static esp_err_t ts_http_get(const char *url)
{
    // najpierw upewnij się, że mamy Wi-Fi
    esp_err_t err = ts_wait_for_wifi(pdMS_TO_TICKS(5000));
    if (err != ESP_OK) {
        return err;
    }

    esp_http_client_config_t cfg = {
        .url        = url,
        .method     = HTTP_METHOD_GET,
        .timeout_ms = 10000,
    };

    esp_http_client_handle_t client = esp_http_client_init(&cfg);
    if (!client) {
        ESP_LOGE(TAG, "esp_http_client_init failed");
        return ESP_FAIL;
    }

    err = esp_http_client_perform(client);
    if (err == ESP_OK) {
        int status = esp_http_client_get_status_code(client);
        if (status != 200) {
            ESP_LOGE(TAG, "ThingSpeak HTTP status %d", status);
            err = ESP_FAIL;
        }
    } else {
        ESP_LOGE(TAG, "HTTP request failed: %s", esp_err_to_name(err));
    }

    esp_http_client_cleanup(client);
    return err;
}

/* --- istniejące funkcje (2 pola) --- */

esp_err_t ts_send_two_fields_int(int v1, int v2)
{
	
	    esp_err_t err = ts_wait_for_wifi(pdMS_TO_TICKS(5000));
    if (err != ESP_OK) {
        return err;
    }
	
    char url[256];
    snprintf(url, sizeof(url),
             TS_BASE_URL "/update?api_key=%s&field1=%d&field2=%d",
             TS_WRITE_API_KEY, v1, v2);

    return ts_http_get(url);
}

esp_err_t ts_send_two_fields_float(float f1, float f2)
{
	
	    esp_err_t err = ts_wait_for_wifi(pdMS_TO_TICKS(5000));
    if (err != ESP_OK) {
        return err;
    }
	
    char url[256];
    snprintf(url, sizeof(url),
             TS_BASE_URL "/update?api_key=%s&field1=%.2f&field2=%.2f",
             TS_WRITE_API_KEY, f1, f2);

    return ts_http_get(url);
}

/* --- nowa funkcja: 3 czujniki → 6 pól --- */
/* field1,2 – T1,H1 (GPIO27)
 * field3,4 – T2,H2 (GPIO14)
 * field5,6 – T3,H3 (GPIO12)
 */
esp_err_t ts_send_six_fields_float(float t1, float h1,
                                   float t2, float h2,
                                   float t3, float h3)
{
	
	    esp_err_t err = ts_wait_for_wifi(pdMS_TO_TICKS(5000));
    if (err != ESP_OK) {
        return err;
    }
    
    char url[256];
    snprintf(url, sizeof(url),
             TS_BASE_URL "/update?api_key=%s&field1=%.2f&field2=%.2f&field3=%.2f&field4=%.2f&field5=%.2f&field6=%.2f",
             TS_WRITE_API_KEY,
             t1, h1,
             t2, h2,
             t3, h3);

    return ts_http_get(url);
}


esp_err_t ts_send_4_fields_float(float s1, float s2,
                                   float s3, float l){
									   
	esp_err_t err = ts_wait_for_wifi(pdMS_TO_TICKS(5000));
    if (err != ESP_OK) {
        return err;
    }
									   
		    char url[256];
    snprintf(url, sizeof(url),
             TS_BASE_URL "/update?api_key=%s&field1=%.2f&field2=%.2f&field3=%.2f&field4=%.2f",
             TS_WRITE_API_KEY2,
             s1, s2,
             s3, l);							   
									   
	    return ts_http_get(url);								   
}
                                   

