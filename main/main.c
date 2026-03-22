// Wi-Fi + SNTP → LCD12864 (MCP23017), wyświetlanie pól struct tm
// + PRZYCISKI na ADC1 CH5 (GPIO33)
// Wyjście z okna TIMER na sw_val()==3 (≥5 s) z dowolnej pozycji kursora.
// Wersja z główną logiką w tasku main_task.

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

#include "esp_task_wdt.h"


#include "esp_system.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_sntp.h"

#include "sntp_util.h"      // wifi_init_sta, sntp_start, s_wifi_event_group, WIFI_CONNECTED_BIT
#include "I2C_LCD12864.h"
#include "lcdBase.h"
#include "u8x8_font.h"
#include "encoder.h"
#include "ssr.h"
#include "buttons.h"
#include "thingspeak.h"
#include "DHT22.h"
#include "bh1750.h"
#include "soil_moisture_sensor.h"


#define WIFI_SSID     "Virus Detected"
#define WIFI_PASS     "SLAVA_UKRAINI"
#define TZ_EU_WARSAW  "CET-1CEST,M3.5.0/2,M10.5.0/3"

#define MCP23017_ADDR  0x20
#define I2C_FREQ_HZ    400000
#define BH1750_I2C_ADDR  0x23


#define I2C_PORT  I2C_NUM_0
#define I2C_SDA   GPIO_NUM_21
#define I2C_SCL   GPIO_NUM_22

#define DHT1_PIN  GPIO_NUM_27
#define DHT2_PIN  GPIO_NUM_14
#define DHT3_PIN  GPIO_NUM_12

// soil1 – pierwszy czujnik
#define SOIL1_UNIT        ADC_UNIT_1
#define SOIL1_ADC_CHANNEL ADC_CHANNEL_6

// soil2 – drugi czujnik
#define SOIL2_UNIT        ADC_UNIT_1
#define SOIL2_ADC_CHANNEL ADC_CHANNEL_7

// soil3 – trzeci czujnik
#define SOIL3_UNIT        ADC_UNIT_1
#define SOIL3_ADC_CHANNEL ADC_CHANNEL_4

const gpio_num_t dht_pins[3] = { DHT1_PIN, DHT2_PIN, DHT3_PIN };

float g_t[3]   = {0};
float g_h[3]   = {0};
bool  g_valid  = false;  

static const char *TAG = "app";



volatile float S1 = 0.0f;
volatile float S2 = 0.0f;
volatile float S3 = 0.0f;

volatile float L = 0.0f;


void sensors_task(void *arg)
{
        TickType_t xLastWakeTime = xTaskGetTickCount();


    while (1) {
 // ─── ODCZYT WILGOTNOŚCI GLEBY ───
        float g_S1 = soil_val(SOIL_SENSOR_1);
        float g_S2 = soil_val(SOIL_SENSOR_2);
        float g_S3 = soil_val(SOIL_SENSOR_3);

        // ─── ODCZYT LUX Z BH1750 ───
        

        // ─── ODCZYT DHT – Twoja logika ───
        float t_local[3]   = {0};
        float h_local[3]   = {0};
        bool  all_ok_local = true;

        for (int i = 0; i < 3; ++i) {
            setDHTgpio(dht_pins[i]);
            int ret_dht = readDHT();
            if (ret_dht == DHT_OK) {
                h_local[i] = getHumidity();
                t_local[i] = getTemperature();
            } else {
                all_ok_local = false;
                // jeśli chcesz: errorHandler(ret_dht);
            }
        }

        // ─── ZAPIS DO ZMIENNYCH GLOBALNYCH ───
S1 = g_S1;
S2 = g_S2;
S3 = g_S3;
        

        if (all_ok_local) {
            for (int i = 0; i < 3; ++i) {
                g_t[i] = t_local[i];
                g_h[i] = h_local[i];
            }
            g_valid = true;
        } else {
            g_valid = false;   // sygnał dla innych tasków, że odczyt DHT był niepełny
        }

        // ─── ODŚWIEŻANIE CO 1 s ───
        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(15000));
    }
}


void main_task(void *arg)
{	static i2c_lcd12864_t lcd;
static i2c_dev_t      bh1750_dev;
    // NVS + netif + loop
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    


    ESP_ERROR_CHECK(ret);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Wi-Fi + czekanie na IP
    wifi_init_sta(WIFI_SSID, WIFI_PASS);
    (void)xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT,
                              pdFALSE, pdFALSE, portMAX_DELAY);

    // SNTP (stare API jak w Twoim projekcie)
    sntp_start();
    int retry = 0, max_retry = 15;
    while (sntp_get_sync_status() == SNTP_SYNC_STATUS_RESET && retry < max_retry) {
        ESP_LOGI(TAG, "Waiting for time sync… (%d/%d)", ++retry, max_retry);
        vTaskDelay(pdMS_TO_TICKS(2000));
    }

    // TZ
    setenv("TZ", TZ_EU_WARSAW, 1);
    tzset();

    // LCD

    ESP_ERROR_CHECK(i2c_lcd12864_init_ex(&lcd, MCP23017_ADDR, I2C_FREQ_HZ));
    lcd_base_set_font(z_font_5x8);
    lcd_base_set_inverting(false, false);
    i2c_lcd12864_setBL_on(&lcd);

    lcd_base_clear_buffer();
    lcd_base_draw_text(0,  0, "TZ: Europe/Warsaw");
    lcd_base_draw_text(0, 10, "Synced. Showing…");
    i2c_lcd12864_send_buffer(&lcd, 0);
    
