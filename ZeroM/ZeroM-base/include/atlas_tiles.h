// The sheet of block and item textures in graphics memory (atlas_anim.cpp, tests/atlas_tiles.cpp).
#pragma once
#include <stdint.h>
#include <string.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

namespace atlas {
enum { MAX_LEVELS = 10 };
struct Sheet {
    int width, height, levels;          // levels: the full size and every smaller copy that is in use
    const uint32_t *cpu[MAX_LEVELS];    // each level packed, (width >> level) pixels a row
    uint32_t *gpu;                      // the levels one after the other, each with room for the next power of two
};
inline int powerOfTwo(int n)
{
    int p = 1;
    while (p < n) p *= 2;
    return p;
}
// The game's own rule for a level's place (818E425E), which holds for widths that are a power of two.
inline bool usable(const Sheet &s)
{
    if (s.width < 8 || s.height < 1 || s.width > 4096 || s.height > 4096 || s.levels < 1 || s.levels > MAX_LEVELS ||
        powerOfTwo(s.width) != s.width || s.width >> (s.levels - 1) < 8 || !s.gpu)
        return false;
    for (int k = 0; k < s.levels; ++k) if (!s.cpu[k]) return false;
    return s.gpu != s.cpu[0];
}
// Graphics memory is not cached: every store is a trip of its own, so the widest ones win:
// 5 us for a tile where memcpy took 22.
inline void copyRow(uint32_t *to, const uint32_t *from, int n)
{
#ifdef __ARM_NEON
    for (; n >= 8; n -= 8)
        __asm__ volatile("vld1.32 {d0-d3}, [%0]!\n vst1.32 {d0-d3}, [%1]!" : "+r"(from), "+r"(to) : : "d0", "d1", "d2", "d3", "memory");
    for (; n >= 4; n -= 4, to += 4, from += 4) vst1q_u32(to, vld1q_u32(from));
    for (; n >= 2; n -= 2, to += 2, from += 2) vst1_u32(to, vld1_u32(from));
#endif
    for (; n > 0; --n) *to++ = *from++;
}
// Two pictures of an animated tile mixed as the game does it (818A6100): three colours by weight, the fourth byte from
// the first picture. The weights are 0 to 256 and add up to 256 at most.
inline void mix(uint8_t *to, const uint8_t *a, const uint8_t *b, int wa, int wb, int pixels)
{
#ifdef __ARM_NEON
    const uint8x16_t alpha = vreinterpretq_u8_u32(vdupq_n_u32(0xFF000000u));
    // The three pictures are rarely in the cache: ask for them ahead, or waiting for memory is all this does.
    for (int k = 0; k < 128; k += 32) __builtin_prefetch(a + k), __builtin_prefetch(b + k), __builtin_prefetch(to + k, 1);
    for (; pixels >= 4; pixels -= 4, to += 16, a += 16, b += 16) {
        if (!(pixels & 4)) __builtin_prefetch(a + 128), __builtin_prefetch(b + 128), __builtin_prefetch(to + 128, 1);
        const uint8x16_t p = vld1q_u8(a), q = vld1q_u8(b);
        const uint16x8_t lo = vmlaq_n_u16(vmulq_n_u16(vmovl_u8(vget_low_u8(p)), uint16_t(wa)), vmovl_u8(vget_low_u8(q)), uint16_t(wb));
        const uint16x8_t hi = vmlaq_n_u16(vmulq_n_u16(vmovl_u8(vget_high_u8(p)), uint16_t(wa)), vmovl_u8(vget_high_u8(q)), uint16_t(wb));
        vst1q_u8(to, vbslq_u8(alpha, p, vcombine_u8(vshrn_n_u16(lo, 8), vshrn_n_u16(hi, 8))));
    }
#endif
    for (; pixels > 0; --pixels, to += 4, a += 4, b += 4) {
        for (int k = 0; k < 3; ++k) to[k] = uint8_t((a[k] * wa + b[k] * wb) >> 8);
        to[3] = a[3];
    }
}
// Copies one changed tile in every level, exactly the pixels a full upload would change.
inline bool copyTile(const Sheet &s, int x, int y, int w, int h)
{
    if (!usable(s) || x < 0 || y < 0 || w < 1 || h < 1 || x > s.width - w || y > s.height - h) return false;
    uint32_t *level = s.gpu;
    int pw = s.width, ph = powerOfTwo(s.height);
    for (int k = 0; k < s.levels; ++k) {
        const int stride = s.width >> k, tw = w >> k, th = h >> k;
        const int at = (y >> k) * stride + (x >> k);
        for (int row = 0; row < th && tw > 0; ++row)
            copyRow(level + at + row * stride, s.cpu[k] + at + row * stride, tw);
        level += pw * ph;
        pw /= 2;
        ph /= 2;
    }
    return true;
}
} // namespace atlas
