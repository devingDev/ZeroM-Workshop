#pragma once
#include <stddef.h>
#include "../../common/include/page_pictures.h"
// What can be cooked from the bag and the storage, and which of the two pays. Tested on the PC.
#include <stdio.h>
#include "dishes.h"

namespace dish {
struct Stock { Key key; int bag, stored; };
struct Pay { Key key; int bag, stored; };
struct Pantry {
    enum { KEYS = 112 };                    // as many as one question to the storage can hold
    Stock stock[KEYS];
    int size;

    int add(Key k)
    {
        for (int i = 0; i < size; ++i) if (stock[i].key.id == k.id && stock[i].key.aux == k.aux) return i;
        if (size == KEYS) return -1;
        stock[size] = {k,0,0};
        return size++;
    }
    void fill()                             // everything any dish needs
    {
        size = 0;
        Key k[5];
        for (const Dish &d : LIST) for (const Part &p : d.in) if (p.count) for (int i = 0, n = choices(p.item,k); i < n; ++i) add(k[i]);
    }
    int have(int item) const
    {
        Key k[5];
        int sum = 0;
        for (int i = 0, n = choices(item,k); i < n; ++i)
            for (int j = 0; j < size; ++j) if (stock[j].key.id == k[i].id && stock[j].key.aux == k[i].aux) sum += stock[j].bag + stock[j].stored;
        return sum;
    }
    int times(int d) const                  // how often the dish can be made
    {
        int most = LIST[d].in[0].count ? 9999 : 0;
        for (const Part &p : LIST[d].in) if (p.count) {
            const int n = have(p.item) / p.count;
            if (n < most) most = n;
        }
        return most;
    }
    int missing(int d, int *first) const    // kinds that are short, and the first of them
    {
        int n = 0;
        for (int i = 0; i < MOST; ++i) {
            const Part &p = LIST[d].in[i];
            if (p.count && have(p.item) < p.count && !n++ && first) *first = i;
        }
        return n;
    }
    // One dish. The bag pays first. Returns the lines, or 0 when something is short.
    int pay(int d, Pay (&out)[MOST * 5]) const
    {
        if (times(d) < 1) return 0;
        int lines = 0;
        for (const Part &p : LIST[d].in) {
            int left = p.count;
            Key k[5];
            const int n = left ? choices(p.item,k) : 0;
            for (int from = 0; from < 2 && left; ++from)
                for (int i = 0; i < n && left; ++i)
                    for (int j = 0; j < size && left; ++j) {
                        const Stock &s = stock[j];
                        if (s.key.id != k[i].id || s.key.aux != k[i].aux) continue;
                        const int have = from ? s.stored : s.bag, take = have < left ? have : left;
                        if (take <= 0) continue;
                        int l = 0;
                        while (l < lines && (out[l].key.id != s.key.id || out[l].key.aux != s.key.aux)) ++l;
                        if (l == lines) out[lines++] = {s.key,0,0};
                        (from ? out[l].stored : out[l].bag) += take;
                        left -= take;
                    }
            if (left) return 0;
        }
        return lines;
    }
};

// The list of a station, NONE for the cookbook: what can be made now comes first, then what lacks least.
static int order(const Pantry &p, int station, int (&out)[COUNT])
{
    int n = 0;
    for (int lack = 0; lack <= MOST; ++lack)
        for (int d = 0; d < COUNT; ++d)
            if (LIST[d].station != NONE && (station == NONE ? LIST[d].station <= STOVE : LIST[d].station == station) && p.missing(d,nullptr) == lack) out[n++] = d;
    return n;
}
// Numbers for symbols that are no items: a station, and the trait of a metal. crops::pictureOfItem has the pictures.
enum { STATION_PICTURE = 1900, TRAIT_PICTURE = 1910, LAVA_BUCKET = 327, COOKED_CHICKEN = 366 };
static int pictureItem(int item) { return item == ANY_MEAT ? 363 : item == ANY_FISH ? 349 : item == ANY_MUSHROOM ? 39 : item; }       // a group shows one of its items
template<class Print> static char *partPicture(const Pantry &p, const Part &q, char *out, char *end, Print print)      // the item, and how many it takes
{
    if (out + 16 > end) return out;
    const int have = p.have(q.item);
    out = pagePicture(out,pictureItem(q.item),0,have < q.count);
    if (have < q.count) out += print(out,size_t(end - out),"%d/%d",have,q.count);
    else if (q.count > 1) out += print(out,size_t(end - out),"%d",q.count);
    return out;
}
// One dish in a list: what it is on the left, what it takes on the right. Grey means you lack something.
template<class Print> static void rowText(const Pantry &p, int d, char *out, int size, Print print)
{
    char *end = out + size;
    out = pagePicture(out,itemAt(d),0,0);
    out += print(out,size_t(end - out),LIST[d].makes > 1 ? "%s%s x%d\t" : "%s%s\t",p.times(d) ? "" : "\x03",LIST[d].name,LIST[d].makes);
    for (const Part &q : LIST[d].in) if (q.count) out = partPicture(p,q,out,end,print);
}
// One metal in the first list of the smeltery: its ingot, how many you carry, and what its tools can do.
template<class Print> static void metalText(int m, int ingots, char *out, int size, Print print)
{
    char *end = out + size;
    out = pagePicture(out,tinker::METALS[m].ingot,0,0);
    out += ingots ? print(out,size_t(end - out),"%s \x03 %d\t",tinker::METALS[m].name,ingots) : print(out,size_t(end - out),"\x03%s\t",tinker::METALS[m].name);
    out = pagePicture(out,TRAIT_PICTURE + m,0,0);
    print(out,size_t(end - out),"%s",tinker::METALS[m].trait);
}
// What it does, for the page of one dish.
template<class Print> static void effectRow(int d, char *out, int size, Print print)
{
    const Dish &e = LIST[d];
    const char *what = effectName(e.effect);
    const int item = itemAt(d);
    if (e.station == SMELTERY) {
        const int part = tinker::isPart(item) ? tinker::kindOf(item) : -1;
        int m = 0;
        if (part >= 0) m = tinker::metalOf(item); else while (tinker::METALS[m].ingot != item) ++m;
        char *to = pagePicture(out,TRAIT_PICTURE + m,0,0);
        print(to,size - 4,"%s",part < 0 || part == tinker::ROD ? tinker::METALS[m].trait : tinker::traitText(m,part));
    } else if (isPizza(itemOf(item).aux)) print(pagePicture(out,FIRST + (d == PIZZA - FIRST ? PIZZA_SLICE : PINEAPPLE_SLICE),0,0),size - 4,"%d slices. Put it down, then L.",int(SLICES));
    else if (!e.hunger) print(out,size,"\x03" "For other dishes");
    else if (!what) print(pagePicture(out,COOKED_CHICKEN,0,0),size - 4,"%d%s",e.hunger / 2,e.hunger % 2 ? ".5" : "");
    else print(pagePicture(out,COOKED_CHICKEN,0,0),size - 4,"%d%s   %s %d:%02d",e.hunger / 2,e.hunger % 2 ? ".5" : "",what,e.seconds / 60,e.seconds % 60);
}
template<class Print> static void effectText(int d, char *out, int size, Print print)
{
    const Dish &e = LIST[d];
    const char *what = effectName(e.effect);
    if (isPizza(itemOf(itemAt(d)).aux)) print(out,size,"Put it down and take a slice with L. %d slices.",int(SLICES));
    else if (e.station == SMELTERY) {
        const int item = itemAt(d), part = tinker::isPart(item) ? tinker::kindOf(item) : -1;
        int m = 0;
        if (part >= 0) m = tinker::metalOf(item); else while (tinker::METALS[m].ingot != item) ++m;
        if (part == tinker::ROD) print(out,size,"A handle that makes any tool %s too.",tinker::METALS[m].trait);
        else if (part < 0) print(out,size,"%s. Cast it into parts for tools.",tinker::METALS[m].trait);
        else print(out,size,"%s: %s",tinker::METALS[m].trait,tinker::traitText(m,part));
    } else if (!e.hunger) print(out,size,"An ingredient for other dishes.");
    else if (!what) print(out,size,"Fills %d.%d drumsticks.",e.hunger / 2,e.hunger % 2 * 5);
    else print(out,size,"Fills %d.%d drumsticks, %s %d:%02d.",e.hunger / 2,e.hunger % 2 * 5,what,e.seconds / 60,e.seconds % 60);
}

// ---- shapes, in sixteenths of a block ----
struct Box { signed char x0, y0, z0, x1, y1, z1; };
static int boxesOf(int data, Box (&out)[8])
{
    int n = 0;
    if (data == V_BOARD) out[n++] = {1,0,2,15,2,14};
    else if (data == V_POT || data == V_POT_COOKING) {
        out[n++] = {2,0,2,14,8,14};                                                     // the pot, its top is the soup
        out[n++] = {2,8,2,14,10,3}; out[n++] = {2,8,13,14,10,14};                       // the rim
        out[n++] = {2,8,3,3,10,13}; out[n++] = {13,8,3,14,10,13};
        out[n++] = {0,6,6,2,8,10};  out[n++] = {14,6,6,16,8,10};                        // the handles
    } else if (isPizza(data)) {
        static constexpr Box QUARTER[SLICES] = {{1,0,1,8,2,8},{8,0,1,15,2,8},{8,0,8,15,2,15},{1,0,8,8,2,15}};
        for (int i = 0; i < slicesOf(data); ++i) out[n++] = QUARTER[i];
    } else out[n++] = {0,0,0,16,16,16};
    return n;
}
static Box hull(int data)
{
    Box b[8], all = {16,16,16,0,0,0};
    for (int i = 0, n = boxesOf(data,b); i < n; ++i) {
        if (b[i].x0 < all.x0) all.x0 = b[i].x0;
        if (b[i].y0 < all.y0) all.y0 = b[i].y0;
        if (b[i].z0 < all.z0) all.z0 = b[i].z0;
        if (b[i].x1 > all.x1) all.x1 = b[i].x1;
        if (b[i].y1 > all.y1) all.y1 = b[i].y1;
        if (b[i].z1 > all.z1) all.z1 = b[i].z1;
    }
    return all;
}
// Pictures of the block. face: 0 down, 1 up, 2 north, 3 south, 4 west, 5 east.
enum Picture { P_BOARD_TOP, P_BOARD_SIDE, P_POT_TOP, P_POT_SOUP, P_POT_SIDE, P_STOVE_TOP, P_STOVE_FRONT, P_STOVE_SIDE, P_PIZZA_TOP, P_PINEAPPLE_TOP, P_CRUST,
               P_FORGE_TOP, P_FORGE_SIDE, P_SMELTER_TOP, P_SMELTER_SIDE, P_SMELTER_FRONT, P_SMELTER_LIT, P_SMELTER_POOL, PICTURES };
static const char *const PICTURE_NAMES[PICTURES] = {"board_top","board_side","pot_top","pot_soup","pot_side","stove_top","stove_front","stove_side","pizza_top","pineapple_top","crust",
    "forge_top","forge_side","smelter_top","smelter_side","smelter_front","smelter_lit","smelter_pool"};
static int pictureOf(int data, int face)
{
    if (data == V_BOARD) return face == 1 ? P_BOARD_TOP : P_BOARD_SIDE;
    if (data == V_POT) return face == 1 ? P_POT_TOP : P_POT_SIDE;
    if (data == V_POT_COOKING) return face == 1 ? P_POT_SOUP : P_POT_SIDE;
    if (isStove(data)) return face == 1 ? P_STOVE_TOP : face == data - V_STOVE + 2 ? P_STOVE_FRONT : P_STOVE_SIDE;
    if (isPizza(data)) return face != 1 ? P_CRUST : data >= V_PINEAPPLE ? P_PINEAPPLE_TOP : P_PIZZA_TOP;
    if (data == V_FORGE) return face == 1 ? P_FORGE_TOP : P_FORGE_SIDE;
    if (isSmelter(data)) return face < 2 ? (face && data >= V_SMELTER_LIT ? P_SMELTER_POOL : P_SMELTER_TOP) : face != (data - V_SMELTER) % 4 + 2 ? P_SMELTER_SIDE : data >= V_SMELTER_LIT ? P_SMELTER_LIT : P_SMELTER_FRONT;
    return P_BOARD_SIDE;
}
// The stove looks at the player who places it. yaw: 0 south, 90 west.
static int stoveFacing(float yaw)
{
    int q = int(yaw / 90.0f + (yaw < 0 ? -0.5f : 0.5f)) & 3;            // the way the player looks: south, west, north, east
    static constexpr signed char FACE[4] = {0,3,1,2};                   // the opposite side, as north, south, west, east
    return V_STOVE + FACE[q];
}
}