ESP_ERROR_CHECK(bh1750_init_desc(&bh1750_dev,
                                 BH1750_I2C_ADDR,
                                 I2C_PORT,
                                 I2C_SDA,
                                 I2C_SCL));
ESP_ERROR_CHECK(bh1750_power_on(&bh1750_dev));
ESP_ERROR_CHECK(bh1750_setup(&bh1750_dev,
                             BH1750_MODE_CONTINUOUS,
                             BH1750_RES_HIGH));

    // Peripherals
    encoder_init();
    ssr_init();
    ESP_ERROR_CHECK(buttons_init());

    // 2) Pobieramy handle ADC1 z buttons.c
    adc_oneshot_unit_handle_t adc_handle = buttons_get_adc_handle();
    if (adc_handle == NULL) {
        ESP_LOGE("APP", "buttons_get_adc_handle() returned NULL");
    } else {
        // 3) Inicjalizujemy czujniki gleby na tym samym handle
        esp_err_t soil_ret = soil_init_with_handle(adc_handle,
                                                   SOIL1_ADC_CHANNEL,
                                                   SOIL2_ADC_CHANNEL,
                                                   SOIL3_ADC_CHANNEL);
        if (soil_ret != ESP_OK) {
            ESP_LOGE("APP", "soil_init_with_handle failed: %s",
                     esp_err_to_name(soil_ret));
        }
    }




// ─── STANY UI ───
static int enc_prev = 0;

// 0 = ekran główny, 1 = jesteśmy w menu (TIMER / CHx / CHx-settings)
static int in_menu  = 0;

// menu_state w środku "in_menu":
// 0 = ekran: "> TIMER"
// 1 = ekran wyboru kanału: CH1/CH2/CH3
// 2 = ekran ustawień wybranego kanału: MODE / TIME ON / TIME OFF
static int menu_state = 0;

static int field   = 0;   // w menu_state=1: CH1..CH3, w menu_state=2: MODE / TIME ON / TIME OFF
static int editing = 0;   // 0=nawigacja, 1=edycja

// który kanał edytujemy w menu_state=2: 0 -> CH1, 1 -> CH2, 2 -> CH3
static int ch_index = 0;

// tryb kanałów: 0 = DISABLE, 1 = ENABLE
static int mode_ch1 = 0;
static int mode_ch2 = 0;
static int mode_ch3 = 0;

// czasy ON/OFF dla 3 kanałów
static int hour_on[3]  = {0};
static int min_on[3]   = {0};
static int hour_off[3] = {0};
static int min_off[3]  = {0};

// który element czasu edytujemy przy TIME ON/OFF: 0=godzina, 1=minuta
static int time_part = 0;

// ─── WATERING ───
// docelowa wilgotność [%] – odniesienie dla algorytmu
static int watering_target  = 70;   // 70% domyślnie

// tryb podlewania: 0 = DISABLE, 1 = ENABLE
static int watering_mode    = 0;

// kanał dla podlewania: 0=CH1, 1=CH2, 2=CH3
static int watering_channel = 0;    // domyślnie CH1

// typ danych z czujników: 0 = AVG (średnia), 1 = MIN (minimum)
static int watering_type    = 0;    // domyślnie AVG


// ===== HEATING =====
static float heating_target = 15.0f;   // TEMPERATURE [°C] – domyślnie 15.0
static int   heating_mode   = 0;       // MODE: 0=DISABLE, 1=ENABLE
static int   heating_channel = 2;      // CHANNEL: 0=CH1,1=CH2,2=CH3 (domyślnie CH3)

// TYPE OF DATA:
// 0=AVG_INTERNAL, 1=AVG_TOTAL, 2=MIN_INTERNAL, 3=MIN_EXTERNAL
static int   heating_type = 0;

// histereza dla grzania, żeby nie “pykało” przekaźnikiem przy granicy
static float heating_hyst = 0.5f;

// stan wyjścia (zapamiętanie czy grzanie jest aktualnie włączone)
static int heating_out = 0;


// ───────── VENTILATION (konfiguracja) ─────────
static float vent_temp_thr = 30.0f;   // TEMPERATURE [°C]
static float vent_hum_thr  = 95.0f;   // HUMIDITY [%]
static int   vent_mode     = 0;       // 0=DISABLE, 1=ENABLE
static int   vent_channel  = 1;       // 0=CH1, 1=CH2, 2=CH3 (domyślnie CH2)

// TYPE OF DATA: 0..5
// 0=AVG_TEMP, 1=AVG_HUM, 2=AVG_TOTAL, 3=MAX_TEMP, 4=MAX_HUM, 5=MAX_TOTAL
static int   vent_type     = 2;       // domyślnie AVG_TOTAL

// stan wykonawczy + histereza (żeby nie "kłapało")
static int   vent_is_on    = 0;
static const float VENT_HYST_T = 1.0f;  // [°C]
static const float VENT_HYST_H = 2.0f;  // [%]





static int last_min_fired = -1;

char line0[64], line1[64], line2[64], line3[64], line4[64];

static char last0[64]     = {0};
static char last1[64]     = {0};
static char last2[64]     = {0};
static char last3[64]     = {0};
static char last4[64]     = {0};
static char last_head[20] = {0};


    uint16_t lux = 0;
// dla „edge” przycisków – jak w Twoim testerze
button_t last_btn = BTN_NONE;

TickType_t xLastWakeTime = xTaskGetTickCount();


//esp_task_wdt_delete(NULL);

