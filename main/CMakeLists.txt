idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES
        app_config
        app_handlers
        I2C_LCD12864
        lcdBase
        u8x8_font
        esp_http_client
        encoder
        ssr
        sntp_util
        buttons
        bh1750
        thingspeak
        DHT22
        soil_moisture_sensor
        
    PRIV_REQUIRES
        nvs_flash
        esp_netif
        esp_event
        esp_wifi
        lwip
        driver      
)
