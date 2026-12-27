#pragma once

// EU 1.84 uses the legacy block id and four bits of block data. This is
// block data, not the inventory damage value (notably for dyes and logs).
// Text must remain valid on the display thread. Keep these names immutable.
namespace vanilla {

template<unsigned N>
inline const char *variant(const char *const (&names)[N], unsigned index)
{
    return index < N ? names[index] : nullptr;
}

inline const char *label(int id, unsigned data)
{
    if (data > 15) return nullptr;
    static const char *const stone[] = {
        "Stone", "Granite", "Polished Granite", "Diorite",
        "Polished Diorite", "Andesite", "Polished Andesite"
    };
    static const char *const dirt[] = {"Dirt", "Coarse Dirt", "Podzol"};
    static const char *const sandstone[] = {"Sandstone", "Chiseled Sandstone", "Smooth Sandstone"};
    static const char *const redSandstone[] = {
        "Red Sandstone", "Chiseled Red Sandstone", "Smooth Red Sandstone"
    };
    static const char *const grass[] = {"Dead Bush", "Grass", "Fern"};
    static const char *const flower[] = {
        "Poppy", "Blue Orchid", "Allium", "Azure Bluet", "Red Tulip",
        "Orange Tulip", "White Tulip", "Pink Tulip", "Oxeye Daisy"
    };
    static const char *const plant[] = {
        "Sunflower", "Lilac", "Double Tallgrass", "Large Fern", "Rose Bush", "Peony"
    };
    static const char *const infested[] = {
        "Infested Stone", "Infested Cobblestone", "Infested Stone Bricks",
        "Infested Mossy Stone Bricks", "Infested Cracked Stone Bricks", "Infested Chiseled Stone Bricks"
    };
    static const char *const stoneBrick[] = {
        "Stone Bricks", "Mossy Stone Bricks", "Cracked Stone Bricks", "Chiseled Stone Bricks"
    };
    static const char *const anvil[] = {"Anvil", "Slightly Damaged Anvil", "Very Damaged Anvil"};
    static const char *const prismarine[] = {"Prismarine", "Prismarine Bricks", "Dark Prismarine"};

    // Generate whole names at compile time so the HUD never needs to allocate,
    // format strings, lock a shared buffer or resolve a game string on a frame.
#define ZM_WOODS(suffix) { "Oak " suffix, "Spruce " suffix, "Birch " suffix, \
                           "Jungle " suffix, "Acacia " suffix, "Dark Oak " suffix }
    static const char *const plank[] = ZM_WOODS("Planks");
    static const char *const sapling[] = ZM_WOODS("Sapling");
    static const char *const log[] = ZM_WOODS("Log");
    static const char *const leaves[] = ZM_WOODS("Leaves");
    static const char *const woodSlab[] = ZM_WOODS("Slab");
#undef ZM_WOODS
    static const char *const doubleWoodSlab[] = {
        "Double Oak Slab", "Double Spruce Slab", "Double Birch Slab",
        "Double Jungle Slab", "Double Acacia Slab", "Double Dark Oak Slab"
    };
    static const char *const slab[] = {
        "Stone Slab", "Sandstone Slab", "Wooden Slab", "Cobblestone Slab",
        "Brick Slab", "Stone Brick Slab", "Nether Brick Slab", "Quartz Slab"
    };
    static const char *const doubleSlab[] = {
        "Double Stone Slab", "Double Sandstone Slab", "Double Wooden Slab", "Double Cobblestone Slab",
        "Double Brick Slab", "Double Stone Brick Slab", "Double Nether Brick Slab", "Double Quartz Slab"
    };
    static const char *const seaSlab[] = {
        "Prismarine Slab", "Prismarine Brick Slab", "Dark Prismarine Slab"
    };
    static const char *const doubleSeaSlab[] = {
        "Double Prismarine Slab", "Double Prismarine Brick Slab", "Double Dark Prismarine Slab"
    };

#define ZM_COLORS(suffix) { \
    "White " suffix, "Orange " suffix, "Magenta " suffix, "Light Blue " suffix, \
    "Yellow " suffix, "Lime " suffix, "Pink " suffix, "Gray " suffix, \
    "Light Gray " suffix, "Cyan " suffix, "Purple " suffix, "Blue " suffix, \
    "Brown " suffix, "Green " suffix, "Red " suffix, "Black " suffix }
    static const char *const wool[] = ZM_COLORS("Wool");
    static const char *const glass[] = ZM_COLORS("Stained Glass");
    static const char *const pane[] = ZM_COLORS("Stained Glass Pane");
    static const char *const terracotta[] = ZM_COLORS("Terracotta");
    static const char *const carpet[] = ZM_COLORS("Carpet");
    static const char *const shulker[] = ZM_COLORS("Shulker Box");
    static const char *const glazed[] = ZM_COLORS("Glazed Terracotta");
    static const char *const concrete[] = ZM_COLORS("Concrete");
    static const char *const powder[] = ZM_COLORS("Concrete Powder");
