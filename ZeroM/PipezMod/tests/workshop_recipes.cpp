// Host-only adapter for Pipez's actual 4J crafting registrations.
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include "../../common/include/container_slots.h"
#include "../../common/include/pipez_routes.h"
#include "../../common/include/workshop_recipes.h"
#include "../../MekanismMod/src/workshop_recipe_data.h"

namespace {
// The item registry and block variants normally supplied by Pipez main.cpp.
enum {
    V_PIPE = pipez::ITEM, V_EXTRACT = pipez::EXTRACT, V_RF = pipez::RF,
    V_FILTER = 6, V_SINK = pipez::SINK, V_CONTROLLER = 8, V_CABLE, V_GRID, V_IMPORTER, V_EXPORTER, V_DRIVE,
    DISK_ID = 1020, DISK_TIERS = 4, WIRELESS_ID = 1030, ENDER_PEARL_ID = 368
};
static const int BUCKET_ID = 325, WATER_BUCKET_ID = 326;
using Key = std::pair<int, int>;  // item id, aux
struct Stack { Key key; int count; };
struct Registration {
    int count;
    bool shapeless;
    std::string station;
    std::array<Key, 9> cells;
};
static std::map<Key, Registration> registered;
static void *registry = &registered;
static bool rebuilt;
static int items[WIRELESS_ID + 1];
static void *itemById(int id)
{
    assert(id > 0 && id <= WIRELESS_ID);
    return items + id;
}
static void *pipeItem = itemById(ZM_BLOCK_PIPEZ), *wirelessItem = itemById(WIRELESS_ID);
static void *diskItems[DISK_TIERS];
static const uint32_t FN_ITEMINSTANCE_CTOR = 0x8120DB44;
static void *gameNew(size_t size)
{
    static Stack pool[32];
    static unsigned used;
    assert(size == 0x48 && used < 32);
    return &pool[used++];
}
static void *gameData(uint32_t address);
template<class F> static F gameFn(uint32_t address);
#define LOG(...) ((void)0)
#include "../src/crafting.inc"
#undef LOG

static void *gameData(uint32_t address)
{
    assert(address == RECIPES_INSTANCE);
    return &registry;
}
static Key item(void *ptr)
{
    assert(ptr);
    return {static_cast<int *>(ptr) - items, 0};
}
static void *construct(void *ptr, void *type, int count, int aux)
{
    *static_cast<Stack *>(ptr) = {{item(type).first, aux}, count};
    return ptr;
}
static Key ingredient(char16_t kind, void *ptr)
{
    if (kind == 'i') return item(ptr);
    assert(kind == 'z' && ptr);
    const Stack &stack = *static_cast<Stack *>(ptr);
    assert(stack.count == 1);
    return stack.key;
}

// EU 1.84 has 12 table columns and 10 in inventory. The initial counts and
// the first six choices in column 8 were checked on the console. The Sink
// is appended to that column, shifting the shortest upward routes by one.
static int transport = 7, armor = 5, inventoryTransport = 4, pipeColumn, pipeChoices;
static std::string station(Key key, bool shapeless, int group, int base, bool fitsInventory)
{
    const int variant = key.first == ZM_BLOCK_PIPEZ ? key.second : -1;
    const bool inventory = variant == V_IMPORTER || variant == V_EXPORTER;
    const bool grouped = variant == V_PIPE || (variant >= V_RF && variant <= V_SINK);
    assert(shapeless == (inventory || variant == V_EXTRACT));
    assert(base == (grouped ? 52 : -1));
    if (variant == -1 || variant == V_DRIVE) {
        ++armor;
        assert(group == 'A' && armor <= 12);
        return "Armor / Column " + std::to_string(armor);
    }
    assert(group == 'V');
    if (fitsInventory) {
        ++inventoryTransport;
        assert(inventoryTransport <= 10);
    }
    if (grouped) {
        static const char *const moves[] = {"", " / Down 1", " / Down 2", " / Down 3", " / Up 3", " / Up 2", " / Up 1"};
        if (!pipeColumn) pipeColumn = ++transport;
        assert(pipeColumn <= 12 && pipeChoices < 7);
        return "Transport / Column " + std::to_string(pipeColumn) + moves[pipeChoices++];
    }
    if (transport == 12) {
        assert(inventory && fitsInventory);
        return "Inventory / Transport / Column " + std::to_string(inventoryTransport);
    }
    assert(!inventory);
    return "Transport / Column " + std::to_string(++transport);
}

template<bool shapeless> static void capture(void *instance, void *output, const char16_t *fmt, ...)
{
    assert(!rebuilt && instance == registry && output);
    const Stack &out = *static_cast<Stack *>(output);
    Registration result = {out.count, shapeless, {}, {}};
    va_list args;
    va_start(args, fmt);
    bool fitsInventory;
    if (shapeless) {
        // The journal packs loose ingredients in argument order.
        int n = 0;
        while (*fmt == 'i' || *fmt == 'z') {
            assert(n < 9);
            result.cells[n++] = ingredient(*fmt++, va_arg(args, void *));
        }
        assert(n == (out.key.second == V_EXTRACT ? 3 : 2));
        fitsInventory = n <= 4;
    } else {
        std::u16string rows[3];
        int height = 0;
        while (*fmt == 's') {
            ++fmt;
            assert(height < 3);
            rows[height] = va_arg(args, const char16_t *);
            assert(!rows[height].empty() && rows[height].size() <= 3 && rows[height].size() == rows[0].size());
            ++height;
        }
        assert(height > 0);
        fitsInventory = height <= 2 && rows[0].size() <= 2;
        std::map<int, Key> symbols;
        while (*fmt == 'c') {
            ++fmt;
            int symbol = va_arg(args, int);
            assert(symbol != ' ' && !symbols.count(symbol));
            symbols[symbol] = ingredient(*fmt++, va_arg(args, void *));
        }
        std::set<int> used;
        for (int y = 0; y < height; ++y)
            for (unsigned x = 0; x < rows[y].size(); ++x) {
                int symbol = rows[y][x];
                if (symbol == ' ') continue;
                used.insert(symbol);
                result.cells[3 * y + x] = symbols.at(symbol);
            }
        assert(!used.empty() && used.size() == symbols.size());
    }
    assert(*fmt == 'g');
    ++fmt;
    int group = va_arg(args, int);
    int base = -1;
    if (*fmt == 'b') {
        ++fmt;
        base = va_arg(args, int);
    }
    va_end(args);
    assert(!*fmt && !registered.count(out.key));
    result.station = station(out.key, shapeless, group, base, fitsInventory);
    registered[out.key] = result;
}

static void rebuild(void *instance)
{
    assert(instance == registry && !rebuilt && registered.size() == 19);
    rebuilt = true;
}
static void resolve(uint32_t address, AddRecipeFn &fn)
{
    assert(address == FN_ADD_SHAPED || address == FN_ADD_SHAPELESS);
    fn = address == FN_ADD_SHAPED ? capture<false> : capture<true>;
}
static void resolve(uint32_t address, decltype(&construct) &fn)
{
    assert(address == FN_ITEMINSTANCE_CTOR);
    fn = construct;
}
static void resolve(uint32_t address, decltype(&rebuild) &fn)
{
    assert(address == FN_BUILD_INGREDIENTS);
    fn = rebuild;
}
template<class F> static F gameFn(uint32_t address)
{
    F fn;
    resolve(address, fn);
    return fn;
}

static Key journalItem(const WorkshopRecipes &book, int index)
{
    assert(index >= 0 && index < book.itemCount);
    if (!index) return {};
    const WorkshopRecipeItem &entry = book.items[index];
    assert(entry.id && entry.name && *entry.name);
    return {entry.id, entry.aux};
}
} // namespace

