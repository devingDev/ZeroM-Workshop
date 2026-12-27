// Hunger and saturation in item tooltips, and a packed readout for the HUD.
// Tooltips run on the main thread. The readout is written on the server
// thread, because the client only hears about saturation when the food level
// or health changes, or saturation reaches or leaves zero (0x8182DAAC).
#include "food_info.h"

namespace foodInfo {
using zitems::field;
using zitems::gameFn;

// vector<HtmlString> *ItemInstance::getTooltipLines(const shared_ptr<Player> &, bool).
// Item::appendHoverText (0x812240EE) is a lone "bx lr", too short to hook.
static const uint32_t TOOLTIP_LINES = 0x812150A4;
static const uint32_t HTML_CTOR = 0x8120C024, HTML_PUSH_BACK = 0x819B7024;
static const int HTML_SIZE = 0x28;  // the text comes first

// Exactly six vtables hold FoodItem::use: plain, bowl, fish, golden apple,
// seed food and chorus fruit. Item has 50 slots, so check use before 51.
static const int USE = 8, NUTRITION = 51, SATURATION = 52;
static const uint32_t FOOD_USE = 0x811DE30E;
static const uint32_t FOOD_NUTRITION = 0x811DE5C0, FOOD_SATURATION = 0x811DE5F8;
static const uint32_t FISH_NUTRITION = 0x8119BCB4, FISH_SATURATION = 0x8119BDC8;
static const int FISH_KINDS = 4;  // other values dereference null (0x8119BD08)

static const uint32_t STACK_COUNT = 8, STACK_ITEM = 0x10, STACK_EMPTY = 0x18, STACK_AUX = 0x1C;
static const uint32_t ALWAYS_EAT = 0x79;                        // FoodItem, set at 0x811DE65C
static const uint32_t FOOD_LEVEL = 0x62C, SATURATION_LEVEL = 0x630;  // Player's FoodData, 0x8133D464
static const uint32_t INVULNERABLE = 0x728;                     // Creative, tested at 0x8133D482
static const uint32_t PLAYER_INVENTORY = 0x60C;
static const uint32_t MAIN_ITEMS = 4, OFFHAND = 0x2C, SELECTED = 0x80;  // 0x81218E0E, 0x8133D758
static const int HOTBAR = 9;

struct StackRef { void *stack, *ctrl; };            // not_null_ptr<ItemInstance>
struct HeldSlot { void *stack, *ctrl; uint32_t pad; };  // 12 bytes in the game

static bool is(void **methods, int slot, uint32_t address)
{
    return methods[slot] == gameFn<void *>(address);
}

// The methods take the stack by reference and accept a null control block.
// They also apply the mini-game food tables, so do not read +0x70 directly.
static bool read(void *stack, Food &out)
{
    if (!stack || field<uint8_t>(stack,STACK_EMPTY) || field<int>(stack,STACK_COUNT) <= 0) return false;
    void *item = field<void *>(stack,STACK_ITEM);
    void **methods = item ? field<void **>(item,0) : nullptr;
    if (!methods || !is(methods,USE,FOOD_USE)) return false;
    if (is(methods,NUTRITION,FISH_NUTRITION) && is(methods,SATURATION,FISH_SATURATION)) {
        int kind = field<int>(stack,STACK_AUX);
        if (kind < 0 || kind >= FISH_KINDS) return false;
    } else if (!is(methods,NUTRITION,FOOD_NUTRITION) || !is(methods,SATURATION,FOOD_SATURATION)) {
        return false;
    }
    StackRef ref = {stack,nullptr};
    out.hunger = reinterpret_cast<int (*)(void *,StackRef *)>(methods[NUTRITION])(item,&ref);
    out.modifier = reinterpret_cast<float (*)(void *,StackRef *)>(methods[SATURATION])(item,&ref);
    out.always = field<uint8_t>(item,ALWAYS_EAT) != 0;
    return true;
}

enum { LINE_ROOM = 64 };
static void addLine(void *lines, const char *text)
{
    char16_t wide[LINE_ROOM];
    int n = 0;
    for (; n < LINE_ROOM - 1 && text[n]; ++n) wide[n] = char16_t((unsigned char)text[n]);
    wide[n] = 0;
    zitems::GameString string(wide);
    alignas(8) unsigned char html[HTML_SIZE];
    sceClibMemset(html,0,sizeof html);
    gameFn<void (*)(void *,zitems::GameWString *,int,bool,int,int)>(HTML_CTOR)(html,&string.s,0,false,0,0);
    gameFn<void (*)(void *,void *)>(HTML_PUSH_BACK)(lines,html);
    gameFn<void (*)(void *)>(zitems::FN_WSTRING_DTOR)(html);
}

static void *tooltipRef;
static void (*describeItem)(void *lines, void *stack);       // item_text.inc
static void *tooltipLines(void *stack, void *player, bool advanced)
{
    void *lines = ZEROM_NEXT(tooltipLines,tooltipRef,stack,player,advanced);
    Food food;
    char text[LINE_SIZE];
    if (lines && describeItem) describeItem(lines,stack);
    if (lines && featureEnabled(F_FOOD) && read(stack,food) && describe(food,text,sizeof text))
        addLine(lines,text);
    return lines;
}

// Main hand first, then the other hand, as the game tries them.
static bool held(void *player, Food &out)
{
    void *inventory = field<void *>(player,PLAYER_INVENTORY);
    if (!inventory) return false;
    int selected = field<int>(inventory,SELECTED);
    HeldSlot *items = field<HeldSlot *>(inventory,MAIN_ITEMS);
    if (items && selected >= 0 && selected < HOTBAR && read(items[selected].stack,out)) return true;
    HeldSlot *other = field<HeldSlot *>(inventory,OFFHAND);
    return other && read(other->stack,out);
}

static int readout = HIDDEN;

// Server thread, once per tick, with the loader's current ServerPlayer.
static void tick(void *owner)
{
    int value = HIDDEN;
    if (owner && owner == zm->Server && featureEnabled(F_FOOD) && !field<uint8_t>(owner,INVULNERABLE)) {
        Hunger now = {field<int>(owner,FOOD_LEVEL),field<float>(owner,SATURATION_LEVEL)};
        Food food;
        value = pack(now,held(owner,food) ? &food : nullptr);
    }
    __atomic_store_n(&readout,value,__ATOMIC_RELAXED);
}

static bool install()
{
    if (zm->apiVersion < 9 || !zm->registerService || !zm->hookGameFunction) return false;
    tooltipRef = zm->hookGameFunction(TOOLTIP_LINES,reinterpret_cast<const void *>(tooltipLines));
    return zm->registerService("extras.food.v1",&readout) == 0 && tooltipRef;
}
} // namespace foodInfo
