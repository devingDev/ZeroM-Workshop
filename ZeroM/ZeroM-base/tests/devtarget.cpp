// Model the game's native block pick. The test supplies values at the v1.84
// offsets and records every state lookup, without ray tracing on the host.
#include "../include/devtarget.h"
#include "../../common/include/block_labels.h"
#include <cassert>
#include <cstdio>

static int level, reads;
static int hit[] = {-220, 141, 192, 1, 0, 0};   // the last two hold the Direction *
static int state[3];
static int plantRoot = (175 << 4) | 4;
static void *stateAt(void *world, int *cell)
{
    assert(world == &level);
    ++reads;
    if (cell[0] == -217 && cell[2] == 192) {
        if (cell[1] == 140 && !plantRoot) return nullptr;
        state[2] = cell[1] == 140 ? plantRoot : (175 << 4) | 10;
        return state;
    }
    if (cell[1] != 141 || cell[2] != 192) return nullptr;
    switch (cell[0]) {
    case -221: state[2] = 58 << 4; break;
    case -220: state[2] = ZM_BLOCK_WORKSHOP << 4; break;
    case -219: state[2] = (ZM_BLOCK_PIPEZ << 4) | 2; break;
    default: return nullptr;
    }
    return state;
}
static void put(void *object, unsigned offset, const void *pointer)
{
    memcpy(static_cast<unsigned char *>(object) + offset, &pointer, sizeof pointer);
}

static void expect(int id, int data, const char *name)
{
    const char *actual = blockLabel((id << 4) | data);
    if (!actual || strcmp(name, actual)) {
        fprintf(stderr, "label %d:%d expected %s, got %s\n", id, data, name, actual ? actual : "(none)");
        assert(false);
    }
}

static void testLabels()
{
    // EU 1.84 leaves these holes in its 1..318 block registry. Check every
    // data nibble, including out-of-range variants, with the HUD length cap.
    int registered = 0;
    for (int id = 0; id <= 319; ++id) {
        bool exists = id && id <= 318 && id != 253 && id != 254 &&
            !(id >= 260 && id <= 262) && !(id >= 280 && id <= 290) && id != 294;
        if (exists) ++registered;
        for (int data = 0; data < 16; ++data) {
            const char *name = vanilla::label(id, data);
            if (!exists) assert(!name);
            if (exists && data == 0) assert(name);
            if (name) assert(*name && strlen(name) <= 46);
        }
    }
    assert(registered == 301);
    assert(!blockLabel(-1) && !blockLabel(0) && !vanilla::label(35, 16));
    assert(!blockLabel((1 << 4) | 7) && !blockLabel((162 << 4) | 14));
    assert(!blockLabel((ZM_BLOCK_WORKSHOP << 4) | 15));
    expect(ZM_BLOCK_PIPEZ, 7, "Sink");
    expect(ZM_BLOCK_PIPEZ, 14, "Waystone");
    expect(ZM_BLOCK_PIPEZ, 15, "Waystone");
    const char *stone[] = {"Stone", "Granite", "Polished Granite", "Diorite",
                           "Polished Diorite", "Andesite", "Polished Andesite"};
    for (int i = 0; i < 7; ++i) expect(1, i, stone[i]);
    expect(3, 1, "Coarse Dirt");
    expect(3, 2, "Podzol");
    expect(5, 5, "Dark Oak Planks");
    expect(6, 12, "Acacia Sapling");
    expect(12, 1, "Red Sand");
    for (int flags = 0; flags < 16; flags += 4) {
        expect(17, flags | 1, "Spruce Log");
        expect(18, flags | 3, "Jungle Leaves");
        expect(161, flags | 1, "Dark Oak Leaves");
        expect(162, flags, "Acacia Log");
    }
    expect(19, 1, "Wet Sponge");
    expect(24, 1, "Chiseled Sandstone");
    expect(31, 2, "Fern");
    expect(35, 0, "White Wool");
    expect(35, 14, "Red Wool");
    expect(38, 8, "Oxeye Daisy");
    expect(43, 13, "Double Stone Brick Slab");
    expect(44, 15, "Quartz Slab");
    expect(95, 9, "Cyan Stained Glass");
    expect(97, 5, "Infested Chiseled Stone Bricks");
    expect(98, 2, "Cracked Stone Bricks");
    expect(99, 12, "Mushroom Stem");
    expect(100, 10, "Mushroom Stem");
    expect(125, 4, "Double Acacia Slab");
    expect(126, 11, "Jungle Slab");
    expect(139, 1, "Mossy Cobblestone Wall");
    expect(145, 9, "Very Damaged Anvil");
    expect(155, 4, "Quartz Pillar");
    expect(159, 8, "Light Gray Terracotta");
    expect(160, 3, "Light Blue Stained Glass Pane");
    expect(168, 2, "Dark Prismarine");
    expect(171, 10, "Purple Carpet");
    expect(175, 4, "Rose Bush");
    expect(175, 9, "Tall Plant");
    expect(179, 2, "Smooth Red Sandstone");
    expect(233, 2, "Red Shulker Box");
    expect(250, 3, "Black Glazed Terracotta");
    expect(251, 4, "Yellow Concrete");
    expect(252, 15, "Black Concrete Powder");
    expect(259, 9, "Dead Brain Coral Block");
    expect(263, 4, "Horn Coral");
    expect(264, 11, "Fire Coral Fan");
    expect(265, 2, "Dead Bubble Coral Fan");
    expect(266, 14, "Brain Coral Fan");
    expect(267, 7, "Dead Fire Coral Fan");
    expect(268, 0, "Horn Coral Fan");
    expect(270, 2, "Tall Seagrass");
    expect(311, 2, "Double Dark Prismarine Slab");
    expect(312, 9, "Prismarine Brick Slab");
    // Facing, crop age, bed part and banner orientation do not encode species or color.
    expect(26, 9, "Bed");
    expect(59, 7, "Wheat");
    expect(61, 3, "Furnace");
    expect(62, 4, "Furnace");
    expect(176, 15, "Banner");
    expect(ZM_BLOCK_PIPEZ, 6, "Filtered Extracting Pipe");
    expect(ZM_BLOCK_PIPEZ, 10, "Storage Grid");
    expect(ZM_BLOCK_PIPEZ, 11, "Storage Importer");
    expect(ZM_BLOCK_PIPEZ, 12, "Storage Exporter");
    expect(ZM_BLOCK_MACHINES, 4, "Metallurgic Infuser");
    expect(ZM_BLOCK_INDUSTRY, 5, "Advanced Energy Cube");
    expect(ZM_BLOCK_WORKSHOP, 0, "Compact Coke Oven");
    expect(ZM_BLOCK_ORES, 6, "Coke Oven Bricks");
    expect(ZM_BLOCK_WORKSHOP, 5, "Garden Cloche");
    expect(ZM_BLOCK_WORKSHOP, 6, "Mob Farm");
    for (int aux = 1; aux <= 4; ++aux)
        expect(ZM_BLOCK_WORKSHOP, aux, "Coke Oven");      // the mouth of the big one
    puts("PASS  301 vanilla HUD IDs, 16 data values each, stone, colors, species, facing, slabs and Workshop");
}