while (1) {
    
    float metric = 0.0f;

    float t0 = g_t[0]; 
    float t1 = g_t[1]; 
    float t2 = g_t[2]; 

    float h1 = g_h[0];
    float h2 = g_h[1];
    float h3 = g_h[2];


    float t_avg = 0.5f * (t1 + t2);
    float h_avg = 0.5f * (h1 + h2);
    float t_max = (t1 > t2) ? t1 : t2;
    float h_max = (h1 > h2) ? h1 : h2;

    int want_on = 0;
    int want_off = 0;



   
	 lux = bh1750_read(&bh1750_dev);
	 lux = L;
	 
	 
    // ─── CZAS ───
    time_t now = time(NULL);
    struct tm lt;
    localtime_r(&now, &lt);

    int year  = lt.tm_year + 1900;
    int month = lt.tm_mon + 1;
    int day   = lt.tm_mday;
    int hour  = lt.tm_hour;
    int min   = lt.tm_min;
    int sec   = lt.tm_sec;

    // ─── ENKODER ───
    int sw_enc = sw_val();   // 0 brak, 1 krótki, 2 ≥2s, 3 ≥5s
    int enc    = enc_val();
    int delta  = enc - enc_prev;
    enc_prev   = enc;
    int rot_step = 0;
    if (delta > 0)      rot_step = 1;
    else if (delta < 0) rot_step = -1;

    // ─── PRZYCISKI ───
    button_t btn_now = buttons_read();
    int btn_edge = (btn_now != last_btn);
    last_btn = btn_now;

    int btn_nav_delta = 0;   // UP/DOWN
    int btn_step      = 0;   // LEFT/RIGHT
    int btn_toggle    = 0;   // SELECT

    if (btn_edge) {
        if (btn_now == BTN_UP)         btn_nav_delta = -1;
        else if (btn_now == BTN_DOWN)  btn_nav_delta = +1;
        else if (btn_now == BTN_LEFT)  btn_step      = -1;
        else if (btn_now == BTN_RIGHT) btn_step      = +1;
        else if (btn_now == BTN_SELECT) btn_toggle   =  1;
    }

    // ─────────────────────────────────────
    //  EKRAN GŁÓWNY (in_menu == 0)
    // ─────────────────────────────────────
    if (!in_menu) {

        // wejście do MENU: sw_enc == 2 (długi klik)
        if (sw_enc == 2) {
            in_menu    = 1;
            menu_state = 0;   // ekran "> TIMER"
            field      = 0;
            editing    = 0;
            // wyczyść cache, żeby wymusić odrysowanie
            last0[0] = last1[0] = last2[0] = last3[0] = last_head[0] = '\0';
        }
		
        snprintf(line0, sizeof(line0), "%02d:%02d:%02d | %02d-%02d-%04d", hour, min, sec, day, month, year);
snprintf(line1, sizeof(line1), "T: %.1f°C | %.1f°C | %.1f°C", g_t[0], g_t[1], g_t[2]);
snprintf(line2, sizeof(line2), "H: %.1f%% | %.1f%% | %.1f%%", g_h[0], g_h[1], g_h[2]);

    	snprintf(line3, sizeof(line3), "S: %.1f%% | %.1f%% | %.1f%%", S1, S1, S1);
    	snprintf(line4, sizeof(line4), "LIGHT=%.2d Lux",(int)lux);
        if (strcmp(line0, last0) != 0 ||
    strcmp(line1, last1) != 0 ||
    strcmp(line2, last2) != 0 ||
    strcmp(line3, last3) != 0 ||
    strcmp(line4, last4) != 0) {
            lcd_base_clear_buffer();

            lcd_base_draw_text(0,  0, line0);
            lcd_base_draw_text(0,  10, line1);
			lcd_base_draw_text(0,  20, line2);
			lcd_base_draw_text(0,  30, line3);
			lcd_base_draw_text(0,  40, line4);
            // MENU na dole – kursor domyślnie na MENU
            lcd_base_draw_text(0, 50, ">");
            lcd_base_draw_text(5, 50, "MENU");

            i2c_lcd12864_send_buffer(&lcd, 0);
            strcpy(last0, line0);
            strcpy(last1, line1);
            strcpy(last2, line2);
            strcpy(last3, line3);
            strcpy(last4, line4);
        }
    }
    // ─────────────────────────────────────
    //  JESTEŚMY W MENU (in_menu == 1)
    //  menu_state: 0 = "> TIMER"
    //              1 = wybór kanału (CH1/CH2/CH3)
    //              2 = ustawienia kanału
    // ─────────────────────────────────────
    else {

        // globalny powrót do ekranu głównego (z dowolnego podmenu)
        if (sw_enc == 3) {
            in_menu    = 0;
            menu_state = 0;
            editing    = 0;
            field      = 0;
            last0[0] = last1[0] = last2[0] = last3[0] = last_head[0] = '\0';
        } else {

// ── MENU_STATE 0: główne MENU (TIMER / WATERING) ──
if (menu_state == 0) {

    // nawigacja po pozycjach MENU: 0 = TIMER, 1 = WATERING
    if (!editing) {
        if (rot_step)      field += (rot_step > 0 ? 1 : -1);
        if (btn_nav_delta) field += (btn_nav_delta > 0 ? 1 : -1);
    if (field < 0) field = 3;
    if (field > 3) field = 0;

    }

if (sw_enc == 2) {
    if (field == 0) {
        // TIMER
        menu_state = 1;
        field = 0;
        editing = 0;
        last_head[0] = last0[0] = last1[0] = last2[0] = last3[0] = '\0';
    } else if (field == 1) {
        // WATERING
        menu_state = 10;
        field = 0;
        editing = 0;
        last_head[0] = last0[0] = last1[0] = last2[0] = last3[0] = '\0';
    } else if (field == 2) {
        // HEATING (u Ciebie już istnieje menu_state == 11)
        menu_state = 11;
        field = 0;
        editing = 0;
        last_head[0] = last0[0] = last1[0] = last2[0] = last3[0] = '\0';
    } else if (field == 3) {
        // VENTILATION (NOWE)
        menu_state = 12;
        field = 0;      // TEMPERATURE
        editing = 0;
        last_head[0] = last0[0] = last1[0] = last2[0] = last3[0] = '\0';
    }
}


char head[20], l0[16], l1[16], l2[16], l3[16];
strcpy(head, "MENU");
snprintf(l0, sizeof(l0), "TIMER");
snprintf(l1, sizeof(l1), "WATERING");
snprintf(l2, sizeof(l2), "HEATING");
snprintf(l3, sizeof(l3), "VENTILATION");

if (strcmp(head, last_head) ||
    strcmp(l0,   last0)     ||
    strcmp(l1,   last1)     ||
    strcmp(l2,   last2)     ||
    strcmp(l3,   last3)     ||
    rot_step || btn_nav_delta || btn_edge || sw_enc) {

    lcd_base_clear_buffer();
    lcd_base_draw_text(5,  0, head);

    int y0=10, y1=20, y2=30, y3=40;
    if (field == 0) lcd_base_draw_text(0, y0, ">");
    if (field == 1) lcd_base_draw_text(0, y1, ">");
    if (field == 2) lcd_base_draw_text(0, y2, ">");
    if (field == 3) lcd_base_draw_text(0, y3, ">");

    lcd_base_draw_text(5, y0, l0);
    lcd_base_draw_text(5, y1, l1);
    lcd_base_draw_text(5, y2, l2);
    lcd_base_draw_text(5, y3, l3);

    i2c_lcd12864_send_buffer(&lcd, 0);

    strcpy(last_head, head);
    strcpy(last0, l0);
    strcpy(last1, l1);
    strcpy(last2, l2);
    strcpy(last3, l3);
}

} else if (menu_state == 1) {

                // nawigacja po CH1..CH3
                if (rot_step)       field += (rot_step > 0 ? 1 : -1);
                if (btn_nav_delta)  field += (btn_nav_delta > 0 ? 1 : -1);
                if (field < 0) field = 2;
                if (field > 2) field = 0;

                // wybór kanału – przejście do ustawień
                if (sw_enc == 2) {
                    ch_index   = field;   // 0..2
                    menu_state = 2;       // ustawienia kanału
                    field      = 0;       // MODE
                    editing    = 0;
                    time_part  = 0;
                    last_head[0] = last2[0] = last3[0] = '\0';
                }

                char head[20], ch1[16], ch2[16], ch3[16];
                strcpy(head, "TIMER");

                snprintf(ch1, sizeof(ch1), "CH1");
                snprintf(ch2, sizeof(ch2), "CH2");
                snprintf(ch3, sizeof(ch3), "CH3");

                if (strcmp(head, last_head) || strcmp(ch1, last0) ||
                    strcmp(ch2, last1)      || strcmp(ch3, last2) ||
                    rot_step || btn_nav_delta || sw_enc || btn_edge) {

                    lcd_base_clear_buffer();

                    // nagłówek
                    lcd_base_draw_text(5, 0, head);

                    // lista kanałów
                    int y0 = 10, y1 = 20, y2 = 30;

                    if (field == 0) lcd_base_draw_text(0, y0, ">");
                    if (field == 1) lcd_base_draw_text(0, y1, ">");
                    if (field == 2) lcd_base_draw_text(0, y2, ">");

                    lcd_base_draw_text(5, y0, ch1);
                    lcd_base_draw_text(5, y1, ch2);
                    lcd_base_draw_text(5, y2, ch3);

                    i2c_lcd12864_send_buffer(&lcd, 0);

                    strcpy(last_head, head);
                    strcpy(last0, ch1);
                    strcpy(last1, ch2);
                    strcpy(last2, ch3);
                }
            } else if (menu_state == 2) {

                // edycja <-> nawigacja
                if (sw_enc == 1 || btn_toggle) editing = !editing;

                // wskazanie aktualnego mode dla ch_index
                int *p_mode = NULL;
                switch (ch_index) {
                    case 0: p_mode = &mode_ch1; break;
                    case 1: p_mode = &mode_ch2; break;
                    case 2: p_mode = &mode_ch3; break;
                }

                // NAWIGACJA po polach: MODE, TIME ON, TIME OFF
                if (!editing) {
                    if (rot_step)      field += (rot_step > 0 ? 1 : -1);
                    if (btn_nav_delta) field += (btn_nav_delta > 0 ? 1 : -1);
                    if (field < 0) field = 2;
                    if (field > 2) field = 0;
                    // wyjście z edycji czasu (na wszelki wypadek)
                    //time_part = 0;
                } else {
                    // EDYCJA
                    if (field == 0) {
                        // MODE (ENABLE / DISABLE)
    if (editing && (rot_step || btn_step)) {
        if (p_mode) *p_mode = !(*p_mode); 
                        }
                    } else {
                        // TIME ON / TIME OFF
                        if (btn_step) {
                            // zmiana tego, co edytujemy: godzina / minuta
                            time_part ^= 1;
                        }
                        if (rot_step) {
                            int stepv = (rot_step > 0) ? 1 : -1;
                            if (field == 1) {
                                // TIME ON
                                if (time_part == 0) {
                                    hour_on[ch_index] =
                                        (hour_on[ch_index] + stepv + 24) % 24;
                                } else {
                                    min_on[ch_index] =
                                        (min_on[ch_index] + stepv + 60) % 60;
                                }
                            } else if (field == 2) {
                                // TIME OFF
                                if (time_part == 0) {
                                    hour_off[ch_index] =
                                        (hour_off[ch_index] + stepv + 24) % 24;
                                } else {
                                    min_off[ch_index] =
                                        (min_off[ch_index] + stepv + 60) % 60;
                                }
                            }
                        }
                    }
                }

                // budowa linii
                char head[20], l_mode[32], l_on[32], l_off[32];
                snprintf(head, sizeof(head), "CH%d TIMER", ch_index+1);

                const char *txt_mode = (p_mode && *p_mode) ? "ENABLE" : "DISABLE";
                snprintf(l_mode, sizeof(l_mode), "MODE: %s", txt_mode);

                // TIME ON
                if (field == 1 && editing && time_part == 0)
                    snprintf(l_on, sizeof(l_on), "TIME ON: [%02d]:%02d",
                             hour_on[ch_index], min_on[ch_index]);
                else if (field == 1 && editing && time_part == 1)
                    snprintf(l_on, sizeof(l_on), "TIME ON: %02d:[%02d]",
                             hour_on[ch_index], min_on[ch_index]);
                else
                    snprintf(l_on, sizeof(l_on), "TIME ON: %02d:%02d",
                             hour_on[ch_index], min_on[ch_index]);

                // TIME OFF
                if (field == 2 && editing && time_part == 0)
                    snprintf(l_off, sizeof(l_off), "TIME OFF: [%02d]:%02d",
                             hour_off[ch_index], min_off[ch_index]);
                else if (field == 2 && editing && time_part == 1)
                    snprintf(l_off, sizeof(l_off), "TIME OFF: %02d:[%02d]",
                             hour_off[ch_index], min_off[ch_index]);
                else
                    snprintf(l_off, sizeof(l_off), "TIME OFF:%02d:%02d",
                             hour_off[ch_index], min_off[ch_index]);

                if (strcmp(head, last_head) || strcmp(l_mode, last0) ||
                    strcmp(l_on,  last1)     || strcmp(l_off,  last2) ||
                    rot_step || btn_nav_delta || btn_step || btn_edge || sw_enc) {

                    lcd_base_clear_buffer();

                    lcd_base_draw_text(5,  0, head);
                    lcd_base_draw_text(5, 10, l_mode);
                    lcd_base_draw_text(5, 20, l_on);
                    lcd_base_draw_text(5, 30, l_off);

                    // kursor
                    int cursor_y = 10;
                    if (field == 0) cursor_y = 10;
                    else if (field == 1) cursor_y = 20;
                    else if (field == 2) cursor_y = 30;
                    lcd_base_draw_text(0, cursor_y, ">");

                    i2c_lcd12864_send_buffer(&lcd, 0);

                    strcpy(last_head, head);
                    strcpy(last0, l_mode);
                    strcpy(last1, l_on);
                    strcpy(last2, l_off);
                }
                
                
            } else if (menu_state == 10) {
				
				

    // Edycja <-> nawigacja (krótki klik/SELECT)
    if (sw_enc == 1 || btn_toggle) editing = !editing;

    // NAWIGACJA po polach: 0=SOIL VAL, 1=MODE, 2=CHANNEL, 3=TYPE OF DATA
    if (!editing) {
        if (rot_step)      field += (rot_step > 0 ? 1 : -1);
        if (btn_nav_delta) field += (btn_nav_delta > 0 ? 1 : -1);
        if (field < 0) field = 3;
        if (field > 3) field = 0;
    } else {
        // EDYCJA wybranego pola
        int stepv = 0;
        if (rot_step) stepv += (rot_step > 0 ? 1 : -1);
        if (btn_step) stepv += btn_step;

        if (stepv != 0) {
            switch (field) {
                case 0: // SOIL VAL [%]
                    watering_target += stepv;
                    if (watering_target < 0)   watering_target = 0;
                    if (watering_target > 100) watering_target = 100;
                    break;

                case 1: // MODE: ENABLE / DISABLE
                    // dowolne przekręcenie – przełącz
                    watering_mode = !watering_mode;
                    break;

                case 2: // CHANNEL: CH1 / CH2 / CH3
                    watering_channel =
                        (watering_channel + (stepv > 0 ? 1 : -1) + 3) % 3;
                    break;

                case 3: // TYPE OF DATA: AVG / MIN
                    watering_type = !watering_type;
                    break;
            }
        }
    }

    // budowa linii tekstowych
    char head[20], l_soil[32], l_mode[32], l_chan[32], l_type[32], l_wmode[32];
    strcpy(head, "WATERING");

    // SOIL VAL – wyróżnienie podczas edycji
    if (field == 0 && editing)
        snprintf(l_soil, sizeof(l_soil), "SOIL VAL: [%3d]%%", watering_target);
    else
        snprintf(l_soil, sizeof(l_soil), "SOIL VAL:  %3d%%",  watering_target);

    // MODE
    const char *txt_mode = watering_mode ? "ENABLE" : "DISABLE";
    snprintf(l_mode, sizeof(l_mode), "MODE:  %s", txt_mode);

    // CHANNEL
    const char *txt_ch = "CH1";
    if (watering_channel == 1)      txt_ch = "CH2";
    else if (watering_channel == 2) txt_ch = "CH3";
    snprintf(l_chan, sizeof(l_chan), "CHANNEL: %s", txt_ch);

    // TYPE OF DATA
    const char *txt_type = (watering_type == 0) ? "AVG" : "MIN";
    snprintf(l_type, sizeof(l_type), "TYPE OF DATA: %s", txt_type);

    // WATERING MODE – tylko informacja
    snprintf(l_wmode, sizeof(l_wmode), "WATERING MODE: SENS");

    if (strcmp(head,    last_head) ||
        strcmp(l_soil,  last0)     ||
        strcmp(l_mode,  last1)     ||
        strcmp(l_chan,  last2)     ||
        strcmp(l_type,  last3)     ||
        rot_step || btn_nav_delta || btn_step || btn_edge || sw_enc) {

        lcd_base_clear_buffer();

        lcd_base_draw_text(5,  0, head);
        lcd_base_draw_text(5, 10, l_soil);
        lcd_base_draw_text(5, 20, l_mode);
        lcd_base_draw_text(5, 30, l_chan);
        lcd_base_draw_text(5, 40, l_type);
        lcd_base_draw_text(5, 50, l_wmode);

        int cursor_y = 10;
        if      (field == 0) cursor_y = 10;
        else if (field == 1) cursor_y = 20;
        else if (field == 2) cursor_y = 30;
        else if (field == 3) cursor_y = 40;

        lcd_base_draw_text(0, cursor_y, ">");

        i2c_lcd12864_send_buffer(&lcd, 0);
		

        strcpy(last_head, head);
        strcpy(last0, l_soil);
        strcpy(last1, l_mode);
        strcpy(last2, l_chan);
        strcpy(last3, l_type);
    }
} else if (menu_state == 11) {

    // Edycja <-> nawigacja (krótki klik/SELECT)
    if (sw_enc == 1 || btn_toggle) editing = !editing;

    // Pola: 0=TEMPERATURE, 1=MODE, 2=CHANNEL, 3=TYPE OF DATA
    if (!editing) {
        if (rot_step)      field += (rot_step > 0 ? 1 : -1);
        if (btn_nav_delta) field += (btn_nav_delta > 0 ? 1 : -1);
        if (field < 0) field = 3;
        if (field > 3) field = 0;
    } else {
        // EDYCJA wybranego pola
        int stepv = 0;
        if (rot_step) stepv += (rot_step > 0 ? 1 : -1);
        if (btn_step) stepv += btn_step;

        if (stepv != 0) {
            switch (field) {

                case 0: // TEMPERATURE [°C] – zmiana co 0.5°C (możesz zmienić na 0.1)
                    heating_target += 0.5f * (float)stepv;
                    if (heating_target < -20.0f) heating_target = -20.0f;
                    if (heating_target >  60.0f) heating_target =  60.0f;
                    break;

                case 1: // MODE: ENABLE / DISABLE
                    heating_mode = !heating_mode;
                    break;

                case 2: // CHANNEL: CH1 / CH2 / CH3
                    heating_channel =
                        (heating_channel + (stepv > 0 ? 1 : -1) + 3) % 3;
                    break;

                case 3: // TYPE OF DATA (4 tryby)
                    heating_type =
                        (heating_type + (stepv > 0 ? 1 : -1) + 4) % 4;
                    break;
            }
        }
    }

    // budowa linii tekstowych
    char head[20], l_temp[32], l_mode[32], l_chan[32], l_type[32], l_hmode[32];
    strcpy(head, "HEATING");

    // TEMPERATURE
    if (field == 0 && editing)
        snprintf(l_temp, sizeof(l_temp), "TEMP: [%.1f]C", heating_target);
    else
        snprintf(l_temp, sizeof(l_temp), "TEMP:  %.1fC",  heating_target);

    // MODE
    const char *txt_mode = heating_mode ? "ENABLE" : "DISABLE";
    snprintf(l_mode, sizeof(l_mode), "MODE:  %s", txt_mode);

    // CHANNEL
    const char *txt_ch = "CH1";
    if (heating_channel == 1)      txt_ch = "CH2";
    else if (heating_channel == 2) txt_ch = "CH3";
    snprintf(l_chan, sizeof(l_chan), "CHANNEL: %s", txt_ch);

    // TYPE OF DATA
    const char *txt_type = "AVG_INTERNAL";
    if      (heating_type == 1) txt_type = "AVG_TOTAL";
    else if (heating_type == 2) txt_type = "MIN_INTERNAL";
    else if (heating_type == 3) txt_type = "MIN_EXTERNAL";
    snprintf(l_type, sizeof(l_type), "TYPE: %s", txt_type);

    // HEATING MODE – tylko informacja
    snprintf(l_hmode, sizeof(l_hmode), "HEATING MODE: SENS");

    if (strcmp(head,   last_head) ||
        strcmp(l_temp, last0)     ||
        strcmp(l_mode, last1)     ||
        strcmp(l_chan, last2)     ||
        strcmp(l_type, last3)     ||
        rot_step || btn_nav_delta || btn_step || btn_edge || sw_enc) {

        lcd_base_clear_buffer();

        lcd_base_draw_text(5,  0, head);
        lcd_base_draw_text(5, 10, l_temp);
        lcd_base_draw_text(5, 20, l_mode);
        lcd_base_draw_text(5, 30, l_chan);
        lcd_base_draw_text(5, 40, l_type);
        lcd_base_draw_text(5, 50, l_hmode);

        int cursor_y = 10;
        if      (field == 0) cursor_y = 10;
        else if (field == 1) cursor_y = 20;
        else if (field == 2) cursor_y = 30;
        else if (field == 3) cursor_y = 40;

        lcd_base_draw_text(0, cursor_y, ">");

        i2c_lcd12864_send_buffer(&lcd, 0);

        strcpy(last_head, head);
        strcpy(last0, l_temp);
        strcpy(last1, l_mode);
        strcpy(last2, l_chan);
        strcpy(last3, l_type);
    }
}else if (menu_state == 12) {

    // Edycja <-> nawigacja
    if (sw_enc == 1 || btn_toggle) editing = !editing;

    // Pola: 0=TEMP, 1=HUM, 2=MODE, 3=CHANNEL, 4=TYPE
    if (!editing) {
        if (rot_step)      field += (rot_step > 0 ? 1 : -1);
        if (btn_nav_delta) field += (btn_nav_delta > 0 ? 1 : -1);
        if (field < 0) field = 4;
        if (field > 4) field = 0;
    } else {
        int stepv = 0;
        if (rot_step) stepv += (rot_step > 0 ? 1 : -1);
        if (btn_step) stepv += btn_step;

        if (stepv != 0) {
            switch (field) {
                case 0: // TEMPERATURE
                    vent_temp_thr += 0.5f * (float)stepv;
                    if (vent_temp_thr < 0.0f)  vent_temp_thr = 0.0f;
                    if (vent_temp_thr > 60.0f) vent_temp_thr = 60.0f;
                    break;

                case 1: // HUMIDITY
                    vent_hum_thr += 0.5f * (float)stepv;
                    if (vent_hum_thr < 0.0f)   vent_hum_thr = 0.0f;
                    if (vent_hum_thr > 100.0f) vent_hum_thr = 100.0f;
                    break;

                case 2: // MODE
                    vent_mode = !vent_mode;
                    break;

                case 3: // CHANNEL
                    vent_channel = (vent_channel + (stepv > 0 ? 1 : -1) + 3) % 3;
                    break;

                case 4: // TYPE
                    vent_type = (vent_type + (stepv > 0 ? 1 : -1) + 6) % 6;
                    break;
            }
        }
    }

    // Teksty
    char head[20], l_temp[32], l_hum[32], l_mode[32], l_chan[32], l_type[32];
    strcpy(head, "VENTILATION");

    if (field == 0 && editing)
        snprintf(l_temp, sizeof(l_temp), "TEMP: [%05.1f]C", vent_temp_thr);
    else
        snprintf(l_temp, sizeof(l_temp), "TEMP:  %05.1fC",  vent_temp_thr);

    if (field == 1 && editing)
        snprintf(l_hum, sizeof(l_hum), "HUM:  [%05.1f]%%", vent_hum_thr);
    else
        snprintf(l_hum, sizeof(l_hum), "HUM:   %05.1f%%",  vent_hum_thr);

    snprintf(l_mode, sizeof(l_mode), "MODE:  %s", vent_mode ? "ENABLE" : "DISABLE");

    const char *txt_ch = (vent_channel == 0) ? "CH1" : (vent_channel == 1) ? "CH2" : "CH3";
    snprintf(l_chan, sizeof(l_chan), "CHANNEL: %s", txt_ch);

    const char *txt_type =
        (vent_type == 0) ? "AVG_TEMP" :
        (vent_type == 1) ? "AVG_HUM"  :
        (vent_type == 2) ? "AVG_TOTAL":
        (vent_type == 3) ? "MAX_TEMP" :
        (vent_type == 4) ? "MAX_HUM"  :
                           "MAX_TOTAL";
    snprintf(l_type, sizeof(l_type), "TYPE: %s", txt_type);

    if (strcmp(head,   last_head) ||
        strcmp(l_temp, last0)     ||
        strcmp(l_hum,  last1)     ||
        strcmp(l_mode, last2)     ||
        strcmp(l_chan, last3)     ||
        rot_step || btn_nav_delta || btn_step || btn_edge || sw_enc) {

        lcd_base_clear_buffer();

        lcd_base_draw_text(5,  0, head);
        lcd_base_draw_text(5, 10, l_temp);
        lcd_base_draw_text(5, 20, l_hum);
        lcd_base_draw_text(5, 30, l_mode);
        lcd_base_draw_text(5, 40, l_chan);
        lcd_base_draw_text(5, 50, l_type);

        int cursor_y = 10;
        if      (field == 0) cursor_y = 10;
        else if (field == 1) cursor_y = 20;
        else if (field == 2) cursor_y = 30;
        else if (field == 3) cursor_y = 40;
        else if (field == 4) cursor_y = 50;

        lcd_base_draw_text(0, cursor_y, ">");

        i2c_lcd12864_send_buffer(&lcd, 0);

        strcpy(last_head, head);
        strcpy(last0, l_temp);
        strcpy(last1, l_hum);
        strcpy(last2, l_mode);
        strcpy(last3, l_chan);
    }
}


                    
            
        }
    }

    // ─────────────────────────────────────
    //  SSR – 3 kanały z MODE ENABLE/DISABLE
    // ─────────────────────────────────────
if (min != last_min_fired) {

    if (mode_ch1) {  // ENABLE
        if (hour == hour_on[0]  && min == min_on[0])  { SSR1(1); }
        if (hour == hour_off[0] && min == min_off[0]) { SSR1(0); }
    } else {
        // DISABLE – zawsze OFF
        SSR1(0);
    }

    if (mode_ch2) {
        if (hour == hour_on[1]  && min == min_on[1])  { SSR2(1); }
        if (hour == hour_off[1] && min == min_off[1]) { SSR2(0); }
    } else {
        SSR2(0);
    }

    if (mode_ch3) {
        if (hour == hour_on[2]  && min == min_on[2])  { SSR3(1); }
        if (hour == hour_off[2] && min == min_off[2]) { SSR3(0); }
    } else {
        SSR3(0);
    }

    last_min_fired = min;
}
    // ─────────────────────────────────────
    //  WATERING – sterowanie pompą na podstawie S1,S2,S3
    // ─────────────────────────────────────
    if (watering_mode) {
        // wybór metryki: AVG lub MIN
        float metric;
        if (watering_type == 0) {
            // AVG
            metric = (S1 + S2 + S3) / 3.0f;
        } else {
            // MIN
            metric = S1;
            if (S2 < metric) metric = S2;
            if (S3 < metric) metric = S3;
        }

        // poniżej targetu – włącz pompę, powyżej/na poziomie – wyłącz
        int ch = watering_channel;
        if (metric < (float)watering_target) {
            switch (ch) {
                case 0: SSR1(1); break;
                case 1: SSR2(1); break;
                case 2: SSR3(1); break;
            }
        } else {
            switch (ch) {
                case 0: SSR1(0); break;
                case 1: SSR2(0); break;
                case 2: SSR3(0); break;
            }
        }
    }
    
        switch (heating_type) {
        case 0: // AVG_INTERNAL
            metric = (t1 + t2) * 0.5f;
            break;
        case 1: // AVG_TOTAL
            metric = (t0 + t1 + t2) / 3.0f;
            break;
        case 2: // MIN_INTERNAL
            metric = (t1 < t2) ? t1 : t2;
            break;
        case 3: // MIN_EXTERNAL
        default:
            metric = t0;
            break;
    }

    // logika: jeśli DISABLE => zawsze OFF
    if (!heating_mode) {
        heating_out = 0;
    } else {
        // prosta histereza:
        // - włącz gdy metric < target
        // - wyłącz gdy metric >= target + hyst
        if (!heating_out) {
            if (metric < heating_target) heating_out = 1;
        } else {
            if (metric >= (heating_target + heating_hyst)) heating_out = 0;
        }
    }

    // wyjście na wybrany kanał
    if (heating_channel == 0) {
        SSR1(heating_out);
    } else if (heating_channel == 1) {
        SSR2(heating_out);
    } else {
        SSR3(heating_out); // domyślnie CH3
    }
    // ───────── VENTILATION – sterowanie (na bazie czujników) ─────────



    if (!vent_mode) {
        vent_is_on = 0;
        // DISABLE -> wymuszenie OFF na wybranym kanale
        if      (vent_channel == 0) SSR1(0);
        else if (vent_channel == 1) SSR2(0);
        else                        SSR3(0);
    } else {
        // ENABLE -> decyzja wg typu
        switch (vent_type) {
            case 0: // AVG_TEMP
                want_on  = (t_avg > vent_temp_thr);
                want_off = (t_avg < (vent_temp_thr - VENT_HYST_T));
                break;
            case 1: // AVG_HUM
                want_on  = (h_avg > vent_hum_thr);
                want_off = (h_avg < (vent_hum_thr - VENT_HYST_H));
                break;
            case 2: // AVG_TOTAL
                want_on  = (t_avg > vent_temp_thr) || (h_avg > vent_hum_thr);
                want_off = (t_avg < (vent_temp_thr - VENT_HYST_T)) &&
                           (h_avg < (vent_hum_thr  - VENT_HYST_H));
                break;
            case 3: // MAX_TEMP
                want_on  = (t_max > vent_temp_thr);
                want_off = (t_max < (vent_temp_thr - VENT_HYST_T));
                break;
            case 4: // MAX_HUM
                want_on  = (h_max > vent_hum_thr);
                want_off = (h_max < (vent_hum_thr - VENT_HYST_H));
                break;
            case 5: // MAX_TOTAL
            default:
                want_on  = (t_max > vent_temp_thr) || (h_max > vent_hum_thr);
                want_off = (t_max < (vent_temp_thr - VENT_HYST_T)) &&
                           (h_max < (vent_hum_thr  - VENT_HYST_H));
                break;
        }

        if (!vent_is_on && want_on)  vent_is_on = 1;
        if ( vent_is_on && want_off) vent_is_on = 0;

        if      (vent_channel == 0) SSR1(vent_is_on);
        else if (vent_channel == 1) SSR2(vent_is_on);
        else                        SSR3(vent_is_on);
    }


    
    
    
	
    vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(100)); 
}

}


