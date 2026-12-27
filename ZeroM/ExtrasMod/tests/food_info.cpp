// The production food reader against simulated items, players and tooltips.
// Host pointers are wider than the game's, so fields are translated here.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#define sceClibSnprintf snprintf
#define sceClibMemset memset

struct Kind { void **vt; int hunger; float modifier; uint8_t always; bool cooked; };
struct Stack { int count; Kind *item; uint8_t empty; int aux; };
struct Hand { void *stack, *ctrl; uint32_t pad; };
struct Bag { Hand *items, *offhand; int selected; };
struct Player { Bag *bag; int food; float saturation; uint8_t creative; };

static void *service;
static const void *hooked;
static uint32_t hookedAt;
static int hookRef, publishResult;
static bool refuseHook;
static void *hookGame(uint32_t at, const void *fn) { hookedAt = at; hooked = fn; return refuseHook ? nullptr : &hookRef; }
static int publish(const char *name, void *api)
{
    assert(!strcmp(name,"extras.food.v1") && strlen(name) <= 31);
    service = api;
    return publishResult;
}
static struct Loader { void *Server; uint32_t apiVersion; void *(*hookGameFunction)(uint32_t,const void *);
    int (*registerService)(const char *,void *); } loader = {nullptr,9,hookGame,publish}, *zm = &loader;

enum { F_FOOD };
static bool enabled = true;
static bool featureEnabled(int i) { assert(i == F_FOOD); return enabled; }

// ---- the six food vtables, and Item's, which has only 50 slots ----
struct Ref { void *stack, *ctrl; };
static int calls;
static Stack *open(void *ref)
{
    Ref *r = static_cast<Ref *>(ref);
    assert(r->stack && !r->ctrl);
    ++calls;
    return static_cast<Stack *>(r->stack);
}
static void eatIt() {}
static void otherUse() {}
static int nutrition(void *item, void *ref) { assert(open(ref)->item == item); return static_cast<Kind *>(item)->hunger; }
static float modifier(void *item, void *ref) { assert(open(ref)->item == item); return static_cast<Kind *>(item)->modifier; }
// FishFoodItem::Type as built at 0x811D1F40..0x811D2100. Only the first two cook.
static const struct { int raw; float rawMod; int cooked; float cookedMod; bool cooks; } FISH[4] = {
    {2,0.1f,5,0.6f,true},{2,0.1f,6,0.8f,true},{1,0.1f,0,0.0f,false},{1,0.1f,0,0.0f,false}};
static int fishNutrition(void *item, void *ref)
{
    int aux = open(ref)->aux;
    assert(aux >= 0 && aux < 4);  // the game dereferences null here
    return static_cast<Kind *>(item)->cooked && FISH[aux].cooks ? FISH[aux].cooked : FISH[aux].raw;
}
static float fishModifier(void *item, void *ref)
{
    int aux = open(ref)->aux;
    assert(aux >= 0 && aux < 4);
    return static_cast<Kind *>(item)->cooked && FISH[aux].cooks ? FISH[aux].cookedMod : FISH[aux].rawMod;
}

typedef std::vector<std::u16string> Lines;
static int strings;
struct FakeHtml { std::u16string *text; };
namespace zitems {
static const uint32_t FN_WSTRING_DTOR = 0x81972530;
struct GameWString { const char16_t *text; };
struct GameString { GameWString s; explicit GameString(const char16_t *t) : s{t} { ++strings; } ~GameString() { --strings; } };
}
static void htmlCtor(void *out, zitems::GameWString *text, int colour, bool italic, int, int)
{
    assert(!colour && !italic);
    static_cast<FakeHtml *>(out)->text = new std::u16string(text->text);
    ++strings;
}
static void htmlPush(void *lines, void *html) { static_cast<Lines *>(lines)->push_back(*static_cast<FakeHtml *>(html)->text); }
static void htmlFree(void *html) { delete static_cast<FakeHtml *>(html)->text; --strings; }

