#pragma once
// Is a "menu left" really the D-pad? In bags and machines the game reports a push of the left stick as the
// same key, so only the buttons can tell. Ask once in every menu tick: a short press may be over already
// when the game acts on it.
#include <stdint.h>
struct DpadWatch {
    enum { KEEP_US = 150000 };
    uint32_t at[5];                      // when each direction was last held, by the game's tap number: 1 up, 2 down, 3 left, 4 right
    bool seen[5];
    void look(uint32_t buttons, uint32_t now)
    {
        static const uint32_t KEY[5] = {0,0x10,0x40,0x80,0x20};
        for (int tap = 1; tap < 5; ++tap) {
            if (buttons & KEY[tap]) { at[tap] = now; seen[tap] = true; }
            else if (seen[tap] && now - at[tap] > KEEP_US) seen[tap] = false;
        }
    }
    bool pressed(int tap) const { return tap >= 1 && tap <= 4 && seen[tap]; }
};
