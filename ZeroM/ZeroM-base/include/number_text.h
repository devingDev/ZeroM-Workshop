// A number as the game's wide string (number_text.cpp, tests/number_text.cpp).
#pragma once
#include <stdint.h>

namespace number_text {
// std::wstring in the game: 16-bit characters, up to seven of them inside the object.
struct WideString {
    uint32_t unused;            // the game leaves it as it is
    uint16_t text[8];
    uint32_t length, room;
};
static_assert(sizeof(WideString) == 0x1C, "the game's string");
const int MOST = 9999999;       // seven digits
inline bool fits(int v) { return v >= 0 && v <= MOST; }
inline void write(WideString *out, int v)
{
    int n = 1;
    for (int k = v; k >= 10; k /= 10) ++n;
    out->length = uint32_t(n);
    out->room = 7;
    out->text[n] = 0;
    for (; n > 0; v /= 10) out->text[--n] = uint16_t('0' + v % 10);
}
} // namespace number_text