namespace zitems {
template<class F> static F gameFn(uint32_t at)
{
    switch (at) {
    case 0x811DE30E: return reinterpret_cast<F>(eatIt);
    case 0x811DE5C0: return reinterpret_cast<F>(nutrition);
    case 0x811DE5F8: return reinterpret_cast<F>(modifier);
    case 0x8119BCB4: return reinterpret_cast<F>(fishNutrition);
    case 0x8119BDC8: return reinterpret_cast<F>(fishModifier);
    case 0x8120C024: return reinterpret_cast<F>(htmlCtor);
    case 0x819B7024: return reinterpret_cast<F>(htmlPush);
    case FN_WSTRING_DTOR: return reinterpret_cast<F>(htmlFree);
    }
    assert(!"unexpected game address");
    return F();
}
template<class T> struct Field;
template<> struct Field<uint8_t> { static uint8_t &get(void *p, uint32_t off) {
    if (off == 0x18) return static_cast<Stack *>(p)->empty;
    if (off == 0x79) return static_cast<Kind *>(p)->always;
    assert(off == 0x728); return static_cast<Player *>(p)->creative; } };
template<> struct Field<int> { static int &get(void *p, uint32_t off) {
    if (off == 8) return static_cast<Stack *>(p)->count;
    if (off == 0x1C) return static_cast<Stack *>(p)->aux;
    if (off == 0x80) return static_cast<Bag *>(p)->selected;
    assert(off == 0x62C); return static_cast<Player *>(p)->food; } };
template<> struct Field<float> { static float &get(void *p, uint32_t off) {
    assert(off == 0x630); return static_cast<Player *>(p)->saturation; } };
template<> struct Field<void *> { static void *&get(void *p, uint32_t off) {
    if (off == 0x10) return reinterpret_cast<void *&>(static_cast<Stack *>(p)->item);
    assert(off == 0x60C); return reinterpret_cast<void *&>(static_cast<Player *>(p)->bag); } };
template<> struct Field<void **> { static void **&get(void *p, uint32_t off) {
    assert(!off); return static_cast<Kind *>(p)->vt; } };
template<class T> struct Field<T *> { static T *&get(void *p, uint32_t off) {
    assert(off == 4 || off == 0x2C);
    Bag *bag = static_cast<Bag *>(p);
    return reinterpret_cast<T *&>(off == 4 ? bag->items : bag->offhand); } };
template<class T> static T &field(void *p, uint32_t off) { return Field<T>::get(p,off); }
}

static Lines shown;
static bool noLines;
static void *nativeLines(void *, void *, bool) { return noLines ? nullptr : &shown; }
#define ZEROM_NEXT(fn, ref, stack, player, advanced) (assert((ref) == &hookRef),nativeLines(stack,player,advanced))
#include "../src/food_info.inc"
#undef ZEROM_NEXT

using namespace foodInfo;
struct View { int saturation, food, hunger, extra; bool edible; };
static View view(int v)  // the decoder ZeroM needs
{
    assert(v >= 0);
    return {v & 255,v >> 8 & 31,v >> 13 & 31,v >> 18 & 255,(v & EDIBLE) != 0};
}
static std::string text(const Food &f)
{
    char out[LINE_SIZE];
    int n = describe(f,out,sizeof out);
    assert(n == int(strlen(out)) && n < LINE_SIZE);
    return out;
}

static void checkText()
{
    // Every hunger and modifier used at the constructor calls in Item::staticCtor.
    assert(text({8,0.8f,false}) == "Hunger 8  Saturation 12.8");
    assert(text({4,0.3f,false}) == "Hunger 4  Saturation 2.4");
    assert(text({6,0.6f,false}) == "Hunger 6  Saturation 7.2");
    assert(text({5,0.6f,false}) == "Hunger 5  Saturation 6.0");
    assert(text({4,1.2f,true}) == "Hunger 4  Saturation 9.6");
    assert(text({6,1.2f,false}) == "Hunger 6  Saturation 14.4");
    assert(text({2,0.1f,false}) == "Hunger 2  Saturation 0.4");
    assert(text({1,0.1f,false}) == "Hunger 1  Saturation 0.2");
    assert(text({4,0.1f,false}) == "Hunger 4  Saturation 0.8");  // rotten flesh
    assert(text({10,0.6f,false}) == "Hunger 10  Saturation 12.0");
    assert(text({0,1.0f,false}).empty() && text({-3,1.0f,false}).empty());
    assert(text({1,-1.0f,false}) == "Hunger 1  Saturation 0.0");
    float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    assert(text({1,nan,false}) == "Hunger 1  Saturation 0.0");
    assert(text({2147483647,inf,false}) == "Hunger 999  Saturation 999.0");
    for (int size = -1; size < 40; ++size) {
        char out[48];
        memset(out,'#',sizeof out);
        int n = describe({2147483647,1e30f,false},out + 4,size);
        assert(n == (size > 28 ? 28 : 0));
        assert(size <= 0 ? out[4] == '#' : out[4 + n] == 0);
        assert(out[3] == '#' && out[4 + (size < 0 ? 0 : size)] == '#');
    }
    assert(!describe({4,1.0f,false},nullptr,32));
}