#undef ZM_COLORS

#define ZM_CORALS(prefix, suffix) { prefix "Tube Coral" suffix, prefix "Brain Coral" suffix, \
    prefix "Bubble Coral" suffix, prefix "Fire Coral" suffix, prefix "Horn Coral" suffix }
    static const char *const coralBlock[] = ZM_CORALS("", " Block");
    static const char *const deadCoralBlock[] = ZM_CORALS("Dead ", " Block");
    static const char *const coral[] = ZM_CORALS("", "");
    static const char *const fan[] = ZM_CORALS("", " Fan");
    static const char *const deadFan[] = ZM_CORALS("Dead ", " Fan");
#undef ZM_CORALS

    // For these two ranges the ID encodes color, while data encodes facing.
    if (id >= 219 && id <= 234) return shulker[id - 219];
    if (id >= 235 && id <= 250) return glazed[id - 235];

    // Beds, banners, skulls and pots keep extra details in their block
    // entities. A block-state-only pick can safely report the family.
    switch (id) {
    case 1: return variant(stone, data);
    case 2: return "Grass Block";
    case 3: return variant(dirt, data);
    case 4: return "Cobblestone";
    case 5: return variant(plank, data);
    case 6: return variant(sapling, data & 7);
    case 7: return "Bedrock";
    case 8:
    case 9: return "Water";
    case 10:
    case 11: return "Lava";
    case 12: return data & 1 ? "Red Sand" : "Sand";
    case 13: return "Gravel";
    case 14: return "Gold Ore";
    case 15: return "Iron Ore";
    case 16: return "Coal Ore";
    case 17: return log[data & 3];
    case 18: return leaves[data & 3];
    case 19: return data & 1 ? "Wet Sponge" : "Sponge";
    case 20: return "Glass";
    case 21: return "Lapis Lazuli Ore";
    case 22: return "Lapis Lazuli Block";
    case 23: return "Dispenser";
    case 24: return variant(sandstone, data);
    case 25: return "Note Block";
    case 26: return "Bed";
    case 27: return "Powered Rail";
    case 28: return "Detector Rail";
    case 29: return "Sticky Piston";
    case 30: return "Cobweb";
    case 31: return variant(grass, data);
    case 32: return "Dead Bush";
    case 33: return "Piston";
    case 34: return "Piston Head";
    case 35: return wool[data];
    case 36: return "Moving Piston";
    case 37: return "Dandelion";
    case 38: return variant(flower, data);
    case 39: return "Brown Mushroom";
    case 40: return "Red Mushroom";
    case 41: return "Gold Block";
    case 42: return "Iron Block";
    case 43: return doubleSlab[data & 7];
    case 44: return slab[data & 7];
    case 45: return "Bricks";
    case 46: return "TNT";
    case 47: return "Bookshelf";
    case 48: return "Mossy Cobblestone";
    case 49: return "Obsidian";
    case 50: return "Torch";
    case 51: return "Fire";
    case 52: return "Monster Spawner";
    case 53: return "Oak Stairs";
    case 54: return "Chest";
    case 55: return "Redstone Wire";
    case 56: return "Diamond Ore";
    case 57: return "Diamond Block";
    case 58: return "Crafting Table";
    case 59: return "Wheat";
    case 60: return "Farmland";
    case 61:
    case 62: return "Furnace";
    case 63: return "Sign";
    case 64: return "Oak Door";
    case 65: return "Ladder";
    case 66: return "Rail";
    case 67: return "Cobblestone Stairs";
    case 68: return "Wall Sign";
    case 69: return "Lever";
    case 70: return "Stone Pressure Plate";
    case 71: return "Iron Door";
    case 72: return "Oak Pressure Plate";
    case 73:
    case 74: return "Redstone Ore";
    case 75:
    case 76: return "Redstone Torch";
    case 77: return "Stone Button";
    case 78: return "Snow Layer";
    case 79: return "Ice";
    case 80: return "Snow Block";
    case 81: return "Cactus";
    case 82: return "Clay";
    case 83: return "Sugar Canes";
    case 84: return "Jukebox";
    case 85: return "Oak Fence";
    case 86: return "Carved Pumpkin";
    case 87: return "Netherrack";
    case 88: return "Soul Sand";
    case 89: return "Glowstone";
    case 90: return "Nether Portal";
    case 91: return "Jack o'Lantern";
    case 92: return "Cake";
    case 93:
    case 94: return "Redstone Repeater";
    case 95: return glass[data];
    case 96: return "Oak Trapdoor";
    case 97: return variant(infested, data);
    case 98: return variant(stoneBrick, data);
    case 99:
    case 100:
        if (data == 10 || data == 12) return "Mushroom Stem";
        return id == 99 ? "Brown Mushroom Block" : "Red Mushroom Block";
    case 101: return "Iron Bars";
    case 102: return "Glass Pane";
    case 103: return "Melon";
    case 104: return "Pumpkin Stem";
    case 105: return "Melon Stem";
    case 106: return "Vines";
    case 107: return "Oak Fence Gate";
    case 108: return "Brick Stairs";
    case 109: return "Stone Brick Stairs";
    case 110: return "Mycelium";
    case 111: return "Lily Pad";
    case 112: return "Nether Bricks";
    case 113: return "Nether Brick Fence";
    case 114: return "Nether Brick Stairs";
    case 115: return "Nether Wart";
    case 116: return "Enchantment Table";
    case 117: return "Brewing Stand";
    case 118: return "Cauldron";
    case 119: return "End Portal";
    case 120: return "End Portal Frame";
    case 121: return "End Stone";
    case 122: return "Dragon Egg";
    case 123:
    case 124: return "Redstone Lamp";
    case 125: return variant(doubleWoodSlab, data & 7);
    case 126: return variant(woodSlab, data & 7);
    case 127: return "Cocoa";
    case 128: return "Sandstone Stairs";
    case 129: return "Emerald Ore";
    case 130: return "Ender Chest";
    case 131: return "Tripwire Hook";
    case 132: return "Tripwire";
    case 133: return "Emerald Block";
    case 134: return "Spruce Stairs";
    case 135: return "Birch Stairs";
    case 136: return "Jungle Stairs";
    case 137: return "Command Block";
    case 138: return "Beacon";
    case 139: return data & 1 ? "Mossy Cobblestone Wall" : "Cobblestone Wall";
    case 140: return "Flower Pot";
    case 141: return "Carrots";
    case 142: return "Potatoes";
    case 143: return "Oak Button";
    case 144: return "Mob Head";
    case 145: return variant(anvil, data >> 2);
    case 146: return "Trapped Chest";
    case 147: return "Light Weighted Pressure Plate";
    case 148: return "Heavy Weighted Pressure Plate";
    case 149:
    case 150: return "Redstone Comparator";
    case 151: return "Daylight Sensor";
    case 152: return "Redstone Block";
    case 153: return "Nether Quartz Ore";
    case 154: return "Hopper";
    case 155:
        if (data == 0) return "Quartz Block";
        if (data == 1) return "Chiseled Quartz Block";
        return data <= 4 ? "Quartz Pillar" : nullptr;
    case 156: return "Quartz Stairs";
    case 157: return "Activator Rail";
    case 158: return "Dropper";
    case 159: return terracotta[data];
    case 160: return pane[data];
    case 161: return variant(leaves, 4 + (data & 3));
    case 162: return variant(log, 4 + (data & 3));
    case 163: return "Acacia Stairs";
    case 164: return "Dark Oak Stairs";
    case 165: return "Slime Block";
    case 166: return "Barrier";
    case 167: return "Iron Trapdoor";
    case 168: return variant(prismarine, data);
    case 169: return "Sea Lantern";
    case 170: return "Hay Bale";
    case 171: return carpet[data];
    case 172: return "Terracotta";
    case 173: return "Coal Block";
    case 174: return "Packed Ice";
    case 175: return data & 8 ? "Tall Plant" : variant(plant, data);
    case 176: return "Banner";
    case 177: return "Wall Banner";
    case 178: return "Inverted Daylight Sensor";
    case 179: return variant(redSandstone, data);
    case 180: return "Red Sandstone Stairs";
    case 181: return "Double Red Sandstone Slab";
    case 182: return "Red Sandstone Slab";
    case 183: return "Spruce Fence Gate";
    case 184: return "Birch Fence Gate";
    case 185: return "Jungle Fence Gate";
    case 186: return "Dark Oak Fence Gate";
    case 187: return "Acacia Fence Gate";
    case 188: return "Spruce Fence";
    case 189: return "Birch Fence";
    case 190: return "Jungle Fence";
    case 191: return "Dark Oak Fence";
    case 192: return "Acacia Fence";
    case 193: return "Spruce Door";
    case 194: return "Birch Door";
    case 195: return "Jungle Door";
    case 196: return "Acacia Door";
    case 197: return "Dark Oak Door";
    case 198: return "End Rod";
    case 199: return "Chorus Plant";
    case 200: return "Chorus Flower";
    case 201: return "Purpur Block";
    case 202: return "Purpur Pillar";
    case 203: return "Purpur Stairs";
    case 204: return "Double Purpur Slab";
    case 205: return "Purpur Slab";
    case 206: return "End Stone Bricks";
    case 207: return "Beetroots";
    case 208: return "Grass Path";
    case 209: return "End Gateway";
    case 210: return "Repeating Command Block";
    case 211: return "Chain Command Block";
    case 212: return "Frosted Ice";
    case 213: return "Magma Block";
    case 214: return "Nether Wart Block";
    case 215: return "Red Nether Bricks";
    case 216: return "Bone Block";
    case 217: return "Structure Void";
    case 218: return "Observer";
    case 251: return concrete[data];
    case 252: return powder[data];
    case 255: return "Structure Block";
    case 256: return "Conduit";
    case 257: return "Pumpkin";
    case 258: return "Kelp";
    case 259: return data & 8 ? variant(deadCoralBlock, data & 7) : variant(coralBlock, data);
    case 263: return variant(coral, data);
    case 264: return variant(fan, data & 7);
    case 265: return variant(deadFan, data & 7);
    case 266:
    case 267:
    case 268: {
        // Wall fans use bits 2-3 for facing, bit 1 for species and bit 0 for death.
        unsigned index = id == 268 ? 4 : 2 * (id - 266) + ((data >> 1) & 1);
        return data & 1 ? deadFan[index] : fan[index];
    }
    case 269: return "Dried Kelp Block";
    case 270: return data == 1 || data == 2 ? "Tall Seagrass" : "Seagrass";
    case 271: return "Sea Pickle";
    case 272: return "Bubble Column";
    case 273: return "Blue Ice";
    case 274: return "Spruce Trapdoor";
    case 275: return "Birch Trapdoor";
    case 276: return "Jungle Trapdoor";
    case 277: return "Acacia Trapdoor";
    case 278: return "Dark Oak Trapdoor";
    case 279: return "Turtle Egg";
    case 291: return "Prismarine Stairs";
    case 292: return "Prismarine Brick Stairs";
    case 293: return "Dark Prismarine Stairs";
    case 295: return "Stripped Spruce Log";
    case 296: return "Stripped Birch Log";
    case 297: return "Stripped Jungle Log";
    case 298: return "Stripped Acacia Log";
    case 299: return "Stripped Dark Oak Log";
    case 300: return "Stripped Oak Log";
    case 301: return "Acacia Pressure Plate";
    case 302: return "Birch Pressure Plate";
    case 303: return "Dark Oak Pressure Plate";
    case 304: return "Jungle Pressure Plate";
    case 305: return "Spruce Pressure Plate";
    case 306: return "Acacia Button";
    case 307: return "Birch Button";
    case 308: return "Dark Oak Button";
    case 309: return "Jungle Button";
    case 310: return "Spruce Button";
    case 311: return variant(doubleSeaSlab, data & 7);
    case 312: return variant(seaSlab, data & 7);
    case 313: return "Spruce Wood";
    case 314: return "Birch Wood";
    case 315: return "Jungle Wood";
    case 316: return "Acacia Wood";
    case 317: return "Dark Oak Wood";
    case 318: return "Oak Wood";
    default: return nullptr;
    }
}
} // namespace vanilla
