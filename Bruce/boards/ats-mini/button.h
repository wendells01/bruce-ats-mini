#pragma once
#include <stdint.h>

// Debounce the knob and emit exactly one event per press.
class AtsMiniButton {
public:
    enum Event { None, Pressed, Select, Back };
    Event update(bool down, uint32_t now) {
        if (down != raw) { raw = down; changed = now; }
        if (raw != stable && uint32_t(now - changed) >= 30) {
            stable = raw;
            if (stable) { started = now; fired = false; return Pressed; }
            if (!fired) return Select;
        }
        if (stable && !fired && uint32_t(now - started) >= 1000) {
            fired = true;
            return Back;
        }
        return None;
    }
private:
    bool raw = false, stable = false, fired = false;
    uint32_t changed = 0, started = 0;
};
