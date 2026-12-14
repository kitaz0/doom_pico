#pragma once
#include <cstdint>
extern "C" {
#include "doomkeys.h"
}
namespace DoomBoard {
class ButtonInput {
    uint8_t candidate = 0, stable = 0;
    uint64_t changedAt = 0;
    bool previousMenu = false, waitForRelease = false;

  public:
    uint8_t buttons() const {
        return stable;
    }
    unsigned char update(uint8_t raw, uint64_t now, bool menu) {
        if (raw != candidate) {
            candidate = raw;
            changedAt = now;
        }
        if (now - changedAt >= 20000)
            stable = candidate;
        if (menu != previousMenu) {
            previousMenu = menu;
            waitForRelease = true;
        }
        // A held confirm/fire must not become a fresh press on the next screen.
        if (waitForRelease) {
            if (raw == 0 && stable == 0)
                waitForRelease = false;
            return 0;
        }
        if (menu) {
            switch (stable) {
            case 1:
                return KEY_UPARROW;
            case 4:
                return KEY_DOWNARROW;
            case 2:
                return KEY_ENTER;
            case 7:
                return KEY_ESCAPE;
            default:
                return 0;
            }
        }
        switch (stable) {
        case 1:
            return KEY_LEFTARROW;
        case 4:
            return KEY_RIGHTARROW;
        case 2:
            return KEY_FIRE;
        case 5:
            return KEY_UPARROW;
        case 3:
            return KEY_USE;
        case 6:
            return KEY_ENTER;
        case 7:
            return KEY_ESCAPE;
        default:
            return 0;
        }
    }
};
} // namespace DoomBoard
