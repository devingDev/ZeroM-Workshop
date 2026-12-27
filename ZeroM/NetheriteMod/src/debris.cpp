// Ancient Debris for NetheriteMod (Minecraft PS Vita v1.84).
//   Block id 253 (free in v1.84), an OreBlock (drops itself, no XP) with Java's values: hardness 30,
//   blast resistance like obsidian, needs a diamond (or netherite) pickaxe. Textures: Java's
//   ancient_debris_side / _top in the 2 free cells of the blocks atlas.
//   Nether generation (like Java 1.16): per chunk one vein at y 8..23 and one at y 8..119, replacing
//   netherrack, after the game's own nether decoration; ~2.4 debris per chunk (see VEIN_LARGE).
//   Smelting: Ancient Debris -> Netherite Scrap (2 XP).
// How (v1.84 addresses, see ZeroM-RE):
//   - the block: OreBlock ctor, a copy of OreBlock's vtable whose registerIcons/getTexture slots are
//     MelonBlock's (icons <name>_side at +0x80 and <name>_top at +0x8C, top for Up/Down), so the
//     object is 4 bytes bigger than an OreBlock and no slot points into this mod
//   - Block::registerBlock(id, name, block), then the block-state table that Block::staticCtor fills
//     for every block at its end (state id = block id << 4 | data), then Item::registerBlock(block)
//   - NetherLevelSource::postProcess hook: OreFeature(state, size, netherrack predicate)->place(...)
//     with the generator's own per-chunk Random (deterministic per world seed)
//   - PickaxeItem::canDestroySpecial hook: debris and obsidian need tier level >= 3 (the game checks
//     obsidian with == 3, so the netherite pickaxe, level 4, couldn't harvest obsidian)
#include <psp2/kernel/clib.h>
#include <stdint.h>
#include <stdlib.h>   // menuitems.h uses malloc/realloc
#include "gamemod.h"
#include "zerom_items.h"
#include "netherite_icons.h"
#include "debris.h"

#define LOG(fmt, ...) sceClibPrintf("[NetheriteMod] " fmt "\n", ##__VA_ARGS__)

using namespace zitems;

#include "../../common/include/zerom_blocks.h"
static const int DEBRIS_ID = ZM_BLOCK_DEBRIS;
enum : uint32_t { STR_DEBRIS = 0x5A4E0100, STR_DEBRIS_DESC };