static void checkMath()
{
    assert(tenths(0.04f) == 0 && tenths(0.05f) == 1 && tenths(0.949f) == 9 && tenths(0.951f) == 10);
    assert(tenths(12.8f) == 128 && tenths(-1) == 0 && tenths(1e30f) == 9990);
    View v = view(pack({10,2.0f},nullptr));
    assert(v.food == 10 && v.saturation == 20 && !v.hunger && !v.extra && !v.edible);
    Food steak = {8,0.8f,false}, apple = {4,1.2f,true};
    v = view(pack({10,2.0f},&steak));
    assert(v.edible && v.hunger == 8 && v.extra == 128);
    v = view(pack({18,2.0f},&steak));   // both caps
    assert(v.hunger == 2 && v.extra == 128);
    v = view(pack({18,15.0f},&steak));
    assert(v.hunger == 2 && v.extra == 50);
    v = view(pack({3,0.0f},&steak));    // the new food level caps saturation
    assert(v.hunger == 8 && v.extra == 110);
    v = view(pack({20,5.0f},&steak));   // full: ordinary food cannot be eaten
    assert(!v.edible && !v.hunger && !v.extra && v.saturation == 50);
    v = view(pack({20,5.0f},&apple));
    assert(v.edible && !v.hunger && v.extra == 96);
    v = view(pack({20,20.0f},&apple));
    assert(v.edible && !v.hunger && !v.extra);
    v = view(pack({-5,-1.0f},&steak));
    assert(v.food == 0 && v.saturation == 0 && v.hunger == 8 && v.extra == 80);
    v = view(pack({5000,5000.0f},&apple));
    assert(v.food == 20 && v.saturation == 200 && !v.hunger && !v.extra);
    // Every level and stored tenth against FoodData::eat's own formula.
    for (int food = 0; food <= 20; ++food) for (int sat = 0; sat <= food * 10; ++sat)
        for (int n = 1; n <= 10; ++n) for (float m : {0.1f,0.3f,0.6f,0.8f,1.0f,1.2f}) {
            Food f = {n,m,true};
            Hunger now = {food,sat / 10.0f};
            int level = std::min(food + n,20);
            float full = std::min(now.saturation + n * m * 2.0f,float(level));
            View r = view(pack(now,&f));
            assert(r.food == food && r.saturation == sat && r.hunger == level - food);
            assert(r.saturation + r.extra == tenths(full) && r.saturation + r.extra <= level * 10);
        }
}

static void *itemVt[50], *foodVt[57], *fishVt[57], *oddVt[57];
static void tables()
{
    for (auto &p : itemVt) p = reinterpret_cast<void *>(otherUse);
    for (int i = 0; i < 57; ++i) foodVt[i] = fishVt[i] = oddVt[i] = reinterpret_cast<void *>(otherUse);
    foodVt[8] = fishVt[8] = oddVt[8] = reinterpret_cast<void *>(eatIt);
    foodVt[51] = reinterpret_cast<void *>(nutrition);
    foodVt[52] = reinterpret_cast<void *>(modifier);
    fishVt[51] = reinterpret_cast<void *>(fishNutrition);
    fishVt[52] = reinterpret_cast<void *>(fishModifier);
}

static std::string hover(Stack *s, void *player = nullptr)
{
    shown.assign(1,u"Name");
    void *r = tooltipLines(s,player,false);
    assert(r == (noLines ? nullptr : &shown) && !strings);
    assert(shown[0] == u"Name" && shown.size() <= 2);
    std::string out;
    if (shown.size() == 2) for (char16_t c : shown[1]) out += char(c);
    return out;
}

