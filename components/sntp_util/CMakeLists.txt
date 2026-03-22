idf_component_register(
    SRCS         "sntp_util.c"
    INCLUDE_DIRS "include"
    REQUIRES     esp_netif esp_event esp_wifi lwip freertos
)
