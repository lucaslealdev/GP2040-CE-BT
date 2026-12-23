// Web configuration over Wi-Fi. SPDX-License-Identifier: MIT
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WIFI_CONFIG_MIN_PIN_LENGTH 6

typedef enum {
    WIFI_CONFIG_STATE_OFF,         // not configured, or the radio did not start
    WIFI_CONFIG_STATE_CONNECTING,  // joining, or waiting for an address
    WIFI_CONFIG_STATE_CONNECTED,   // has an address
    WIFI_CONFIG_STATE_ERROR,       // see error; stops after repeated AUTH and after SUBNET
} wifi_config_state_t;

typedef enum {
    WIFI_CONFIG_ERROR_NONE,
    WIFI_CONFIG_ERROR_RADIO,      // the radio did not start
    WIFI_CONFIG_ERROR_AUTH,       // wrong password
    WIFI_CONFIG_ERROR_NOT_FOUND,  // network not in range
    WIFI_CONFIG_ERROR_FAILED,     // could not join for another reason
    WIFI_CONFIG_ERROR_LOST,       // was connected and lost the network
    WIFI_CONFIG_ERROR_SUBNET,     // the network overlaps the USB one, 192.168.7.0/24
} wifi_config_error_t;

typedef struct {
    wifi_config_state_t state;
    wifi_config_error_t error;
    uint8_t ip[4];  // all zero without an address
    uint8_t mac[6];
    int32_t rssi;  // 0 when not connected
} wifi_config_status_t;

// Everything here runs in the Core0 loop, like the rest of lwIP, unless noted.

// Start the radio. Blocks while its firmware loads, so call it before USB starts.
bool wifi_config_init(void);

// Join the network. Call after rndis_init(). hostname is not copied.
void wifi_config_start(const char* ssid, const char* password, const char* hostname);

void wifi_config_task(void);
void wifi_config_get_status(wifi_config_status_t* out);

// Address in network byte order, 0 without one. Safe to call from either core.
uint32_t wifi_config_get_ip(void);

// Return to gamepad mode when nobody uses the web interface.
void wifi_config_note_activity(void);
void wifi_config_disable_idle_timeout(void);  // until the next boot
bool wifi_config_idle_timeout_reached(void);  // true once

#ifdef __cplusplus
}
#endif