static void checkHover()
{
    Kind steak = {foodVt,8,0.8f,0,false}, apple = {foodVt,4,1.2f,1,false}, sword = {itemVt,0,0,0,false};
    Kind raw = {fishVt,0,0,0,false}, cooked = {fishVt,0,0,0,true}, odd = {oddVt,8,0.8f,0,false}, broken = {nullptr,0,0,0,false};
    Stack s = {1,&steak,0,0};
    assert(hover(&s) == "Hunger 8  Saturation 12.8");
    s = {1,&apple,0,0};
    std::string plain = hover(&s);
    s.aux = 1;  // enchanted: same item object, same food values
    assert(plain == "Hunger 4  Saturation 9.6" && hover(&s) == plain);

    const char *rawText[] = {"Hunger 2  Saturation 0.4","Hunger 2  Saturation 0.4","Hunger 1  Saturation 0.2","Hunger 1  Saturation 0.2"};
    const char *cookedText[] = {"Hunger 5  Saturation 6.0","Hunger 6  Saturation 9.6",rawText[2],rawText[3]};
    for (int aux = 0; aux < 4; ++aux) {
        s = {1,&raw,0,aux};
        assert(hover(&s) == rawText[aux]);
        s.item = &cooked;
        assert(hover(&s) == cookedText[aux]);
    }
    int before = calls;
    for (int aux : {-1,4,32767}) { s = {1,&raw,0,aux}; assert(hover(&s).empty()); }
    // Cake, potions and tools are plain Items. Nothing past slot 49 is read.
    s = {1,&sword,0,0}; assert(hover(&s).empty());
    s = {1,&odd,0,0}; assert(hover(&s).empty());
    s = {1,&broken,0,0}; assert(hover(&s).empty());
    s = {1,nullptr,0,0}; assert(hover(&s).empty());
    s = {0,&steak,0,0}; assert(hover(&s).empty());
    s = {1,&steak,1,0}; assert(hover(&s).empty());
    assert(hover(nullptr).empty());
    s = {1,&steak,0,0};
    enabled = false; assert(hover(&s).empty()); enabled = true;
    noLines = true; hover(&s); noLines = false;
    assert(calls == before);
}

static void checkTick()
{
    Kind steak = {foodVt,8,0.8f,0,false}, sword = {itemVt,0,0,0,false}, bread = {foodVt,5,0.6f,0,false};
    Stack meat = {3,&steak,0,0}, blade = {1,&sword,0,0}, loaf = {1,&bread,0,0};
    Hand slots[10] = {}, other = {};
    slots[2].stack = &meat;
    slots[3].stack = &blade;
    slots[9].stack = &meat;  // outside the hotbar
    Bag bag = {slots,&other,2};
    Player p = {&bag,12,3.0f,0};
    int *out = static_cast<int *>(service);
    assert(out && *out == HIDDEN);
    loader.Server = &p;
    tick(&p);
    View v = view(*out);
    assert(v.food == 12 && v.saturation == 30 && v.edible && v.hunger == 8 && v.extra == 128);
    bag.selected = 3; tick(&p);
    assert(!view(*out).edible && view(*out).saturation == 30);
    other.stack = &loaf; tick(&p);
    assert(view(*out).edible && view(*out).hunger == 5 && view(*out).extra == 60);
    bag.selected = 2; tick(&p);
    assert(view(*out).hunger == 8);  // the main hand wins
    other.stack = nullptr;
    for (int bad : {-1,9,1000}) { bag.selected = bad; tick(&p); assert(!view(*out).edible); }
    bag.selected = 2; bag.items = nullptr; bag.offhand = nullptr; tick(&p);
    assert(!view(*out).edible);
    p.bag = nullptr; tick(&p);
    assert(!view(*out).edible && view(*out).food == 12);
    p.creative = 1; tick(&p); assert(*out == HIDDEN);
    p.creative = 0; tick(&p); assert(*out != HIDDEN);
    enabled = false; tick(&p); assert(*out == HIDDEN);
    enabled = true; tick(&p); assert(*out != HIDDEN);
    Player guest = p;
    tick(&guest); assert(*out == HIDDEN);
    loader.Server = nullptr;
    tick(&p); assert(*out == HIDDEN);
    tick(nullptr); assert(*out == HIDDEN);
}

static void checkInstall()
{
    loader.apiVersion = 8; assert(!install() && !hooked); loader.apiVersion = 9;
    refuseHook = true; assert(!install() && service); refuseHook = false;
    publishResult = -1; assert(!install()); publishResult = 0;
    assert(install() && hookedAt == 0x812150A4 && hooked == reinterpret_cast<const void *>(tooltipLines));
}

int main()
{
    tables();
    checkText();
    puts("PASS  hover text, rounding, bad values and every buffer size");
    checkMath();
    puts("PASS  caps and packing for every food level and saturation tenth");
    checkInstall();
    puts("PASS  one hook, one service, refused hook, service and old loader");
    checkHover();
    puts("PASS  plain, golden and fish foods by aux, non-food and empty stacks");
    checkTick();
    puts("PASS  held food, both hands, missing player, Creative and switched off");
}
