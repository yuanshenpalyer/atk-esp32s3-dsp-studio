idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES bsp dsp_engine ui_gfx wav_storage web_studio nvs_flash json esp_timer
)
