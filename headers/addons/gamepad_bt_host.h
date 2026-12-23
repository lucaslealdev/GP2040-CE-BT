#ifndef _GamepadBTHost_H
#define _GamepadBTHost_H

#include "gpaddon.h"

#define GamepadBTHostName "GamepadBTHost"

// Feeds a Bluetooth controller into the gamepad, next to any wired buttons.
class GamepadBTHostAddon : public GPAddon {
public:
    virtual bool available();
    virtual void setup();
    virtual void process();
    virtual void preprocess();
    virtual void postprocess(bool sent) {}
    virtual void reinit() {}
    virtual std::string name() { return GamepadBTHostName; }
private:
    uint32_t modeComboSince = 0;
    bool modeComboDone = false;
};

#endif
