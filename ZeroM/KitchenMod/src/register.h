#pragma once
// Every name and picture of the Kitchen. The PC tests run this too, so it only talks to the loader.
#include <stdint.h>
#include "../../common/include/farm_crops.h"
#include "crop_art.h"
#include "pantry.h"
#include "dish_art.h"
#include "tree_art.h"

namespace crops {
enum : uint32_t { NAMES = 0x5A4F0000 };              // string IDs "ZO": name and description per item
static inline uint32_t nameOf(int item) { return NAMES + 2 * (item - farm::FIRST_PRODUCE); }

static inline void plantIcon(int crop, int stage, char16_t (&out)[40])
{
    const char16_t *prefix = u"zerom_";
    int n = 0;
    while (*prefix) out[n++] = *prefix++;
    for (const char16_t *s = farm::LIST[crop].id; *s && n < 36; ++s) out[n++] = *s;
    out[n++] = u'_'; out[n++] = char16_t(u'0' + stage); out[n] = 0;
}
static inline int itemIcon(int crop, const char16_t *tail, char16_t (&out)[40])
{
    int n = 0;
    for (const char16_t *s = u"zerom_"; *s; ++s) out[n++] = *s;
    for (const char16_t *s = farm::LIST[crop].id; *s && n < 32; ++s) out[n++] = *s;
    while (*tail) out[n++] = *tail++;
    out[n] = 0;
    return n;
}
// Blocks take the numbers after the items: 1400 + variant.
static inline uint32_t blockName(int variant) { return nameOf(1400 + variant); }
static inline void wide(char16_t (&out)[40], const char *a, const char *b)
{
    int n = 0;
    for (; *a && n < 39; ++a) out[n++] = char16_t((unsigned char)*a);
    for (; *b && n < 39; ++b) out[n++] = char16_t((unsigned char)*b);
    out[n] = 0;
}
enum { TREE_NAMES = 20, FORGE_NAMES = 24, TOOL_NAMES = 30 };    // block names: 0 to 15 stations and pizzas, the saplings, the forge
static inline void treeIcon(int data, char16_t (&out)[40])
{
    char tail[] = "_0";
    tail[1] = char('0' + (data & 3));
    char16_t head[40];
    wide(head,"zerom_",fruits::LIST[data >> 2].id);
    int n = 0;
    for (; head[n]; ++n) out[n] = head[n];
    for (const char *s = tail; *s; ++s) out[n++] = char16_t(*s);
    out[n] = 0;
}
// Every picture of ours by item number, for the rows of the pages.
static const uint8_t *pictureOfItem(int id, int aux)
{
    if (id == dish::blockItem(dish::BLOCK)) return aux == dish::V_BOARD ? PICTURE_ART[dish::P_BOARD_TOP] : aux == dish::V_POT ? PICTURE_ART[dish::P_POT_SIDE] : aux == dish::V_STOVE ? PICTURE_ART[dish::P_STOVE_FRONT] : nullptr;
    if (id == dish::blockItem(ZM_BLOCK_FORGE)) return PICTURE_ART[aux ? dish::P_SMELTER_LIT : dish::P_FORGE_SIDE];
    if (id >= dish::STATION_PICTURE && id < dish::STATION_PICTURE + 6) {
        static const signed char station[6] = {-1,dish::P_BOARD_TOP,dish::P_POT_SIDE,dish::P_STOVE_FRONT,dish::P_SMELTER_LIT,dish::P_FORGE_SIDE};
        const int at = id - dish::STATION_PICTURE;
        return station[at] < 0 ? nullptr : PICTURE_ART[int(station[at])];
    }
    if (id >= dish::TRAIT_PICTURE && id < dish::TRAIT_PICTURE + tinker::METAL_COUNT) return TRAIT_ART[id - dish::TRAIT_PICTURE];
    if (id == dish::PIZZA || id == dish::PINEAPPLE_PIZZA) return PICTURE_ART[id == dish::PIZZA ? dish::P_PIZZA_TOP : dish::P_PINEAPPLE_TOP];
    if (dish::indexOf(id) >= 0) return DISH_ART[dish::indexOf(id)];
    if (id >= farm::FIRST_PRODUCE && id < farm::FIRST_PRODUCE + farm::CROPS) return ITEM_ART[id - farm::FIRST_PRODUCE][0];
    if (id >= farm::FIRST_SEED && id < farm::FIRST_SEED + farm::CROPS) return ITEM_ART[id - farm::FIRST_SEED][1];
    if (id >= fruits::FIRST_FRUIT && id < fruits::FIRST_FRUIT + fruits::KINDS) return FRUIT_ART[id - fruits::FIRST_FRUIT];
    if (tinker::isArmor(id)) return ARMOR_ART[tinker::metalOf(id) - tinker::OLD_METALS][tinker::pieceOf(id)];
    if (tinker::isTool(id)) return TOOL_ART[tinker::metalOf(id)][tinker::kindOf(id)];
    return id == dish::COOKBOOK ? COOKBOOK_ART : nullptr;
}
template<class Loader> static void name(Loader *z, uint32_t id, const char *text)
{
    char16_t wide[160];
    int n = 0;
    for (; n < 159 && text[n]; ++n) wide[n] = char16_t((unsigned char)text[n]);
    wide[n] = 0;
    z->registerString(id,reinterpret_cast<const uint16_t *>(wide));
}
template<class Loader, class Icon, class Print> static void registerKitchen(Loader *z, Icon icon, Print print)
{
    char16_t text[40];
    for (int d = 0; d < dish::COUNT; ++d) {
        const dish::Dish &e = dish::LIST[d];
        const dish::Key k = dish::itemOf(dish::itemAt(d));
        const bool block = k.id != dish::itemAt(d);
        const uint32_t id = block ? blockName(k.aux) : nameOf(k.id);
        char what[128];
        dish::effectText(d,what,sizeof what,print);
        name(z,id,e.name);
        name(z,id + 1,what);
        if (block) continue;
        wide(text,"zerom_",e.id);
        icon(reinterpret_cast<const uint16_t *>(text),DISH_ART[d],1);
    }
    static const char *const BLOCKS[][2] = {{"Cutting Board","Chop, mix and roll. Press L to see what you can make."},
        {"Cooking Pot","Soups, pasta and more. Put it on a stove, a fire or lava."},{"Stove","Always hot. Bakes and grills, and heats a pot on top."},
        {"Tool Forge","Puts heads on handles and mends the tools. Press L."},{"Smeltery","Put it on lava. Mixes metals and casts parts for tools."}};
    static constexpr int VARIANT[] = {dish::V_BOARD,dish::V_POT,dish::V_STOVE,FORGE_NAMES,FORGE_NAMES + 1};
    for (int i = 0; i < 5; ++i) { name(z,blockName(VARIANT[i]),BLOCKS[i][0]); name(z,blockName(VARIANT[i]) + 1,BLOCKS[i][1]); }
    name(z,nameOf(dish::COOKBOOK),"Cookbook");
    name(z,nameOf(dish::COOKBOOK) + 1,"Every dish, and what you still need for it.");
    icon(reinterpret_cast<const uint16_t *>(u"zerom_cookbook"),COOKBOOK_ART,1);
    for (int i = 0; i < dish::PICTURES; ++i) {
        wide(text,"zerom_k_",dish::PICTURE_NAMES[i]);
        icon(reinterpret_cast<const uint16_t *>(text),PICTURE_ART[i],0);
    }
}
static inline void toolIcon(int metal, int kind, char16_t (&out)[40])
{
    static const char *const TAIL[] = {"_pickaxe","_sword","_hammer","","_axe","_shovel"};
    char16_t head[40];
    wide(head,"zerom_",tinker::METALS[metal].id);
    int n = 0;
    for (; head[n]; ++n) out[n] = head[n];
    for (const char *s = TAIL[kind]; *s; ++s) out[n++] = char16_t(*s);
    out[n] = 0;
}
template<class Loader, class Icon> static void registerTools(Loader *z, Icon icon)
{
    char16_t text[40];
    for (int m = 0; m < tinker::METAL_COUNT; ++m) for (int k = 0; k < tinker::KINDS; ++k) if (k != tinker::ROD) {
        char line[64];
        int n = 0;
        auto say = [&](const char *s) { while (*s && n < 63) line[n++] = *s++; line[n] = 0; };
        say(tinker::METALS[m].name); say(" "); say(tinker::kindName(k));
        name(z,nameOf(tinker::toolOf(m,k)),line);
        name(z,nameOf(tinker::toolOf(m,k)) + 1,"Made at the Tool Forge, and mended there.");
        toolIcon(m,k,text);
        icon(reinterpret_cast<const uint16_t *>(text),TOOL_ART[m][k],1);
    }
}
static inline void armorIcon(int metal, int piece, char16_t (&out)[40])
{
    static const char *const TAIL[] = {"_helmet","_chestplate","_leggings","_boots"};
    char16_t head[40];
    wide(head,"zerom_",tinker::METALS[metal].id);
    int n = 0;
    for (; head[n]; ++n) out[n] = head[n];
    for (const char *s = TAIL[piece]; *s; ++s) out[n++] = char16_t(*s);
    out[n] = 0;
}
template<class Loader, class Icon> static void registerArmor(Loader *z, Icon icon)
{
    char16_t text[40];
    for (int m = tinker::OLD_METALS; m < tinker::METAL_COUNT; ++m) for (int p = 0; p < tinker::PIECES; ++p) {
        char line[64];
        int n = 0;
        auto say = [&](const char *s) { while (*s && n < 63) line[n++] = *s++; line[n] = 0; };
        say(tinker::METALS[m].name); say(" "); say(tinker::pieceName(p));
        const uint32_t id = nameOf(tinker::armorOf(m,p));
        name(z,id,line);
        name(z,id + 1,tinker::PLATES[m - tinker::OLD_METALS].power);
        armorIcon(m,p,text);
        icon(reinterpret_cast<const uint16_t *>(text),ARMOR_ART[m - tinker::OLD_METALS][p],1);
    }
    // What a player wears: _1 is helmet, chestplate and boots, _2 the leggings.
    z->registerImage(reinterpret_cast<const uint16_t *>(u"armor/zerom_titanium_1"),ZEROM_TITANIUM_LAYER_1,64,32);
    z->registerImage(reinterpret_cast<const uint16_t *>(u"armor/zerom_titanium_2"),ZEROM_TITANIUM_LAYER_2,64,32);
    z->registerImage(reinterpret_cast<const uint16_t *>(u"armor/zerom_mars_steel_1"),ZEROM_MARS_STEEL_LAYER_1,64,32);
    z->registerImage(reinterpret_cast<const uint16_t *>(u"armor/zerom_mars_steel_2"),ZEROM_MARS_STEEL_LAYER_2,64,32);
}
template<class Loader, class Icon> static void registerTrees(Loader *z, Icon icon)
{
    static const char *const LEAVES[] = {"oak","birch","jungle","spruce"};
    char16_t text[40];
    for (int i = 0; i < 16; ++i) { treeIcon(i,text); icon(reinterpret_cast<const uint16_t *>(text),TREE_ART[i],0); }
    for (int k = 0; k < fruits::KINDS; ++k) {
        const fruits::Kind &t = fruits::LIST[k];
        char line[96];
        int n = 0;
        auto say = [&](const char *s) { while (*s && n < 95) line[n++] = *s++; line[n] = 0; };
        say(t.name); say(" Sapling");
        name(z,blockName(TREE_NAMES + k),line);
        n = 0; say("Found in "); say(LEAVES[k]); say(" leaves. Plant it on grass or dirt.");
        name(z,blockName(TREE_NAMES + k) + 1,line);
        name(z,nameOf(fruits::fruitOf(k)),t.fruit);
        name(z,nameOf(fruits::fruitOf(k)) + 1,"Picked from its tree with L. Eat it, or cook with it.");
        wide(text,"zerom_",t.fruitId);
        icon(reinterpret_cast<const uint16_t *>(text),FRUIT_ART[k],1);
    }
}
template<class Loader, class Icon, class Print> static void registerAll(Loader *z, Icon icon, Print print)
{
    registerTools(z,icon);
    registerArmor(z,icon);
    registerTrees(z,icon);
    registerKitchen(z,icon,print);
    for (int c = 0; c < farm::CROPS; ++c) {
        const farm::Crop &crop = farm::LIST[c];
        name(z,nameOf(farm::produceOf(c)),crop.name);
        name(z,nameOf(farm::produceOf(c)) + 1,crop.seeds ? "Grows from its seeds on farmland." : "Plant it on farmland to grow more.");
        char16_t text[40];
        for (int s = 0; s < farm::STAGES; ++s) {
            plantIcon(c,s,text);
            icon(reinterpret_cast<const uint16_t *>(text),PLANT_ART[c][s],0);
        }
        itemIcon(c,u"",text);
        icon(reinterpret_cast<const uint16_t *>(text),ITEM_ART[c][0],1);
        if (!crop.seeds) continue;
        name(z,nameOf(farm::FIRST_SEED + c),crop.seeds);
        name(z,nameOf(farm::FIRST_SEED + c) + 1,"Plant them on farmland. Found in tall grass.");
        itemIcon(c,u"_seeds",text);
        icon(reinterpret_cast<const uint16_t *>(text),ITEM_ART[c][1],1);
    }
}
} // namespace crops
