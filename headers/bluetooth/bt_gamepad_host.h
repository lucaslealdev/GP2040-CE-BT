// Bluetooth controller input through Bluepad32. SPDX-License-Identifier: MIT
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Controller state, already in GP2040-CE units (see GamepadState.h).
typedef struct {
    bool connected;
    bool has_motion;
    uint8_t dpad;
    uint32_t buttons;
    uint16_t lx, ly, rx, ry;
    uint8_t lt, rt;
    int16_t gyro[3];   // DualShock 4 raw units
    int16_t accel[3];  // DualShock 4 raw units
} bt_gamepad_state_t;

// What the console asks the controller to do.
typedef struct {
    uint8_t rumble_strong;
    uint8_t rumble_weak;
    uint8_t red, green, blue;
} bt_gamepad_output_t;

// Start the radio. Must be called on the core that should run Bluetooth.
bool bt_gamepad_host_init(void);

// Safe to call from either core.
void bt_gamepad_host_get_state(bt_gamepad_state_t* out);
void bt_gamepad_host_set_output(const bt_gamepad_output_t* output);

#ifdef __cplusplus
}
#endif