// ---- v1.84 addresses ----
static const uint32_t FN_OREBLOCK_CTOR = 0x81345500;      // (this, MaterialColor*?) like quartz ore
static const uint32_t ORE_ARG = 0x81DA6054;               // quartz ore's ctor argument (data, pointer)
static const uint32_t OREBLOCK_VTABLE_START = 0x81D3EB8C; // 145 slots
static const int BLOCK_VTABLE_SLOTS = 145;
static const int SLOT_REGISTER_ICONS = 130, SLOT_GET_TEXTURE = 134;
static const uint32_t FN_MELON_REGISTER_ICONS = 0x8129C1D8, FN_MELON_GET_TEXTURE = 0x8129C1B0;
static const uint32_t DEBRIS_SIZE = 0x90;                 // OreBlock 0x8C + the top icon at +0x8C
static const uint32_t FN_BLOCK_SET_ICON_NAME = 0x810615B6; // (this, const wstring&)
static const uint32_t FN_BLOCK_SET_DESTROY_TIME = 0x8105F9C8; // (this, float)
static const uint32_t FN_BLOCK_SET_EXPLODEABLE = 0x8105F782;  // (this, float)
static const uint32_t FN_BLOCK_SET_SOUND_TYPE = 0x8105F766;   // (this, const SoundType*)
static const uint32_t SOUND_STONE = 0x81DD2E48;           // SoundType* (data), obsidian's
static const int SLOT_SET_DESCRIPTION_ID = 0x1AC / 4;     // (this, nameId, descId)
static const uint32_t QUARTZ_ORE = 0x81DA549C, OBSIDIAN = 0x81DA52BC;   // Block* (data)
static const uint32_t FN_REGISTER_BLOCK = 0x8106216A;     // (int id, const wstring& name, Block*)
static const uint32_t FN_ITEM_REGISTER_BLOCK = 0x81224A90; // (Block*): new BlockItem, registered under the block id
static const int SLOT_GET_STATE_DEFINITION = 0x228 / 4;   // -> +0x14 BlockState** states, +0x18 count
static const int SLOT_STATE_TO_LEGACY_DATA = 0x24 / 4;    // (this, state)
static const uint32_t BLOCK_REGISTRY = 0x81DB83D0;        // registry* (data); vtable 0x1C/4 = getId(block)
static const uint32_t STATE_TABLE = 0x81DB83D4;           // BlockState** (data): [key + 1] = state
static const uint32_t BLOCK_DEFAULT_STATE = 0x74;         // Block field
static const int SLOT_STATE_GET_BLOCK = 0xB8 / 4;         // BlockState -> Block*
// generation
static const uint32_t FN_NETHER_POSTPROCESS = 0x81311808; // NetherLevelSource::postProcess(this, chunkX, chunkZ)
static const uint32_t FN_OREFEATURE_CTOR = 0x81369BDA;    // (this, BlockState*, int size, predicate*), 0x18 bytes
static const uint32_t NETHERRACK_PREDICATE = 0x81DC1148;  // object (data), passed by address
static const uint32_t FN_BLOCKPOS_CTOR = 0x8105D7FC;      // (this, x, y, z), 12 bytes
// smelting
static const uint32_t FURNACE_RECIPES = 0x81DA5900;       // FurnaceRecipes* (data)
static const uint32_t FN_ADD_SMELTING = 0x811FFF90;       // (recipes, ItemInstance* in, ItemInstance* out, float xp)
static const uint32_t FN_ITEMINSTANCE_CTOR = 0x8120DB44;  // (this, Item*, count, aux)
// mining
static const uint32_t FN_PICKAXE_CAN_DESTROY = 0x813600CE; // PickaxeItem::canDestroySpecial(this, BlockState*)
static const uint32_t FN_TIER_GET_LEVEL = 0x812250A0;     // (Tier*)
static const uint32_t PICKAXE_TIER = 0x84;

static void *debris = nullptr, *debrisItem = nullptr;
static void *veinLarge = nullptr, *veinSmall = nullptr;
static void *postProcessRef = nullptr, *pickaxeRef = nullptr;

template <class F> static inline F vslot(void *obj, int slot) { return reinterpret_cast<F>((*static_cast<void ***>(obj))[slot]); }

void debrisStart(ZeroMData *z)
{
    init(z);   // zerom_items.h keeps its ZeroMData pointer per source file (static): set it here too
    z->registerString(STR_DEBRIS, (const uint16_t *)u"Ancient Debris");
    z->registerString(STR_DEBRIS_DESC, (const uint16_t *)u"A very hard block from the Nether. Smelt it into netherite scrap.");
    z->registerItemIconEx((const uint16_t *)u"ancient_debris_side", ANCIENT_DEBRIS_SIDE, 0);   // blocks atlas
    z->registerItemIconEx((const uint16_t *)u"ancient_debris_top", ANCIENT_DEBRIS_TOP, 0);
}

// block-state table entries, as Block::staticCtor makes them for every vanilla block
static void registerStates(void *block)
{
    void *registry = *static_cast<void **>(gameData(BLOCK_REGISTRY));
    void **table = *static_cast<void ***>(gameData(STATE_TABLE));
    int id = vslot<int (*)(void *, void *)>(registry, 0x1C / 4)(registry, block);
    void *def = vslot<void *(*)(void *)>(block, SLOT_GET_STATE_DEFINITION)(block);
    void **states = field<void **>(def, 0x14);
    int count = field<int>(def, 0x18);
    for (int i = 0; i < count; i++) {
        if (!states[i])
            continue;
        int data = vslot<int (*)(void *, void *)>(block, SLOT_STATE_TO_LEGACY_DATA)(block, states[i]);
        int key = data | id << 4;
        field<int>(states[i], 8) = key;
        table[key + 1] = states[i];
    }
    LOG("ancient debris: block id %d, %d state(s)", id, count);
}

