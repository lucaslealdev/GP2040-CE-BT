// Bluepad32 configuration for GP2040-CE
#pragma once
#define CONFIG_BLUEPAD32_MAX_DEVICES 2
#define CONFIG_BLUEPAD32_MAX_ALLOWLIST 1
#define CONFIG_BLUEPAD32_GAP_SECURITY 1
#define CONFIG_BLUEPAD32_ENABLE_BLE_BY_DEFAULT 1
#define CONFIG_BLUEPAD32_PLATFORM_CUSTOM
#define CONFIG_TARGET_PICO_W
#define CONFIG_BLUEPAD32_LOG_LEVEL 0
// The BLE configuration service advertises on the same radio the controller
// uses. It is not needed here and costs connection stability.
#define CONFIG_BLUEPAD32_BLE_SERVICE_ENABLED 0
