#pragma once
// Host stub: BLE connection-parameter request (no-op)
#include <stdint.h>
#include <string.h>
#ifndef ESP_OK
typedef int esp_err_t;
#define ESP_OK 0
#endif
typedef struct { uint8_t bda[6]; uint16_t min_int, max_int, latency, timeout; } esp_ble_conn_update_params_t;
static inline esp_err_t esp_ble_gap_update_conn_params(esp_ble_conn_update_params_t*){ return ESP_OK; }
typedef enum { ESP_GAP_BLE_UPDATE_CONN_PARAMS_EVT=20 } esp_gap_ble_cb_event_t;
typedef union { struct { int status; uint16_t min_int, max_int, latency, conn_int, timeout; } update_conn_params; } esp_ble_gap_cb_param_t;

typedef int esp_ble_addr_type_t;