// onItemsReady (game start, main thread). Returns the block item (also after a reload).
void *debrisCreate()
{
    if ((debrisItem = itemById(DEBRIS_ID)) != nullptr) {   // from before a PluginReload
        debris = nullptr;
        return debrisItem;
    }
    void *quartz = *static_cast<void **>(gameData(QUARTZ_ORE));
    if (!quartz)
        return nullptr;
    void *b = gameNew(DEBRIS_SIZE);
    if (!b)
        return nullptr;
    sceClibMemset(b, 0, DEBRIS_SIZE);
    gameFn<void *(*)(void *, void *)>(FN_OREBLOCK_CTOR)(b, *static_cast<void **>(gameData(ORE_ARG)));
    void **vt = copyVtable(reinterpret_cast<void **>(gameText(OREBLOCK_VTABLE_START)) + 2, BLOCK_VTABLE_SLOTS);
    if (!vt)
        return nullptr;
#ifndef DEBRIS_PLAIN_TEST
    vt[SLOT_REGISTER_ICONS] = gameText(FN_MELON_REGISTER_ICONS + 1);   // Thumb
    vt[SLOT_GET_TEXTURE] = gameText(FN_MELON_GET_TEXTURE + 1);
#endif
    field<void **>(b, 0) = vt;
    {
#ifdef DEBRIS_PLAIN_TEST
        GameString icon(u"ancient_debris_side");   // test: one texture on all faces, OreBlock's own slots
#else
        GameString icon(u"ancient_debris");   // -> ancient_debris_side / ancient_debris_top
#endif
        gameFn<void *(*)(void *, GameWString *)>(FN_BLOCK_SET_ICON_NAME)(b, &icon.s);
    }
    gameFn<void *(*)(void *, float)>(FN_BLOCK_SET_DESTROY_TIME)(b, 30.0f);
    gameFn<void *(*)(void *, float)>(FN_BLOCK_SET_EXPLODEABLE)(b, 2000.0f);   // obsidian's value
    gameFn<void *(*)(void *, void *)>(FN_BLOCK_SET_SOUND_TYPE)(b, *static_cast<void **>(gameData(SOUND_STONE)));
    vslot<void *(*)(void *, uint32_t, uint32_t)>(b, SLOT_SET_DESCRIPTION_ID)(b, STR_DEBRIS, STR_DEBRIS_DESC);
    field<int>(b, 0x4C) = field<int>(quartz, 0x4C);   // creative/crafting type fields, like quartz ore
    field<int>(b, 0x50) = field<int>(quartz, 0x50);
    {
        GameString name(u"ancient_debris");
        gameFn<void (*)(int, GameWString *, void *)>(FN_REGISTER_BLOCK)(DEBRIS_ID, &name.s, b);
    }
    registerStates(b);
    gameFn<void (*)(void *)>(FN_ITEM_REGISTER_BLOCK)(b);
    debris = b;
    debrisItem = itemById(DEBRIS_ID);
    LOG("ancient debris: block %08X item %08X", (unsigned)(uintptr_t)b, (unsigned)(uintptr_t)debrisItem);
    return debrisItem;
}

static void *itemInstance(void *item, int count, int aux)
{
    void *ii = gameNew(0x48);
    if (ii)
        gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(ii, item, count, aux);
    return ii;
}

