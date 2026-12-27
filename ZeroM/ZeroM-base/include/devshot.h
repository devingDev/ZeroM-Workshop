#pragma once
#include <stdint.h>

// For the developer thread only. Both formats use the same captured pixels.
// A 24-bit QOI stream uses at most 4 bytes per pixel, even for noise. As each
// pixel is read, that much space becomes available for the encoded bytes.
enum { SHOT_PREFIX = 16, SHOT_TRAILER = 8, SHOT_OVERHEAD = SHOT_PREFIX + SHOT_TRAILER };

static void halfFrame(uint8_t *pixels, unsigned w, unsigned h)
{
    // Average RGB exactly like the original BMP path. Alpha is ignored.
    uint8_t *out = pixels;
    for (unsigned y = 0; y < h / 2; ++y) {
        const uint8_t *a = pixels + y * w * 8;
        const uint8_t *b = a + w * 4;
        for (unsigned x = 0; x < w / 2; ++x, a += 8, b += 8, out += 4)
            for (unsigned c = 0; c < 3; ++c)
                out[c] = (uint8_t)((a[c] + a[c+4] + b[c] + b[c+4] + 2) >> 2);
    }
}

static unsigned encodeShotQoi(uint8_t *buffer, unsigned w, unsigned h)
{
    // Input is A8B8G8R8 (R, G, B, unused). The QOI header stores the
    // dimensions in network order. The Vita never exceeds 960 by 544.
    const uint8_t *pixel = buffer + SHOT_PREFIX;
    uint8_t *out = buffer;
    *out++ = 'q'; *out++ = 'o'; *out++ = 'i'; *out++ = 'f';
    *out++ = 0; *out++ = 0; *out++ = w >> 8; *out++ = w;
    *out++ = 0; *out++ = 0; *out++ = h >> 8; *out++ = h;
    *out++ = 3; *out++ = 0;  // opaque RGB, sRGB

    uint32_t index[64] = {0};
    uint32_t prev = 0xff000000u;
    unsigned run = 0;
    for (unsigned i = 0; i < w*h; ++i, pixel += 4) {
        int r = pixel[0], g = pixel[1], b = pixel[2];
        uint32_t color = 0xff000000u | (r << 16) | (g << 8) | b;
        if (color == prev) {
            if (++run == 62) {
                *out++ = 0xc0 | (run - 1);
                run = 0;
            }
            continue;
        }
        if (run) {
            *out++ = 0xc0 | (run - 1);
            run = 0;
        }
        unsigned key = (r*3 + g*5 + b*7 + 255*11) & 63;
        if (index[key] == color) {
            *out++ = key;
        } else {
            index[key] = color;
            int dr = r - (int)((prev >> 16) & 255);
            int dg = g - (int)((prev >> 8) & 255);
            int db = b - (int)(prev & 255);
            if ((unsigned)(dr+2) < 4 && (unsigned)(dg+2) < 4 && (unsigned)(db+2) < 4) {
                *out++ = 0x40 | ((dr+2) << 4) | ((dg+2) << 2) | (db+2);
            } else if ((unsigned)(dg+32) < 64 && (unsigned)(dr-dg+8) < 16 && (unsigned)(db-dg+8) < 16) {
                *out++ = 0x80 | (dg+32);
                *out++ = ((dr-dg+8) << 4) | (db-dg+8);
            } else {
                *out++ = 0xfe;
                *out++ = r; *out++ = g; *out++ = b;
            }
        }
        prev = color;
    }
    if (run) *out++ = 0xc0 | (run - 1);
    for (int i = 0; i < 7; ++i) *out++ = 0;
    *out++ = 1;
    return (unsigned)(out - buffer);
}
