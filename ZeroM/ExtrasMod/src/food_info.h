#pragma once
#include <stdint.h>

// What a food gives and what the player would have after eating it.
// Same arithmetic as FoodData::eat (0x811D630C). No game calls here.
namespace foodInfo {
enum { MAX_FOOD = 20, MAX_SHOWN = 999, LINE_SIZE = 32, HIDDEN = -1 };

struct Food {
    int hunger;
    float modifier;  // saturation = hunger * modifier * 2
    bool always;     // edible with a full bar, such as a golden apple
};
struct Hunger { int food; float saturation; };

static inline int clamp(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

// Nearest tenth. Zero for a negative value or NaN.
static int tenths(float v)
{
    if (!(v > 0.0f)) return 0;
    if (v >= float(MAX_SHOWN)) return MAX_SHOWN * 10;
    return int(v * 10.0f + 0.5f);
}

static inline float saturationOf(const Food &f)
{
    return float(clamp(f.hunger,0,MAX_SHOWN)) * f.modifier * 2.0f;
}

// The full value of the food, before the caps. Returns the length, or zero
// and an empty string when there is nothing to say or it would not fit.
static int describe(const Food &f, char *out, int size)
{
    if (!out || size <= 0) return 0;
    out[0] = 0;
    if (f.hunger <= 0) return 0;
    int s = tenths(saturationOf(f));
    int n = sceClibSnprintf(out,size,"Hunger %d  Saturation %d.%d",clamp(f.hunger,0,MAX_SHOWN),s / 10,s % 10);
    if (n > 0 && n < size) return n;
    out[0] = 0;
    return 0;
}

static Hunger eat(const Hunger &now, const Food &f)
{
    Hunger next;
    next.food = now.food + clamp(f.hunger,0,MAX_SHOWN);
    if (next.food > MAX_FOOD) next.food = MAX_FOOD;
    next.saturation = now.saturation + saturationOf(f);
    if (next.saturation > float(next.food)) next.saturation = float(next.food);
    return next;
}

// One int for the display thread, so it never sees half an update.
// Bits 0-7 saturation in tenths, 8-12 food level, 13-17 hunger gained,
// 18-25 saturation gained in tenths, 26 a food in hand can be eaten now.
// The gains are after the caps. HIDDEN means draw nothing.
enum { FOOD_BIT = 8, GAIN_BIT = 13, EXTRA_BIT = 18, EDIBLE = 1 << 26 };

static int pack(const Hunger &now, const Food *held)
{
    int food = clamp(now.food,0,MAX_FOOD), sat = clamp(tenths(now.saturation),0,MAX_FOOD * 10);
    int value = sat | food << FOOD_BIT;
    if (!held || held->hunger <= 0 || (food >= MAX_FOOD && !held->always)) return value;
    Hunger next = eat({food,now.saturation},*held);
    int extra = clamp(tenths(next.saturation) - sat,0,MAX_FOOD * 10);
    return value | (next.food - food) << GAIN_BIT | extra << EXTRA_BIT | EDIBLE;
}
} // namespace foodInfo