void Send_To_Thingspeak(void *arg)
{
    TickType_t xLastWakeTime = xTaskGetTickCount();

    while (1) {
        if (g_valid) {
            ESP_LOGI(TAG,
                     "Send to TS: "
                     "T1=%.2f H1=%.2f  |  "
                     "T2=%.2f H2=%.2f  |  "
                     "T3=%.2f H3=%.2f",
                     g_t[0], g_h[0],
                     g_t[1], g_h[1],
                     g_t[2], g_h[2]);

            esp_err_t ts_ret = ts_send_six_fields_float(
                g_t[0], g_h[0],
                g_t[1], g_h[1],
                g_t[2], g_h[2]);
                
            esp_err_t ts_ret2 = ts_send_4_fields_float(S1, S2, S3,L);    
                
                
            if (ts_ret && ts_ret2 != ESP_OK) {
                ESP_LOGE(TAG, "ThingSpeak send error: %s",
                         esp_err_to_name(ts_ret));
            }
        } else {
            ESP_LOGW(TAG,
                     "TS: brak jeszcze kompletnych danych z czujnikow – czekam");
        }

        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(15000)); // 15 s
    }
}


void app_main(void)
{
    xTaskCreate(main_task,           "MAIN_TASK",   8192, NULL, 3, NULL);
    xTaskCreate(sensors_task,        "SENSORS",     4096, NULL, 2, NULL);
    xTaskCreate(Send_To_Thingspeak,  "THINGSPEAK",  4096, NULL, 1, NULL);
}