int main()
{
    testLabels();
    alignas(8) unsigned char player[0x910] = {}, game[0x110] = {};
    put(player, 0x8FC, game);
    put(game, 0x2C, &level);
    put(game, 0x34, player);
    put(game, 0x104, hit);
    auto target = [&]() { return devtarget::selectedBlock(player, &level, game, stateAt); };
    assert(!strcmp(blockLabel(target()), "Compact Coke Oven"));
    hit[0] = -221;
    assert(!strcmp(blockLabel(target()), "Crafting Table"));
    hit[0] = -219;
    assert(!strcmp(blockLabel(target()), "RF Energy Pipe"));
    hit[0] = -218;
    assert(!target() && reads == 4);

    // A miss, an intervening mob or a stale player must not reveal a block.
    hit[0] = -220;
    hit[3] = 0;
    assert(!target());
    hit[3] = 2;
    assert(!target());
    hit[3] = 1;
    hit[1] = -1;
    assert(!target());
    hit[1] = 256;
    assert(!target());
    hit[1] = 141;
    put(game, 0x104, nullptr);
    assert(!target());
    put(game, 0x104, game + 1);
    assert(!target());
    put(game, 0x104, hit);
    put(game, 0x34, nullptr);
    assert(!target());
    put(game, 0x34, player);
    put(game, 0x2C, player);
    assert(!target());
    put(game, 0x2C, &level);
    put(player, 0x8FC, nullptr);
    assert(!target() && reads == 4);
    assert(!devtarget::selectedBlock(player, &level, nullptr, stateAt));
    put(player, 0x8FC, game);
    assert(target() == (ZM_BLOCK_WORKSHOP << 4) && reads == 5);
    hit[0] = -217;
    int pick = target();
    assert(reads == 7 && (pick & 0xffff) == ((175 << 4) | 10));
    assert(!strcmp(blockLabel(devtarget::labelCode(pick)), "Rose Bush"));
    assert(hit[1] == 141);
    plantRoot = 1 << 4;
    assert(!strcmp(blockLabel(devtarget::labelCode(target())), "Tall Plant"));
    plantRoot = 0;
    assert(!strcmp(blockLabel(devtarget::labelCode(target())), "Tall Plant"));
    hit[1] = 0;
    assert(target() == ((175 << 4) | 10) && reads == 12);
    puts("PASS  native HUD block picks, adjacent table/oven, pipes, misses, entities and player replacement");
}
