#include "ConfigScreen.h"
#include "version.h"
#if GP2040_WIFI_CONFIG
#include "wifi/wifi_config.h"
#endif

void ConfigScreen::init() {
    version = "GP2040-CE : ";
    version += GP2040VERSION;
    getRenderer()->clearScreen();
}

void ConfigScreen::shutdown() {
    clearElements();
}

int8_t ConfigScreen::update() {
    uint16_t buttonState = getGamepad()->state.buttons;
    if (prevButtonState && !buttonState) {
        switch (prevButtonState) {
            case (GAMEPAD_MASK_B1):
                prevButtonState = 0;
                return DisplayMode::BUTTONS;
            case (GAMEPAD_MASK_B2):
                prevButtonState = 0;
                return DisplayMode::SPLASH;
            case (GAMEPAD_MASK_R2):
                prevButtonState = 0;
                return DisplayMode::PIN_VIEWER;
            case (GAMEPAD_MASK_L2):
                prevButtonState = 0;
                return DisplayMode::STATS;
            default:
                break;
        }
    }
    prevButtonState = buttonState;
    return -1;
}

void ConfigScreen::drawScreen() {
    getRenderer()->drawText(2, 0, "[Web Config Mode]");
    getRenderer()->drawText(0, 1, version);
    getRenderer()->drawText(0, 2, "[http://192.168.7.1]");
#if GP2040_WIFI_CONFIG
    const uint32_t ip = wifi_config_get_ip(); // network byte order
    if (ip != 0) {
        const uint8_t* octets = reinterpret_cast<const uint8_t*>(&ip);
        getRenderer()->drawText(0, 3, "WiFi " + std::to_string(octets[0]) + "." + std::to_string(octets[1]) + "." +
            std::to_string(octets[2]) + "." + std::to_string(octets[3]));
    } else
#endif
    getRenderer()->drawText(0, 3, "Preview:");
    getRenderer()->drawText(0, 4, " B1 > Button");
    getRenderer()->drawText(0, 5, " B2 > Splash");
    getRenderer()->drawText(0, 6, " R2 > GPIO Pin Viewer");
    getRenderer()->drawText(0, 7, " L2 > Stats");
}