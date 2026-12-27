#pragma once
#include <stdint.h>

static int fmtThousands(char *out, int v)   // 400000 -> "400,000"
{
    char tmp[16];
    int n = sceClibSnprintf(tmp, sizeof tmp, "%d", v < 0 ? -v : v), o = 0;
    if (n < 0 || n > 10)
        n = n < 0 ? 0 : 10;   // an int has at most 10 digits (out: 16 bytes)
    if (v < 0)
        out[o++] = '-';
    for (int i = 0; i < n; i++) {
        out[o++] = tmp[i];
        if ((n - 1 - i) % 3 == 0 && i < n - 1)
            out[o++] = ',';
    }
    out[o] = 0;
    return o;
}
static int toFE(int joules) { return (int)((int64_t)joules * 2 / 5); }   // Mekanism: 2.5 J = 1 FE
