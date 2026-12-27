#pragma once

namespace pipez {
static const int SPEED_UPGRADE_ID = 1115;
static int batch(int upgrades)
{
    return upgrades >= 3 ? 16 : 4 + 4 * upgrades;
}
// Local controls only. Use the actual block metadata, including the powered bit.
static bool stopSignal(int code)
{
    const int data = code & 15;
    switch (code >> 4) {
    case 152: case 76: return true;                 // redstone block, lit torch
    case 69: case 77: case 143: return data & 8;    // lever and buttons
    case 55: case 70: case 72: case 147: case 148: return data != 0;
    default: return false;
    }
}
static char16_t fold(char16_t c)
{
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}
static bool contains(const char16_t *name, const char16_t *query)
{
    if (!*query) return true;
    for (; *name; ++name) {
        int i = 0;
        while (query[i] && fold(name[i]) == fold(query[i])) ++i;
        if (!query[i]) return true;
    }
    return false;
}
}
