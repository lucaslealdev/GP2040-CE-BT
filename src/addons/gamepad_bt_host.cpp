#include "addons/gamepad_bt_host.h"

#include "bluetooth/bt_gamepad_host.h"
#include "drivermanager.h"
#include "eventmanager.h"
#include "GPRestartEvent.h"
#include "GPStorageSaveEvent.h"
#include "gamepad.h"
#include "helper.h"
#include "storagemanager.h"

bool GamepadBTHostAddon::available() {
    return true; // only compiled for boards with a radio
}

void GamepadBTHostAddon::setup() {
    // The console's rumble is only stored for actuators marked as enabled.
    Gamepad * processed = Storage::getInstance().GetProcessedGamepad();
    processed->auxState.haptics.leftActuator.enabled = true;
    processed->auxState.haptics.rightActuator.enabled = true;
    processed->auxState.sensors.statusLight.enabled = true;
}

void GamepadBTHostAddon::preprocess() {
    bt_gamepad_state_t bt;
    bt_gamepad_host_get_state(&bt);

    Gamepad * gamepad = Storage::getInstance().GetGamepad();
    if (bt.connected) {
        gamepad->hasAnalogTriggers   = true;
        gamepad->hasLeftAnalogStick  = true;
        gamepad->hasRightAnalogStick = true;
        gamepad->state.dpad         |= bt.dpad;
        gamepad->state.dpadOriginal |= bt.dpad;
        gamepad->state.buttons      |= bt.buttons;
        gamepad->state.lx = bt.lx;
        gamepad->state.ly = bt.ly;
        gamepad->state.rx = bt.rx;
        gamepad->state.ry = bt.ry;
        gamepad->state.lt = bt.lt;
        gamepad->state.rt = bt.rt;
    }

    if (bt.has_motion) {
        auto & gyro = gamepad->auxState.sensors.gyroscope;
        auto & accel = gamepad->auxState.sensors.accelerometer;
        gyro.enabled = accel.enabled = true;
        gyro.active = accel.active = true;
        gyro.x = bt.gyro[0];   gyro.y = bt.gyro[1];   gyro.z = bt.gyro[2];
        accel.x = bt.accel[0]; accel.y = bt.accel[1]; accel.z = bt.accel[2];
    }

    const GamepadAuxState & aux = Storage::getInstance().GetProcessedGamepad()->auxState;
    bt_gamepad_output_t output = {
        .rumble_strong = (uint8_t)aux.haptics.leftActuator.intensity,
        .rumble_weak = (uint8_t)aux.haptics.rightActuator.intensity,
        .red = aux.sensors.statusLight.color.red,
        .green = aux.sensors.statusLight.color.green,
        .blue = aux.sensors.statusLight.color.blue,
    };
    // Until the console picks a color, show the input mode on the light bar.
    if (!aux.sensors.statusLight.active) {
        switch (DriverManager::getInstance().getInputMode()) {
            case INPUT_MODE_PS4:    output.red = output.green = output.blue = 0x30; break; // white
            case INPUT_MODE_PS3:    output.red = output.blue = 0x40; break;                 // purple
            case INPUT_MODE_XINPUT: output.green = 0x40; break;                             // green
            case INPUT_MODE_SWITCH: output.red = 0x40; break;                               // red
            default:                output.red = output.green = 0x40; break;                // yellow
        }
    }
    bt_gamepad_host_set_output(&output);
}

// A Bluetooth controller connects long after the boot-time mode buttons are read,
// so offer the same choice while running: Share + Options + face button, held.
void GamepadBTHostAddon::process() {
    static constexpr uint32_t HOLD_MS = 3000;
    bt_gamepad_state_t bt;
    bt_gamepad_host_get_state(&bt);

    GamepadOptions & options = Storage::getInstance().getGamepadOptions();
    int32_t mode = -1;
    if (bt.connected && bt.dpad == 0) {
        switch (bt.buttons) {
            case GAMEPAD_MASK_S1 | GAMEPAD_MASK_S2 | GAMEPAD_MASK_B1: mode = options.inputModeB1; break;
            case GAMEPAD_MASK_S1 | GAMEPAD_MASK_S2 | GAMEPAD_MASK_B2: mode = options.inputModeB2; break;
            case GAMEPAD_MASK_S1 | GAMEPAD_MASK_S2 | GAMEPAD_MASK_B3: mode = options.inputModeB3; break;
            case GAMEPAD_MASK_S1 | GAMEPAD_MASK_S2 | GAMEPAD_MASK_B4: mode = options.inputModeB4; break;
        }
    }

    const ForcedSetupMode lockMode = Storage::getInstance().getForcedSetupOptions().mode;
    if (mode < 0 || lockMode == FORCED_SETUP_MODE_LOCK_MODE_SWITCH || lockMode == FORCED_SETUP_MODE_LOCK_BOTH) {
        modeComboSince = 0;
        modeComboDone = false;
        return;
    }
    if (modeComboSince == 0) {
        modeComboSince = getMillis() | 1;
    } else if (!modeComboDone && getMillis() - modeComboSince >= HOLD_MS) {
        modeComboDone = true;
        options.inputMode = static_cast<InputMode>(mode);
        EventManager::getInstance().triggerEvent(new GPStorageSaveEvent(true));
        EventManager::getInstance().triggerEvent(new GPRestartEvent(System::BootMode::GAMEPAD));
    }
}