// once per game start (after debrisCreate made a new block)
void debrisRecipes(void *scrap)
{
    void *furnace = *static_cast<void **>(gameData(FURNACE_RECIPES));
    if (!furnace || !debrisItem || !scrap) {
        LOG("smelting not added (furnace recipes %08X)", (unsigned)(uintptr_t)furnace);
        return;
    }
    gameFn<void (*)(void *, void *, void *, float)>(FN_ADD_SMELTING)(furnace, itemInstance(debrisItem, 1, -1),
                                                                     itemInstance(scrap, 1, 0), 2.0f);
    LOG("smelting: ancient debris -> netherite scrap");
}

// ---- generation ----
static const uint32_t FN_LEVEL_GET_BLOCK_STATE = 0x8126A50A;   // (Level*, const BlockPos&) -> BlockState*
// vein sizes for the game's (Java 1.12 style) ore algorithm, which places far fewer blocks than its
// size when the size is small (simulated, all netherrack: 2 -> 0, 3 -> 0.46, 4 -> 2.0, 6 -> 4.1 blocks;
// measured on hardware: 3+2 -> 0.4 per chunk, 6+4 -> 5.8). 4+3 -> ~2.4 per chunk, a bit above Java
// 1.16's ~1.7 (the Vita's Nether is small)
static const int VEIN_LARGE = 4, VEIN_SMALL = 3;
static int chunksDone = 0, veinsPlaced = 0;
static const int NETHERRACK_ID = 87;
static void *netherrackState()
{
    void *registry = *static_cast<void **>(gameData(BLOCK_REGISTRY));
    void *block = registry ? field<void *>(registry, 0xB4 + NETHERRACK_ID * 4) : nullptr;   // blocks by id
    return block ? field<void *>(block, BLOCK_DEFAULT_STATE) : nullptr;
}
static void placeVein(void *feature, void *level, void *random, int x, int y, int z)
{
    uint32_t pos[3];
    gameFn<void *(*)(void *, int, int, int)>(FN_BLOCKPOS_CTOR)(pos, x, y, z);
    if (vslot<bool (*)(void *, void *, void *, void *)>(feature, 2)(feature, level, random, pos))   // Feature::place
        veinsPlaced++;
}

// vein positions: own well-mixed per-chunk numbers (the game's Random gave neighbouring chunks the
// same in-chunk offsets); deterministic from the world seed and the chunk
static const uint32_t FN_LEVEL_GET_SEED = 0x81262FAC;   // (Level*) -> int64, what postProcess seeds with
static uint64_t mix64(uint64_t z)
{
    z += 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}
static int nextIn(uint64_t &st, int bound)
{
    st = mix64(st);
    return (int)((st >> 33) % (uint64_t)bound);
}

static void netherPostProcess(void *src, int cx, int cz)
{
    ZEROM_NEXT(netherPostProcess, postProcessRef, src, cx, cz);
    if (!veinLarge || !veinSmall)
        return;
    void *level = field<void *>(src, 8);
    void *random = (char *)src + 0x28;   // the generator's Random, seeded for this chunk above
    uint64_t seed = gameFn<uint64_t (*)(void *)>(FN_LEVEL_GET_SEED)(level);
    uint64_t st = mix64(seed ^ mix64((uint64_t)(uint32_t)cx << 32 | (uint32_t)cz) ^ 0xA9C1E9DEB815ULL);
    // Java 1.16: one vein of up to 3 at y 8..23, one of up to 2 at y 8..119 (shape: the game's Random).
    // A vein only replaces netherrack, so its centre is picked in netherrack (up to 8 tries): close to
    // Java's ~1.7 debris per chunk instead of losing the veins that start in lava or air.
    void *rack = netherrackState();
    auto getState = gameFn<void *(*)(void *, void *)>(FN_LEVEL_GET_BLOCK_STATE);
    auto mkPos = gameFn<void *(*)(void *, int, int, int)>(FN_BLOCKPOS_CTOR);
    int x = 0, y = 0, z = 0;
    for (int v = 0; v < 2; v++) {
        uint32_t pos[3];
        for (int t = 0; t < 8; t++) {
            x = cx * 16 + 8 + nextIn(st, 16);
            y = 8 + nextIn(st, v == 0 ? 16 : 112);
            z = cz * 16 + 8 + nextIn(st, 16);
            mkPos(pos, x, y, z);
            if (!rack || getState(level, pos) == rack)
                break;
        }
        placeVein(v == 0 ? veinLarge : veinSmall, level, random, x, y, z);
    }
    if (++chunksDone % 32 == 1)
        LOG("nether: %d chunks decorated, %d debris veins (last at %d %d %d)", chunksDone, veinsPlaced, x, y, z);
}

