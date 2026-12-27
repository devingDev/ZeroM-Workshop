#pragma once
#include "zerom_blocks.h"
#include "fruit_trees.h"
#include "vanilla_block_labels.h"

// Shared with the machine panels. Each bank occupies 16 variants.
static const char *const MACHINE_NAMES[] = {
    "Enrichment Chamber", "Crusher", "Energized Smelter",
    "Heat Generator", "Metallurgic Infuser", "Basic Enriching Factory",
    "Advanced Enriching Factory", "Elite Enriching Factory", "Basic Crushing Factory",
    "Advanced Crushing Factory", "Elite Crushing Factory", "Basic Smelting Factory",
    "Advanced Smelting Factory", "Elite Smelting Factory", "Bio-Generator",
    "Electrolytic Separator",
    "Gas-Burning Generator", "Fission Reactor", "Builder",
    "Waste Barrel", "Basic Energy Cube", "Advanced Energy Cube",
    "Elite Energy Cube", "Ultimate Energy Cube", "Purification Chamber",
    "Chemical Injection", "Dissolution Chamber", "Chemical Washer",
    "Crystallizer", "Pressurized Reaction Chamber", "Fluid Tank",
    "Chemical Tank",
    "Coke Oven", "Garden Cloche", "Mob Farm",
};

static inline const char *blockLabel(int code)
{
    if (code <= 0) return nullptr;
    int id = code >> 4, aux = code & 15;
    if (fruits::is(code)) {
        static const char *const trees[fruits::KINDS][3] = {{"Orange Sapling","Orange Leaves","Ripe Oranges"}, {"Lemon Sapling","Lemon Leaves","Ripe Lemons"},
            {"Banana Sapling","Banana Leaves","Ripe Bananas"}, {"Cherry Sapling","Cherry Leaves","Ripe Cherries"}};
        const int stage = fruits::stageOf(code);
        return trees[fruits::kindOf(code)][stage == fruits::SAPLING ? 0 : stage == fruits::FRUIT ? 2 : 1];
    }
    if (farm::isCrop(code)) return farm::LIST[farm::cropOf(code)].name;
    if (id == ZM_BLOCK_BEYOND) {
        static const char *const beyond[] = {"Moon Dust","Moon Rock","Cheese Ore","Titanium Ore","Mars Sand","Mars Rock","Rusty Ore","Ember Ore",
            "Pink Grass","Checker Tile","Pool Tile","Yellow Wallpaper","Old Carpet","Cloud","Watching Eye","Lilac Dirt"};
        return beyond[aux];
    }
    if (id == ZM_BLOCK_BEYOND_TALL) return aux < 2 ? "Red Door" : aux < 5 ? "Rocket" : aux == 5 ? "Gift" : aux == 6 ? "Supply Crate" : aux == 9 ? "Big Torch" : aux == 7 ? "Star Vault" : aux == 8 ? "Warden Altar" : nullptr;
    static const char *const ores[] = {"Osmium Ore", "Block of Osmium", "Reactor Casing", "Uranium Ore", "Block of Steel", "Block of Titanium", "Coke Oven Bricks", "Coke Oven", "Coke Oven", "Fission Reactor", "Fission Reactor", "Smeltery Bricks", "Big Smeltery", "Big Smeltery", "Big Smeltery"};
    static const char *const pipes[] = {
        "Item Pipe", "Extracting Pipe", "RF Energy Pipe", "Fluid Pipe", "Gas Pipe",
        "Universal Pipe", "Filtered Extracting Pipe", "Sink", "Storage Controller",
        "Storage Cable", "Storage Grid", "Storage Importer", "Storage Exporter", "Disk Drive",
        "Waystone", "Waystone"
    };
    switch (id) {
    case ZM_BLOCK_DEBRIS: return "Ancient Debris";
    case ZM_BLOCK_PIPEZ: return pipes[aux];
    case ZM_BLOCK_ORES: return aux < 15 ? ores[aux] : nullptr;
    case ZM_BLOCK_MACHINES: return MACHINE_NAMES[aux];
    case ZM_BLOCK_INDUSTRY: return MACHINE_NAMES[16 + aux];
    case ZM_BLOCK_KITCHEN: return aux == 0 ? "Cutting Board" : aux < 3 ? "Cooking Pot" : aux < 7 ? "Stove" : aux < 11 ? "Pizza" : aux < 15 ? "Pineapple Pizza" : nullptr;
    case ZM_BLOCK_FORGE: return aux == 0 ? "Tool Forge" : aux < 9 ? "Smeltery" : nullptr;
    case ZM_BLOCK_WORKSHOP: return aux == 14 ? "Big Smeltery" : aux == 0 ? "Compact Coke Oven" : aux == 7 ? "Gravestone" : aux == 8 ? "Solar Panel" : aux == 9 ? "Star Solar Panel" : aux == 10 ? "Space Drill" : aux == 11 ? "Advanced Solar Panel" : aux == 12 ? "Elite Solar Panel" : aux == 13 ? "Titanium Solar Panel" : aux < 5 ? MACHINE_NAMES[32] : aux == 5 || aux == 6 ? MACHINE_NAMES[28 + aux] : nullptr;
    default: return vanilla::label(id, aux);
    }
}
