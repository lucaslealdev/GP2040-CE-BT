// Bluetooth controller input through Bluepad32. SPDX-License-Identifier: MIT

#include "bluetooth/bt_gamepad_host.h"

#include <string.h>

#include <btstack_run_loop.h>
#include <pico/critical_section.h>
#include <pico/cyw43_arch.h>
#include <uni.h>

#include "sdkconfig.h"

#define OUTPUT_PERIOD_MS 20
#define RUMBLE_DURATION_MS 2000
#define RUMBLE_REFRESH_MS 1500

// GP2040-CE button masks. GamepadState.h is C++ only.
enum {
    GP_UP = 1u << 0, GP_DOWN = 1u << 1, GP_LEFT = 1u << 2, GP_RIGHT = 1u << 3,
    GP_B1 = 1u << 0, GP_B2 = 1u << 1, GP_B3 = 1u << 2, GP_B4 = 1u << 3,
    GP_L1 = 1u << 4, GP_R1 = 1u << 5, GP_L2 = 1u << 6, GP_R2 = 1u << 7,
    GP_S1 = 1u << 8, GP_S2 = 1u << 9, GP_L3 = 1u << 10, GP_R3 = 1u << 11,
    GP_A1 = 1u << 12, GP_A2 = 1u << 13,
};

static const bt_gamepad_state_t NEUTRAL = {.lx = 0x7FFF, .ly = 0x7FFF, .rx = 0x7FFF, .ry = 0x7FFF};

static critical_section_t lock;
static volatile bool lock_ready;
static bt_gamepad_state_t shared_state;
static bt_gamepad_output_t shared_output;

// Everything below is only touched from the Bluetooth context.
static uni_hid_device_t* active;
static btstack_timer_source_t output_timer;
static bt_gamepad_output_t sent_output;
static uint32_t rumble_sent_ms;

static void publish(const bt_gamepad_state_t* state) {
    critical_section_enter_blocking(&lock);
    shared_state = *state;
    critical_section_exit(&lock);
}

static uint16_t stick(int32_t v) {
    // Bluepad32 sends 8-bit sticks as (raw - 127) * 4, so -508..512.
    v = (v + 508) * 65535 / 1020;
    return v < 0 ? 0 : v > 65535 ? 65535 : (uint16_t)v;
}

static uint8_t trigger(int32_t v) {
    v >>= 2;
    return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v;
}

static int16_t clamp16(float v) {
    return v > 32767.f ? 32767 : v < -32768.f ? -32768 : (int16_t)v;
}

static void on_controller_data(uni_hid_device_t* d, uni_controller_t* ctl) {
    if (d != active || ctl->klass != UNI_CONTROLLER_CLASS_GAMEPAD)
        return;

    const uni_gamepad_t* gp = &ctl->gamepad;
    bt_gamepad_state_t s = {.connected = true};

    if (gp->dpad & DPAD_UP) s.dpad |= GP_UP;
    if (gp->dpad & DPAD_DOWN) s.dpad |= GP_DOWN;
    if (gp->dpad & DPAD_LEFT) s.dpad |= GP_LEFT;
    if (gp->dpad & DPAD_RIGHT) s.dpad |= GP_RIGHT;

    // Bluepad32 A, B, X, Y, L1, R1, L2, R2 are bits 0..7, same order as B1..R2.
    s.buttons = gp->buttons & 0xFF;
    if (gp->buttons & BUTTON_THUMB_L) s.buttons |= GP_L3;
    if (gp->buttons & BUTTON_THUMB_R) s.buttons |= GP_R3;
    if (gp->misc_buttons & MISC_BUTTON_SELECT) s.buttons |= GP_S1;
    if (gp->misc_buttons & MISC_BUTTON_START) s.buttons |= GP_S2;
    if (gp->misc_buttons & MISC_BUTTON_SYSTEM) s.buttons |= GP_A1;
    if (gp->misc_buttons & MISC_BUTTON_CAPTURE) s.buttons |= GP_A2;

    s.lx = stick(gp->axis_x);
    s.ly = stick(gp->axis_y);
    s.rx = stick(gp->axis_rx);
    s.ry = stick(gp->axis_ry);
    s.lt = trigger(gp->brake);
    s.rt = trigger(gp->throttle);
    // Controllers with digital-only triggers
    if (s.lt == 0 && (s.buttons & GP_L2)) s.lt = 0xFF;
    if (s.rt == 0 && (s.buttons & GP_R2)) s.rt = 0xFF;

    for (int i = 0; i < 3; i++) {
        s.gyro[i] = clamp16(gp->gyro[i] * (16.384f / UNI_DEG_TO_RAD));
        s.accel[i] = clamp16(gp->accel[i] * (8192.f / UNI_STANDARD_GRAVITY));
        if (gp->accel[i] != 0.f) s.has_motion = true;
    }

    publish(&s);
}