#include "sink.inc"

int main()
{
    sink_test::run();
    for (int t = 0; t < DISK_TIERS; ++t) diskItems[t] = itemById(DISK_ID + t);
    addRecipes();
    assert(rebuilt && armor == 11 && transport == 12 && inventoryTransport == 8);
    assert(pipeColumn == 8 && pipeChoices == 7);
    const Registration &sink = registered.at({ZM_BLOCK_PIPEZ, 7});
    const std::array<Key, 9> basin = {{{20,0}, {325,0}, {20,0}, {265,0}, {265,0}, {265,0}, {}, {}, {}}};
    assert(sink.count == 1 && sink.cells == basin && !sink.shapeless);
    assert(sink.station == "Transport / Column 8 / Up 1");
    const WorkshopRecipes book = workshop_recipes::catalogue();
    std::set<Key> seen;
    int loose = 0;
    for (int i = 0; i < book.recipeCount; ++i) {
        const WorkshopRecipe &row = book.recipes[i];
        Key key = journalItem(book, row.output);
        if (key.first != ZM_BLOCK_PIPEZ && key.first != WIRELESS_ID &&
            !(key.first >= DISK_ID && key.first < DISK_ID + DISK_TIERS)) continue;
        // Mekanism registers the Waystone, since its steel comes after Pipez.
        if (key == Key(ZM_BLOCK_PIPEZ,15)) continue;
        assert(!seen.count(key) && registered.count(key));
        seen.insert(key);
        const Registration &expected = registered.at(key);
        assert(row.amount == expected.count && row.shapeless == expected.shapeless);
        if (!row.station || expected.station != row.station || expected.station.size() > 32) {
            fprintf(stderr, "Pipez %d:%d shows '%s', expected '%s'\n", key.first, key.second,
                    row.station ? row.station : "(missing)", expected.station.c_str());
            return 1;
        }
        loose += row.shapeless;
        for (int slot = 0; slot < 9; ++slot) {
            Key shown = journalItem(book, row.cells[slot]);
            Key actual = expected.cells[slot];
            if (shown != actual) {
                fprintf(stderr, "Pipez %d:%d slot %d shows %d:%d, expected %d:%d\n",
                        key.first, key.second, slot, shown.first, shown.second, actual.first, actual.second);
                return 1;
            }
        }
    }
    assert(seen.size() == registered.size() && loose == 3);
    puts("PASS  Pipez journal matches 16 shaped and 3 shapeless recipes, exact cells, counts, aux and menu positions");
}