// ---- harvest level ----
static bool pickaxeCanDestroy(void *pick, void *state)
{
    void *block = vslot<void *(*)(void *)>(state, SLOT_STATE_GET_BLOCK)(state);
    void *obsidian = *static_cast<void **>(gameData(OBSIDIAN));
    void *ours = debrisBlock();
    if (block && (block == ours || block == obsidian)) {
        void *tier = field<void *>(pick, PICKAXE_TIER);
        return tier && gameFn<int (*)(void *)>(FN_TIER_GET_LEVEL)(tier) >= 3;
    }
    return ZEROM_NEXT(pickaxeCanDestroy, pickaxeRef, pick, state);
}

void *debrisBlock()
{
    if (!debris && debrisItem)
        debris = field<void *>(debrisItem, 0x70);   // BlockItem::BlockItem stores its block at +0x70
    return debris;
}

// after debrisCreate: features + hooks (every load, also after a reload)
void debrisHooks(ZeroMData *z)
{
    void *b = debrisBlock();
    if (!b)
        return;
    void *state = field<void *>(b, BLOCK_DEFAULT_STATE);
    auto oreCtor = gameFn<void *(*)(void *, void *, int, void *)>(FN_OREFEATURE_CTOR);
    if ((veinLarge = gameNew(0x18)) != nullptr)
        oreCtor(veinLarge, state, VEIN_LARGE, gameData(NETHERRACK_PREDICATE));
    if ((veinSmall = gameNew(0x18)) != nullptr)
        oreCtor(veinSmall, state, VEIN_SMALL, gameData(NETHERRACK_PREDICATE));
    postProcessRef = z->hookGameFunction(FN_NETHER_POSTPROCESS, (const void *)netherPostProcess);
    pickaxeRef = z->hookGameFunction(FN_PICKAXE_CAN_DESTROY, (const void *)pickaxeCanDestroy);
    LOG("ancient debris: nether generation %s, pickaxe check %s", postProcessRef ? "on" : "FAILED",
        pickaxeRef ? "on" : "FAILED");
}

void *debrisItemPtr() { return debrisItem; }

// dev helper (server thread): count ancient debris around the player, y 8..119, +-32 blocks
void debrisScan(void *player)
{
    void *db = debrisBlock();
    void *level = player ? field<void *>(player, 0xFC) : nullptr;   // Entity::level
    if (!db || !level)
        return;
    void *want = field<void *>(db, BLOCK_DEFAULT_STATE);
    auto getState = gameFn<void *(*)(void *, void *)>(FN_LEVEL_GET_BLOCK_STATE);
    auto mkPos = gameFn<void *(*)(void *, int, int, int)>(FN_BLOCKPOS_CTOR);
    int px = (int)field<double>(player, 0x118), pz = (int)field<double>(player, 0x128);
    int found = 0;
    uint32_t pos[3];
    for (int x = px - 32; x <= px + 32; x++)
        for (int z = pz - 32; z <= pz + 32; z++)
            for (int y = 8; y <= 119; y++) {
                mkPos(pos, x, y, z);
                if (getState(level, pos) == want && ++found <= 5)
                    LOG("ancient debris at %d %d %d", x, y, z);
            }
    LOG("ancient debris near %d %d (y 8..119, +-32): %d block(s)", px, pz, found);
}