static void output_timer_cb(btstack_timer_source_t* ts) {
    if (active) {
        bt_gamepad_output_t want;
        critical_section_enter_blocking(&lock);
        want = shared_output;
        critical_section_exit(&lock);

        const uint32_t now = btstack_run_loop_get_time_ms();
        const bool rumbling = want.rumble_strong || want.rumble_weak;
        const bool rumble_changed =
            want.rumble_strong != sent_output.rumble_strong || want.rumble_weak != sent_output.rumble_weak;

        // Only send on change: every output report takes airtime from input.
        if (active->report_parser.play_dual_rumble &&
            (rumble_changed || (rumbling && now - rumble_sent_ms > RUMBLE_REFRESH_MS))) {
            active->report_parser.play_dual_rumble(active, 0, rumbling ? RUMBLE_DURATION_MS : 0, want.rumble_weak,
                                                   want.rumble_strong);
            sent_output.rumble_strong = want.rumble_strong;
            sent_output.rumble_weak = want.rumble_weak;
            rumble_sent_ms = now;
        } else if (active->report_parser.set_lightbar_color &&
                   (want.red != sent_output.red || want.green != sent_output.green || want.blue != sent_output.blue)) {
            active->report_parser.set_lightbar_color(active, want.red, want.green, want.blue);
            sent_output.red = want.red;
            sent_output.green = want.green;
            sent_output.blue = want.blue;
        }
    }
    btstack_run_loop_set_timer(ts, OUTPUT_PERIOD_MS);
    btstack_run_loop_add_timer(ts);
}

static void on_init(int argc, const char** argv) {
    (void)argc;
    (void)argv;
}

static void on_init_complete(void) {
    // Pairing keys are kept, so a known controller reconnects with its PS button.
    uni_bt_start_scanning_and_autoconnect_unsafe();
    btstack_run_loop_set_timer_handler(&output_timer, output_timer_cb);
    btstack_run_loop_set_timer(&output_timer, OUTPUT_PERIOD_MS);
    btstack_run_loop_add_timer(&output_timer);
}

static uni_error_t on_device_discovered(bd_addr_t addr, const char* name, uint16_t cod, uint8_t rssi) {
    (void)addr;
    (void)name;
    (void)cod;
    (void)rssi;
    return active ? UNI_ERROR_IGNORE_DEVICE : UNI_ERROR_SUCCESS;
}

static void on_device_connected(uni_hid_device_t* d) {
    (void)d;
}

static uni_error_t on_device_ready(uni_hid_device_t* d) {
    if (active && active != d)
        return UNI_ERROR_NO_SLOTS;
    active = d;
    memset(&sent_output, 0, sizeof(sent_output));
    // Scanning shares the radio with the controller: stop it while playing.
    uni_bt_stop_scanning_unsafe();
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 1);
    return UNI_ERROR_SUCCESS;
}

static void on_device_disconnected(uni_hid_device_t* d) {
    if (d != active)
        return;
    active = NULL;
    publish(&NEUTRAL);  // never leave a button stuck
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, 0);
    uni_bt_start_scanning_and_autoconnect_unsafe();
}

static const uni_property_t* get_property(uni_property_idx_t idx) {
    (void)idx;
    return NULL;
}

static void on_oob_event(uni_platform_oob_event_t event, void* data) {
    (void)event;
    (void)data;
}

static struct uni_platform platform = {
    .name = "GP2040-CE",
    .init = on_init,
    .on_init_complete = on_init_complete,
    .on_device_discovered = on_device_discovered,
    .on_device_connected = on_device_connected,
    .on_device_disconnected = on_device_disconnected,
    .on_device_ready = on_device_ready,
    .on_oob_event = on_oob_event,
    .on_controller_data = on_controller_data,
    .get_property = get_property,
};

bool bt_gamepad_host_init(void) {
    critical_section_init(&lock);
    shared_state = NEUTRAL;
    __dmb();
    lock_ready = true;

    if (cyw43_arch_init() != 0)
        return false;

    cyw43_arch_lwip_begin();  // hold off the background IRQ during setup
    uni_platform_set_custom(&platform);
    uni_init(0, NULL);
    cyw43_arch_lwip_end();
    return true;
}

void bt_gamepad_host_get_state(bt_gamepad_state_t* out) {
    if (!lock_ready) {
        *out = NEUTRAL;
        return;
    }
    critical_section_enter_blocking(&lock);
    *out = shared_state;
    critical_section_exit(&lock);
}

void bt_gamepad_host_set_output(const bt_gamepad_output_t* output) {
    if (!lock_ready)
        return;
    critical_section_enter_blocking(&lock);
    shared_output = *output;
    critical_section_exit(&lock);
}
