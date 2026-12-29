#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "dsp_engine.h"
#include "ui_gfx.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WEB_AP_SSID     "ATK-DSP-Studio"
#define WEB_AP_PASS     "12345678"
#define WEB_AP_IP       "192.168.4.1"

/* Callback invoked when PC web console or Python client sends a control command */
typedef void (*web_ctrl_cb_t)(const char *json_cmd, void *user_ctx);

esp_err_t web_studio_init(web_ctrl_cb_t ctrl_cb, void *user_ctx);
void      web_studio_broadcast_telemetry(const dsp_params_t *params,
                                         const dsp_telemetry_t *telem,
                                         const ui_sys_status_t *sys);
int       web_studio_client_count(void);
bool      web_studio_is_ready(void);

#ifdef __cplusplus
}
#endif
