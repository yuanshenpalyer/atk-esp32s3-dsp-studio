idf_component_register(
    SRCS "src/web_studio.c"
    INCLUDE_DIRS "include"
    EMBED_TXTFILES "src/index.html"
    REQUIRES esp_http_server esp_wifi esp_netif esp_event dsp_engine ui_gfx wav_storage bsp
)
