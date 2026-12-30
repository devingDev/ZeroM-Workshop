#pragma once
#include "../../common/include/workshop_recipes.h"
#include "../../common/include/workshop_marks.h"

// Shared by the guide and Quick Craft. The host recorder checks all modded
// grids against the native registrations. Vanilla helpers are local to the
// journal and do not add duplicate entries to the native crafting menu.
namespace workshop_recipes {
namespace data {

// The same list assigns compact cell indices and the corresponding game
// item IDs. Block items above 255 have ID = block ID + 768 in this edition.
#define WORKSHOP_RECIPE_ITEMS(X) \
    X(Blank,       0, 0, "", "") \
    X(Brick,     336, 0, "Brick", "Smelt a clay ball in a furnace. Dig for clay under shallow water.") \
    X(Cobble,      4, 0, "Cobblestone", "Mine stone with a pickaxe. Keep eight cobblestone for each furnace.") \
    X(Planks,      5, WORKSHOP_ANY, "Wooden Planks", "Turn a log into 4 planks in your inventory. Mix any of the six wood types.") \
    X(Stick,     280, 0, "Stick", "Two planks, one above the other, make four sticks in your inventory.") \
    X(Furnace,    61, 0, "Furnace", "Use eight cobblestone around an empty centre.") \
    X(Iron,      265, 0, "Iron Ingot", "Smelt iron ore. An Enrichment Chamber makes two dust per ore for smelting.") \
    X(Gold,      266, 0, "Gold Ingot", "Smelt gold ore or Gold Dust in a furnace.") \
    X(Redstone,  331, 0, "Redstone", "Mine redstone ore deep underground with an iron pickaxe or better.") \
    X(Glass,      20, 0, "Glass", "Smelt sand in a furnace. Use full glass blocks for machines and pipes.") \
    X(Diamond,   264, 0, "Diamond", "Mine diamond ore near bedrock with an iron pickaxe or better.") \
    X(Emerald,   388, 0, "Emerald", "Trade with villagers or mine emerald ore in the mountains.") \
    X(Bucket,    325, 0, "Bucket", "Make a V with three iron ingots. Use an empty bucket.") \
    X(Piston,     33, WORKSHOP_ANY, "Piston", "Use 3 planks, 4 cobblestone, an iron ingot and redstone under Mechanisms.") \
    X(Pearl,     368, 0, "Ender Pearl", "Hunt Endermen at night, or on Mars.") \
    X(Feather,   288, 0, "Feather", "Collect feathers from chickens. Save two for MekaSuit Boots.") \
    X(Table,      58, 0, "Crafting Table", "Fill the four crafting slots in your inventory with wooden planks.") \
    X(Hopper,    154, 0, "Hopper", "Make a hopper from one chest and five iron ingots under Mechanisms.") \
    X(Dropper,   158, 0, "Dropper", "Use seven cobblestone and one redstone under Mechanisms.") \
    X(Chest,      54, 0, "Chest", "Place eight wooden planks around an empty centre.") \
    X(DHelmet,   310, 0, "Diamond Helmet", "Use five diamonds. Cycle through the helmets in Armor.") \
    X(DBody,     311, 0, "Diamond Chestplate", "Use eight diamonds. Cycle through the chestplates in Armor.") \
    X(DLegs,     312, 0, "Diamond Leggings", "Use seven diamonds. Cycle through the leggings in Armor.") \
    X(DBoots,    313, 0, "Diamond Boots", "Use four diamonds. Cycle through the boots in Armor.") \
    X(DPick,     278, 0, "Diamond Pickaxe", "Use three diamonds and two sticks in Tools and Weapons.") \
    X(DSword,    276, 0, "Diamond Sword", "Use two diamonds and one stick in Tools and Weapons.") \
    X(Osmium,   1100, 0, "Osmium Ingot", "Smelt osmium ore or dust. Look below Y60 in newly generated terrain.") \
    X(OsDust,   1101, 0, "Osmium Dust", "Enrich one osmium ore for two dust, or crush one osmium ingot for one dust.") \
    X(GoldDust, 1103, 0, "Gold Dust", "Enrich one gold ore for two dust, or crush a gold ingot for one dust.") \
    X(Steel,    1104, 0, "Steel Ingot", "Bake up to 3 coal. Put the coke on the left and as many iron ingots in the centre.") \
    X(RichGem,  1107, 0, "Enriched Diamond", "Run one diamond through a powered Enrichment Chamber.") \
    X(SteelDust,1109, 0, "Steel Dust", "Infuse an iron ingot twice with carbon, or crush a steel ingot.") \
    X(Alloy,    1110, 0, "Infused Alloy", "In an Infuser put redstone on the left, then an iron ingot in the centre.") \
    X(Strong,   1111, 0, "Reinforced Alloy", "In the Infuser use 1 Enriched Diamond on the left for 4 Infused Alloys.") \
    X(Basic,    1112, 0, "Basic Control Circuit", "Put two redstone on the left of the Infuser and one osmium ingot in the centre.") \
    X(Advanced, 1113, 0, "Advanced Control Circuit", "") \
    X(Casing,   1114, 0, "Steel Casing", "") \
    X(Speed,    1115, 0, "Speed Upgrade", "") \
    X(Energy,   1116, 0, "Energy Upgrade", "") \
    X(Muffler,  1117, 0, "Muffling Upgrade", "") \
    X(BioFuel,  1118, 0, "Bio Fuel", "Crush one wheat into four Bio Fuel. Most other plants work too.") \
    X(Card,     1121, 0, "Quarry Card", "") \
    X(Clump,    1134, 0, "Osmium Clump", "Feed one osmium ore and oxygen to the Purification Chamber for three clumps.") \
    X(Shard,    1136, 0, "Osmium Shard", "Run one osmium ore with hydrogen through Chemical Injection for four shards.") \
    X(Crystal,  1139, 0, "Osmium Crystal", "Dissolve osmium ore, wash its slurry with water, then crystallize the clean slurry.") \
    X(Wrench,   1140, 0, "Configurator", "") \
    X(Substrate,1141, 0, "Substrate", "Feed 2 Bio Fuel, 100 mB water and 100 mB hydrogen to the Reaction Chamber.") \
    X(Core,     1143, 0, "Decay Core", "A Waste Barrel turns one Nuclear Waste from the reactor into a core in 60 seconds.") \
    X(Helmet,   1144, 0, "MekaSuit Helmet", "") \
    X(Body,     1145, 0, "MekaSuit Bodyarmor", "") \
    X(Legs,     1146, 0, "MekaSuit Leggings", "") \
    X(Boots,    1147, 0, "MekaSuit Boots", "") \
    X(Pick,     1148, 0, "Meka Pickaxe", "") \
    X(Blade,    1149, 0, "Meka Blade", "") \
    X(Unit,     1150, 0, "Gravitational Modulating Unit", "") \
    X(OsBlock,  1048, 1, "Block of Osmium", "") \
    X(Shell,    1048, 2, "Reactor Casing", "") \
    X(Uranium,  1048, 3, "Uranium Ore", "Look below Y40 in new terrain. Enrich one ore for two Fissile Fuel.") \
    X(OvenBricks,1048,6, "Coke Oven Bricks", "") \
    X(MeltBricks,1048,11, "Smeltery Bricks", "") \
    X(BigSmeltery,1051,14, "Big Smeltery", "") \
    X(Gravel,    13, 0, "Gravel", "Dig it with a shovel, on beaches and in caves.") \
    X(Oven,     1051, 0, "Compact Coke Oven", "") \
    X(Enrich,   1049, 0, "Enrichment Chamber", "") \
    X(Crusher,  1049, 1, "Crusher", "") \
    X(Smelter,  1049, 2, "Energized Smelter", "") \
    X(Heat,     1049, 3, "Heat Generator", "") \
    X(Infuser,  1049, 4, "Metallurgic Infuser", "") \
    X(Enrich1,  1049, 5, "Basic Enriching Factory", "") \
    X(Enrich2,  1049, 6, "Advanced Enriching Factory", "") \
    X(Enrich3,  1049, 7, "Elite Enriching Factory", "") \
    X(Crush1,   1049, 8, "Basic Crushing Factory", "") \
    X(Crush2,   1049, 9, "Advanced Crushing Factory", "") \
    X(Crush3,   1049,10, "Elite Crushing Factory", "") \
    X(Smelt1,   1049,11, "Basic Smelting Factory", "") \
    X(Smelt2,   1049,12, "Advanced Smelting Factory", "") \
    X(Smelt3,   1049,13, "Elite Smelting Factory", "") \
    X(BioGen,   1049,14, "Bio-Generator", "") \
    X(Separator,1049,15, "Electrolytic Separator", "") \
    X(Burner,   1050, 0, "Gas-Burning Generator", "") \
    X(Reactor,  1050, 1, "Fission Reactor", "") \
    X(Builder,  1050, 2, "Builder", "") \
    X(Barrel,   1050, 3, "Waste Barrel", "") \
    X(Cube1,    1050, 4, "Basic Energy Cube", "") \
    X(Cube2,    1050, 5, "Advanced Energy Cube", "") \
    X(Cube3,    1050, 6, "Elite Energy Cube", "") \
    X(Cube4,    1050, 7, "Ultimate Energy Cube", "") \
    X(Purify,   1050, 8, "Purification Chamber", "") \
    X(Inject,   1050, 9, "Chemical Injection", "") \
    X(Dissolve, 1050,10, "Dissolution Chamber", "") \
    X(Washer,   1050,11, "Chemical Washer", "") \
    X(Grow,     1050,12, "Crystallizer", "") \
    X(Reaction, 1050,13, "Pressurized Reaction Chamber", "") \
    X(WaterTank,1050,14, "Fluid Tank", "") \
    X(GasTank,  1050,15, "Gas Tank", "The Chemical Tank stores 16,000 mB each of hydrogen, oxygen and ethylene.") \
    X(Sink,      254, 7, "Sink", "An endless water source. Place it beside a machine or use a Fluid or Universal Pipe.") \
    X(ItemPipe,  254, 0, "Item Pipe", "") \
    X(Extract,   254, 1, "Extracting Pipe", "") \
    X(RfPipe,    254, 2, "RF Energy Pipe", "") \
    X(FluidPipe, 254, 3, "Fluid Pipe", "") \
    X(GasPipe,   254, 4, "Gas Pipe", "") \
    X(Universal, 254, 5, "Universal Pipe", "") \
    X(Filter,    254, 6, "Filtered Extracting Pipe", "") \
    X(Controller,254, 8, "Storage Controller", "") \
    X(Cable,     254, 9, "Storage Cable", "") \
    X(Grid,      254,10, "Storage Grid", "") \
    X(Importer,  254,11, "Storage Importer", "") \
    X(Exporter,  254,12, "Storage Exporter", "") \
    X(Drive,     254,13, "Disk Drive", "") \
    X(Disk1,    1020, 0, "1k Storage Disk", "") \
    X(Disk4,    1021, 0, "4k Storage Disk", "") \
    X(Disk16,   1022, 0, "16k Storage Disk", "") \
    X(Disk64,   1023, 0, "64k Storage Disk", "") \
    X(Wireless, 1030, 0, "Wireless Grid", "") \
    X(Coal,      263, 0, "Coal", "Mine coal ore with a pickaxe. Use regular coal in the Coke Oven.") \
    X(Coke,     1142, 0, "Coal Coke", "Bake coal in the centre of a Coke Oven. Move the coke to the left for steel.") \
    X(Wheat,     296, 0, "Wheat", "Plant seeds on wet farmland and harvest when golden. A Garden Cloche grows it too.") \
    X(GoldOre,    14, 0, "Gold Ore", "Mine gold ore deep underground with an iron pickaxe or better.") \
    X(OsOre,    1048, 0, "Osmium Ore", "Look below Y60 in fresh terrain. Enrich the ore for twice as much dust.") \
    X(Oxygen,      0, 1, "mB Oxygen", "Power a Separator with water. Send oxygen through a Gas or Universal Pipe.") \
    X(Hydrogen,    0, 2, "mB Hydrogen", "Give the Separator water and power. Send hydrogen through a Gas or Universal Pipe.") \
    X(Water,       0, 3, "mB Water", "Place a Sink or source beside the machine, a Fluid Pipe or a Universal Pipe.") \
    X(Waste,    1120, 0, "Nuclear Waste", "Feed Fissile Fuel and water to a reactor. Move the waste to a Waste Barrel.") \
    X(Fuel,     1119, 0, "Fissile Fuel", "One uranium ore in the Enrichment Chamber makes two fuel. Each burns for 30 seconds.") \
    X(Carbon,   1105, 0, "Enriched Carbon", "Enrich coal or charcoal for 80 carbon. That is enough for four steel ingots.") \
    X(RichIron, 1108, 0, "Enriched Iron", "Infuse iron with carbon. Run it through the Infuser again to make Steel Dust.") \
    X(RichRed,  1106, 0, "Enriched Redstone", "Enrich redstone for 80 points. That is enough for four Basic Control Circuits.") \
    X(WaterBucket,326, 0, "Water Bucket", "Fill at a source. Take the bucket from the Separator's right or the reactor's left.") \
    X(IronOre,    15, 0, "Iron Ore", "Mine iron ore with a stone pickaxe or better. Enrich it to double your yield.") \
    X(IronDust, 1102, 0, "Iron Dust", "Enrich iron ore for two dust. Smelt each dust to recover an iron ingot.") \
    X(FeClump,  1122, 0, "Iron Clump", "Purify iron ore with oxygen for three clumps. Crush each clump into dirty dust.") \
    X(FeDirty,  1123, 0, "Iron Dirty Dust", "Crush iron clumps. Clean dirty dust in an Enrichment Chamber before smelting.") \
    X(FeShard,  1124, 0, "Iron Shard", "Use Chemical Injection with hydrogen. Send the shards to Purification.") \
    X(FeSlurry, 1125, 0, "Iron Slurry", "Dissolve iron ore with both gases from a Separator. One ore yields five slurry.") \
    X(FeClean,  1126, 0, "Iron Clean Slurry", "Wash iron slurry with 100 mB of water per item, then crystallize it.") \
    X(FeCrystal,1127, 0, "Iron Crystal", "Use clean iron slurry in a Crystallizer. Chemical Injection turns it into a shard.") \
    X(AuClump,  1128, 0, "Gold Clump", "Purify gold ore with oxygen for three clumps. Crush each clump into dirty dust.") \
    X(AuDirty,  1129, 0, "Gold Dirty Dust", "Crush gold clumps. Clean dirty dust in an Enrichment Chamber before smelting.") \
    X(AuShard,  1130, 0, "Gold Shard", "Use Chemical Injection with hydrogen. Send the shards to Purification.") \
    X(AuSlurry, 1131, 0, "Gold Slurry", "Dissolve gold ore with both gases from a Separator. One ore yields five slurry.") \
    X(AuClean,  1132, 0, "Gold Clean Slurry", "Wash gold slurry with 100 mB of water per item, then crystallize it.") \
    X(AuCrystal,1133, 0, "Gold Crystal", "Use clean gold slurry in a Crystallizer. Chemical Injection turns it into a shard.") \
    X(OsDirty,  1135, 0, "Osmium Dirty Dust", "Crush osmium clumps. Clean dirty dust in an Enrichment Chamber before smelting.") \
    X(OsSlurry, 1137, 0, "Osmium Slurry", "Dissolve osmium ore with both gases from a Separator. One ore yields five slurry.") \
    X(OsClean,  1138, 0, "Osmium Clean Slurry", "Wash osmium slurry with 100 mB of water per item, then crystallize it.") \
    X(Cloche,   1051, 5, "Garden Cloche", "") \
    X(WheatSeeds,295, 0, "Wheat Seeds", "Break tall grass for seeds. One seed stays in the Cloche for every harvest.") \
    X(Waystone,  254,15, "Waystone", "") \
    X(Backpack, 1016, 0, "Backpack", "") \
    X(Wand,     1017, 0, "Builder's Wand", "") \
    X(Leather,   334, 0, "Leather", "Cows and horses drop leather. Rabbit hide works too, four for one.") \
    X(String,    287, 0, "String", "Spiders drop string. Breaking a cobweb with a sword gives one.") \
    X(MobFarm,  1051, 6, "Mob Farm", "") \
    X(MobCard,  1151, 0, "Mob Card", "") \
    X(Bowl,      281, 0, "Bowl", "Three planks in a V make four bowls.") \
    X(Board,    1056, 0, "Cutting Board", "") \
    X(Pot,      1056, 1, "Cooking Pot", "") \
    X(Stove,    1056, 3, "Stove", "") \
    X(Smeltery, 1058, 1, "Smeltery", "") \
    X(Forge,    1058, 0, "Tool Forge", "") \
    X(Rocket,   1386, 0, "Rocket", "") \
    X(Torch,      50, 0, "Torch", "Craft it from a stick and coal or charcoal.") \
    X(BigTorch, 1028, 9, "Big Torch", "") \
    X(RocketFuel,1396,0, "Rocket Fuel", "") \
    X(SteelBlock,1048,4, "Block of Steel", "") \
    X(TitaniumBlock,1048,5, "Block of Titanium", "") \
    X(Titanium, 1381, 0, "Titanium", "Fly to the Moon with a Rocket and mine the pale blue ore there.") \
    X(Ember,    1382, 0, "Ember", "Fly to Mars with a Rocket and mine the glowing ore there.") \
    X(BlazeRod,  369, 0, "Blaze Rod", "Use an Ember and a stick, or hunt Blazes in a Nether Fortress.") \
    X(Elytra,    443, 0, "Elytra", "") \
    X(MarsSteel, 1456, 0, "Mars Steel", "Mix two Steel, a Titanium and an Ember in a Smeltery. That makes two ingots.") \
    X(TiHelmet, 1447, 0, "Titanium Helmet", "") \
    X(TiBody,   1448, 0, "Titanium Chestplate", "") \
    X(TiLegs,   1449, 0, "Titanium Leggings", "") \
    X(TiBoots,  1450, 0, "Titanium Boots", "") \
    X(MarsHelmet,1463, 0, "Mars Steel Helmet", "") \
    X(MarsBody, 1464, 0, "Mars Steel Chestplate", "") \
    X(MarsLegs, 1465, 0, "Mars Steel Leggings", "") \
    X(MarsBoots,1466, 0, "Mars Steel Boots", "") \
    X(Solar,    1051, 8, "Solar Panel", "") \
    X(Solar2,   1051, 11, "Advanced Solar Panel", "") \
    X(Solar3,   1051, 12, "Elite Solar Panel", "") \
    X(Solar4,   1051, 13, "Titanium Solar Panel", "") \
    X(StarPanel,1051, 9, "Star Solar Panel", "") \
    X(Drill,    1051, 10, "Space Drill", "") \
    X(StarCore, 1387, 0, "Star Core", "Mars: use 4 Ember at the blue light. Beat the Warden. Or try wrecks and vaults.") \
    X(StoneWand,1018, 0, "Stone Wand", "Copies a 3x3 patch at most. Aim at the middle. Sneak and use in air to undo.")

#define WORKSHOP_ITEM_INDEX(token,id,aux,name,hint) token,
enum Item : uint8_t { WORKSHOP_RECIPE_ITEMS(WORKSHOP_ITEM_INDEX) };
#undef WORKSHOP_ITEM_INDEX
// A source points to equipment that supplies a material. It is not consumed.
constexpr uint8_t sourceStation(Item part)
{
    return part == Iron || part == Osmium ? Furnace :
           part == Water ? Sink : part == WaterBucket ? Bucket : Blank;
}
#define WORKSHOP_ITEM_DATA(token,id,aux,name,hint) {name,hint,id,aux,sourceStation(token)},
static constexpr WorkshopRecipeItem items[] = { WORKSHOP_RECIPE_ITEMS(WORKSHOP_ITEM_DATA) };
#undef WORKSHOP_ITEM_DATA
#undef WORKSHOP_RECIPE_ITEMS

enum Category : uint8_t { Workshop, Parts, Pipes, Storage, Power, Chemistry, Factories, Industry, Gear, Kitchen, Space, Vanilla };
static constexpr const char *categories[] = {
    "Workshop", "Parts", "Pipes", "Storage", "Power", "Chemistry", "Factories", "Industry", "Meka gear", "Food, tools", "Beyond", "Basics"
};
// The table column wraps. Show the shorter path from the crafting table.
#define WORKSHOP_DOWN(n) "Structures / Table / Down " #n
#define WORKSHOP_UP(n)   "Structures / Table / Up " #n

constexpr WorkshopRecipe upgrade(const char *bench, Item result, Item dust, WorkshopMarks marks, const char *note=nullptr)
{
    return {marks,bench,Parts,result,1,0, {Blank,Glass,Blank, Alloy,dust,Alloy, Blank,Glass,Blank},note};
}
constexpr WorkshopRecipe pipe(const char *station, Item result, Item material, WorkshopMarks marks)
{
    return {marks,station,Pipes,result,4,0, {Iron,Glass,Iron, Blank,material,Blank}};
}
constexpr WorkshopRecipe disk(const char *station, Item result, Item material)
{
    return {Q_DISK,station,Storage,result,1,0, {Glass,Redstone,Glass, Redstone,material,Redstone, Iron,Iron,Iron}};
}
constexpr WorkshopRecipe machine(const char *bench, Category category, Item result, Item centre, Item sides, WorkshopMarks marks=0)
{
    return {marks,bench,category,result,1,0,
            {Redstone,Basic,Redstone, sides,centre,sides, Redstone,Basic,Redstone}};
}
constexpr WorkshopRecipe tier(const char *bench, Category category, Item result, Item base, Item material, WorkshopMarks marks=0)
{
    return {marks,bench,category,result,1,0,
            {material,Advanced,material, Advanced,base,Advanced, material,Advanced,material}};
}
constexpr WorkshopRecipe chamber(const char *bench, Item result, Item corners, Item sides, WorkshopMarks marks=0)
{
    return {marks,bench,Chemistry,result,1,0,
            {corners,Advanced,corners, sides,Casing,sides, corners,Advanced,corners}};
}
// Jump to the first missing piece within the suit or tool set.
constexpr WorkshopRecipe equipment(int bit, const char *station, Item result, Item base, Item trim=Blank)
{
    return {1u << bit,station,Gear,result,1,0,
            {Strong,Core,Strong, trim,base,trim, Blank,trim == Blank ? Cube2 : Cube1,Blank}};
}

// The game's own shapes. piece: 0 helmet, 1 chestplate, 2 leggings, 3 boots. KitchenMod/src/armor.inc has the same.
constexpr WorkshopRecipe armor(const char *bench, Item result, Item m, int piece, const char *note)
{
    return {0,bench,Space,result,1,0,
            {m,piece == 1 || piece == 3 ? Blank : m,m, m,piece == 1 ? m : Blank,m, piece == 1 || piece == 2 ? m : Blank,piece == 1 ? m : Blank,piece == 1 || piece == 2 ? m : Blank},note};
}

static constexpr WorkshopRecipe recipes[] = {
    {Q_OVEN|Q_STEEL,WORKSHOP_DOWN(7),Workshop,OvenBricks,9,0, {Brick,Cobble,Brick, Cobble,Coal,Cobble, Brick,Cobble,Brick},"3 batches. Stack 3 layers of 9."},
    {Q_HEAT,WORKSHOP_DOWN(10),Workshop,Heat,1,0, {Iron,Steel,Iron, Osmium,Furnace,Osmium, Iron,Redstone,Iron}},
    {Q_INFUSER|Q_CIRCUIT|Q_POWER_STEEL,WORKSHOP_DOWN(8),Workshop,Infuser,1,0, {Steel,Furnace,Steel, Redstone,Osmium,Redstone, Iron,Furnace,Iron}},
    machine(WORKSHOP_DOWN(11),Workshop,Enrich,Casing,Iron,Q_ENRICH|Q_DOUBLE),
    machine(WORKSHOP_DOWN(12),Workshop,Crusher,Casing,Piston,Q_BIO),
    machine(WORKSHOP_DOWN(13),Workshop,Smelter,Casing,Glass,Q_SMELTER),
    {0,"Armor / Column 12 / Down 1",Workshop,Waystone,2,0, {Cobble,Glass,Cobble, Osmium,Redstone,Osmium, Cobble,Steel,Cobble},
     "Place both, then use one to travel."},
    {0,"Armor / Column 12 / Down 2",Workshop,Backpack,1,0, {String,Leather,String, Leather,Chest,Leather, Leather,Leather,Leather},
     "Use it in hand. Contents stay inside."},
    {0,"Armor / Column 12 / Down 3",Workshop,Wand,1,0, {Blank,Gold,Pearl, Blank,Stick,Gold, Stick,Blank,Blank},
     "Use it on a block to copy that side."},
    {0,"Armor / Column 12 / Down 4",Workshop,MobFarm,1,0, {Glass,Glass,Glass, Alloy,Casing,Alloy, Steel,Advanced,Steel},
     "Needs a Mob Card, fuel and RF."},
    {0,"Armor / Column 12 / Down 5",Workshop,MobCard,1,0, {Blank,String,Blank, Leather,Basic,Leather, Blank,String,Blank},
     "Carry it and kill a mob to fill it."},

    {0,"Armor / Column 12 / Down 9",Workshop,StoneWand,1,0, {Blank,Cobble,Cobble, Blank,Stick,Cobble, Stick,Blank,Blank},
     "Copies up to 3x3 from your bag."},

    {Q_STEEL_CASING,WORKSHOP_DOWN(5),Parts,Casing,1,0, {Steel,Glass,Steel, Glass,Osmium,Glass, Steel,Glass,Steel}},
    {Q_ADV_CIRCUIT,WORKSHOP_DOWN(6),Parts,Advanced,1,0, {Alloy,Basic,Alloy}},
    upgrade(WORKSHOP_UP(23),Speed,OsDust,Q_SPEED),
    upgrade(WORKSHOP_UP(22),Energy,GoldDust,Q_ENERGY),
    upgrade(WORKSHOP_UP(21),Muffler,SteelDust,Q_POWER_STEEL,"Four of these silence a machine."),
    {Q_OSMIUM_BLOCK,"Decorations / Column 2 / Up 2",Parts,OsBlock,1,0, {Osmium,Osmium,Osmium, Osmium,Osmium,Osmium, Osmium,Osmium,Osmium}},
    {Q_OSMIUM_BLOCK,"Decorations / Column 12 / Up 3",Parts,Osmium,9,0, {OsBlock},"Unpack a block. For ingots, smelt ore."},
    {Q_OSMIUM_BLOCK,"Decorations / Column 2 / Up 3",Parts,SteelBlock,1,0, {Steel,Steel,Steel, Steel,Steel,Steel, Steel,Steel,Steel},"It unpacks into nine again."},

    {Q_PIPE|Q_STORAGE_CRAFT,"Transport / Column 8",Pipes,ItemPipe,8,0, {Iron,Glass,Iron}},
    {Q_EXTRACT,"Transport / Column 9",Pipes,Extract,1,1, {ItemPipe,Redstone,Iron}},
    {Q_FILTER,"Transport / Column 8 / Down 1",Pipes,Filter,1,0, {Extract,Redstone}},
    pipe("Transport / Column 8 / Down 2",RfPipe,Redstone,Q_RF_PIPE),
    pipe("Transport / Column 8 / Down 3",FluidPipe,Bucket,Q_FLUID_PIPE),
    pipe("Transport / Column 8 / Up 3",GasPipe,Gold,Q_GAS_PIPE),
    pipe("Transport / Column 8 / Up 2",Universal,Diamond,Q_UNIVERSAL),
    {Q_WRENCH,WORKSHOP_UP(2),Pipes,Wrench,1,0, {Iron,Blank,Iron, Blank,Redstone,Blank, Blank,Iron,Blank}},

    {Q_CONTROLLER,"Transport / Column 10",Storage,Controller,1,0, {Iron,Redstone,Iron, Redstone,Gold,Redstone, Iron,Redstone,Iron},
     "Stores up to 8,000 mB of each gas."},
    {Q_CABLE,"Transport / Column 11",Storage,Cable,8,0, {Glass,Redstone,Glass}},
    {Q_GRID,"Transport / Column 12",Storage,Grid,1,0, {Glass,Glass,Glass, Redstone,Table,Redstone, Iron,Iron,Iron}},
    {Q_IMPORTER,"Inventory / Transport / Column 7",Storage,Importer,1,1, {Cable,Hopper}},
    {Q_EXPORTER,"Inventory / Transport / Column 8",Storage,Exporter,1,1, {Cable,Dropper}},
    {Q_DRIVE,"Armor / Column 6",Storage,Drive,1,0, {Iron,Redstone,Iron, Iron,Chest,Iron, Iron,Redstone,Iron}},
    disk("Armor / Column 7",Disk1,Iron),
    disk("Armor / Column 8",Disk4,Gold),
    disk("Armor / Column 9",Disk16,Diamond),
    disk("Armor / Column 10",Disk64,Emerald),
    {Q_REMOTE,"Armor / Column 11",Storage,Wireless,1,0, {Iron,Pearl,Iron, Iron,Grid,Iron, Iron,Redstone,Iron}},

    {Q_BIO_GEN,WORKSHOP_DOWN(9),Power,BioGen,1,0, {Redstone,BioFuel,Redstone, Iron,Furnace,Iron, Iron,Basic,Iron}},
    {Q_GAS_POWER,WORKSHOP_DOWN(15),Power,Burner,1,0, {Alloy,Advanced,Alloy, Glass,Heat,Glass, Alloy,Advanced,Alloy}},
    {0,"Armor / Column 12 / Down 6",Power,Solar,1,0, {Glass,Glass,Glass, Redstone,Basic,Redstone, Iron,Steel,Iron},
     "8 FE/t by day. Needs open sky."},
    {0,"Armor / Column 12 / Down 7",Power,Solar2,1,0, {Solar,Casing,Solar},
     "32 FE/t by day. Needs open sky."},
    {0,"Armor / Column 12 / Down 8",Power,Solar3,1,0, {Solar2,Advanced,Solar2},
     "128 FE/t by day. Needs open sky."},
    {0,"Armor / Column 12 / Down 10",Power,Solar4,1,0, {Solar3,TitaniumBlock,Solar3},
     "512 FE/t by day. Needs open sky."},
    {0,"Armor / Column 12 / Down 11",Power,StarPanel,1,0, {Blank,StarCore,Blank, Blank,Solar4,Blank},
     "1,024 FE/t, day and night."},
    machine(WORKSHOP_UP(14),Power,Cube1,Casing,Steel,Q_CHARGE),
    tier(WORKSHOP_UP(13),Power,Cube2,Cube1,Alloy,Q_CHARGE),
    tier(WORKSHOP_UP(12),Power,Cube3,Cube2,Strong,Q_CHARGE),
    tier(WORKSHOP_UP(11),Power,Cube4,Cube3,RichGem,Q_WIRELESS),

    {Q_SEPARATOR,WORKSHOP_DOWN(14),Chemistry,Separator,1,0, {Iron,Basic,Iron, Glass,Casing,Glass, Iron,Basic,Iron},
     "Needs RF, water and a gas connection."},
    chamber(WORKSHOP_UP(5),Reaction,Glass,Piston,Q_REACTION|Q_SUBSTRATE),
    {Q_WATER_TANK,WORKSHOP_UP(4),Chemistry,WaterTank,1,0, {Iron,Glass,Iron, Glass,Blank,Glass, Iron,Glass,Iron},
     "Run Fluid Pipes straight to the tank."},
    {Q_GAS_TANK,WORKSHOP_UP(3),Chemistry,GasTank,1,0, {Steel,Glass,Steel, Glass,Basic,Glass, Steel,Glass,Steel},
     "Called Chemical Tank in the world."},
    {Q_SINK,"Transport / Column 8 / Up 1",Chemistry,Sink,1,0, {Glass,Bucket,Glass, Iron,Iron,Iron},
     "Supplies water by touch or Fluid Pipe."},
    {Q_CLOCHE,"Armor / Column 12",Chemistry,Cloche,1,0, {Glass,Glass,Glass, Glass,Basic,Glass, Steel,Bucket,Steel},
     "Add a plant, water and 8 FE/t."},
    chamber(WORKSHOP_UP(10),Purify,Steel,Glass,Q_CLUMP),
    chamber(WORKSHOP_UP(6),Inject,Substrate,Clump,Q_SHARD),
    chamber(WORKSHOP_UP(9),Dissolve,Steel,Shard,Q_DISSOLVE),
    chamber(WORKSHOP_UP(8),Washer,Steel,Bucket,Q_WASHER),
    chamber(WORKSHOP_UP(7),Grow,Steel,RichGem,Q_CRYSTAL),

    machine(WORKSHOP_DOWN(16),Factories,Enrich1,Enrich,Osmium,Q_FACTORY),
    tier(WORKSHOP_DOWN(17),Factories,Enrich2,Enrich1,Alloy,Q_FACTORY),
    tier(WORKSHOP_DOWN(18),Factories,Enrich3,Enrich2,Strong,Q_FACTORY),
    machine(WORKSHOP_DOWN(19),Factories,Crush1,Crusher,Osmium,Q_FACTORY),
    tier(WORKSHOP_DOWN(20),Factories,Crush2,Crush1,Alloy,Q_FACTORY),
    tier(WORKSHOP_DOWN(21),Factories,Crush3,Crush2,Strong,Q_FACTORY),
    machine(WORKSHOP_DOWN(22),Factories,Smelt1,Smelter,Osmium,Q_FACTORY),
    tier(WORKSHOP_DOWN(23),Factories,Smelt2,Smelt1,Alloy,Q_FACTORY),
    tier(WORKSHOP_UP(24),Factories,Smelt3,Smelt2,Strong,Q_FACTORY),

    {Q_BUILDER,WORKSHOP_UP(17),Industry,Builder,1,0, {Substrate,Advanced,Substrate, Piston,Casing,Piston, Substrate,Advanced,Substrate}},
    {Q_DIG,WORKSHOP_UP(15),Industry,Card,1,0, {Glass,Glass,Glass, Redstone,Basic,Redstone, Glass,Glass,Glass}},
    {Q_REACTOR,WORKSHOP_UP(18),Industry,Reactor,1,0, {Strong,Advanced,Strong, Crystal,Casing,Crystal, Strong,Advanced,Strong}},
    {Q_REACTOR_SHELL,WORKSHOP_UP(19),Industry,Shell,6,0, {Steel,Glass,Steel, Glass,Iron,Glass, Steel,Glass,Steel}},
    {Q_BURN,WORKSHOP_UP(20),Industry,Uranium,1,0, {OsDust,RichGem,OsDust}},
    {Q_CORE,WORKSHOP_UP(16),Industry,Barrel,1,0, {Steel,Steel,Steel, Steel,Blank,Steel, Steel,Basic,Steel}},

    equipment(15,"Armor / Helmet",Helmet,DHelmet,Crystal),
    equipment(16,"Armor / Chestplate",Body,DBody),
    equipment(17,"Armor / Leggings",Legs,DLegs,Substrate),
    equipment(18,"Armor / Boots",Boots,DBoots,Feather),
    equipment(19,"Tools and Weapons / Pickaxe",Pick,DPick),
    equipment(20,"Tools and Weapons / Sword",Blade,DSword),
    {Q_GRAVITY|Q_FLIGHT,"Armor / Chestplate / Up 1",Gear,Unit,1,0, {Strong,StarCore,Strong, Core,Cube3,Core, Substrate,Blank,Substrate}},

    {0,"Food / Column 1",Kitchen,Board,1,0, {Iron,Blank,Blank, Planks,Planks},"Press L on it: dough, pasta, salads."},
    {0,"Food / Column 1",Kitchen,Stove,1,0, {Brick,Brick,Brick, Brick,Furnace,Brick},"Press L on it. Needs no fuel."},
    {0,"Food / Column 1",Kitchen,Pot,1,0, {Iron,Bowl,Iron, Blank,Iron,Blank},"Put it on top of a stove."},
    {0,"Tools and Weapons / Pickaxe",Kitchen,Smeltery,1,0, {Brick,Brick,Brick, Brick,Bucket,Brick, Brick,Brick,Brick},"Put it on lava. It casts tool parts."},
    {0,"Tools and Weapons / Pickaxe",Kitchen,Forge,1,0, {Iron,Iron,Iron, Planks,Planks,Planks},"Joins tool parts. Mends tools."},

    {0,"Transport / Minecart",Space,Rocket,1,0, {Blank,Glass,Blank, Casing,Advanced,Casing, SteelBlock,Furnace,SteelBlock},"Flies on Rocket Fuel."},
    {0,WORKSHOP_UP(1),Space,Oven,1,0, {OvenBricks,Titanium,OvenBricks, Titanium,Furnace,Titanium, OvenBricks,Titanium,OvenBricks},
     "8 seconds, and one block small."},
    {0,WORKSHOP_UP(1),Space,MeltBricks,9,0, {Brick,Gravel,Brick, Gravel,Steel,Gravel, Brick,Gravel,Brick},"26 of them make a Big Smeltery."},
    {0,WORKSHOP_UP(1),Space,BigSmeltery,1,0, {Steel,Alloy,Steel, Alloy,Smeltery,Alloy, Steel,Alloy,Steel},"Metals melt into one tank and mix."},
    {0,"Armor / Column 12 / Down 13",Space,RocketFuel,1,0, {BioFuel,Substrate,BioFuel, BioFuel,Coke,BioFuel, BioFuel,Steel,BioFuel},"One to the Moon, two to Mars."},
    {0,"Armor / Chestplate",Space,Elytra,1,0, {Titanium,Diamond,Titanium, Titanium,Leather,Titanium, Feather,Blank,Feather},"Jump, then jump again to glide."},
    {0,"Decorations / Column 2 / Up 1",Space,TitaniumBlock,1,0, {Titanium,Titanium,Titanium, Titanium,Titanium,Titanium, Titanium,Titanium,Titanium},"It unpacks into nine again."},
    {0,"Armor / Column 12 / Down 12",Space,Drill,1,0, {Steel,Advanced,Steel, Titanium,Piston,Titanium, Crystal,Steel,Crystal},
     "Moon or Mars, a panel beside it."},
    {0,"Decorations / Column 12 / Up 1",Space,BigTorch,1,0, {Torch,Coke,Torch, Torch,Steel,Torch, Blank,Steel,Blank},"No monsters appear around it."},
    {0,"Decorations / Column 12 / Up 5",Space,BlazeRod,1,0, {Ember,Blank,Blank, Stick},"No Nether needed."},
    armor("Armor / Helmet",TiHelmet,Titanium,0,"Wear all four to run faster."),
    armor("Armor / Chestplate",TiBody,Titanium,1,"Wear all four to run faster."),
    armor("Armor / Leggings",TiLegs,Titanium,2,"Wear all four to run faster."),
    armor("Armor / Boots",TiBoots,Titanium,3,"Wear all four to run faster."),
    armor("Armor / Helmet",MarsHelmet,MarsSteel,0,"Wear all four: fire cannot hurt you."),
    armor("Armor / Chestplate",MarsBody,MarsSteel,1,"Wear all four: fire cannot hurt you."),
    armor("Armor / Leggings",MarsLegs,MarsSteel,2,"Wear all four: fire cannot hurt you."),
    armor("Armor / Boots",MarsBoots,MarsSteel,3,"Wear all four: fire cannot hurt you."),

    // Open a missing vanilla part directly from the parent card.
    {0,"Inventory / Structures",Vanilla,Table,1,0, {Planks,Planks,Blank, Planks,Planks}},
    {0,"Inventory",Vanilla,Stick,4,0, {Planks,Blank,Blank, Planks}},
    {0,"Structures",Vanilla,Furnace,1,0, {Cobble,Cobble,Cobble, Cobble,Blank,Cobble, Cobble,Cobble,Cobble}},
    {0,"Structures",Vanilla,Chest,1,0, {Planks,Planks,Planks, Planks,Blank,Planks, Planks,Planks,Planks}},
    {0,"Tools and Weapons",Vanilla,Bucket,1,0, {Iron,Blank,Iron, Blank,Iron}},
    {0,"Mechanisms",Vanilla,Piston,1,0, {Planks,Planks,Planks, Cobble,Iron,Cobble, Cobble,Redstone,Cobble}},
    {0,"Mechanisms",Vanilla,Hopper,1,0, {Iron,Blank,Iron, Iron,Chest,Iron, Blank,Iron}},
    {0,"Mechanisms",Vanilla,Dropper,1,0, {Cobble,Cobble,Cobble, Cobble,Blank,Cobble, Cobble,Redstone,Cobble}},
    {0,"Tools and Weapons / Pickaxe",Vanilla,DPick,1,0, {Diamond,Diamond,Diamond, Blank,Stick,Blank, Blank,Stick,Blank}},
    {0,"Tools and Weapons / Sword",Vanilla,DSword,1,0, {Diamond,Blank,Blank, Diamond,Blank,Blank, Stick}},
    {0,"Armor / Helmet",Vanilla,DHelmet,1,0, {Diamond,Diamond,Diamond, Diamond,Blank,Diamond}},
    {0,"Armor / Chestplate",Vanilla,DBody,1,0, {Diamond,Blank,Diamond, Diamond,Diamond,Diamond, Diamond,Diamond,Diamond}},
    {0,"Armor / Leggings",Vanilla,DLegs,1,0, {Diamond,Diamond,Diamond, Diamond,Blank,Diamond, Diamond,Blank,Diamond}},
    {0,"Armor / Boots",Vanilla,DBoots,1,0, {Diamond,Blank,Diamond, Diamond,Blank,Diamond}}
};
#undef WORKSHOP_DOWN
#undef WORKSHOP_UP

// Examples for materials that must be produced in the world. Use whole
// batches from empty reserves. The hint on the parent card stays concise.
constexpr WorkshopSupply supply(Item item, uint16_t amount = 1, uint8_t batches = 1)
{
    return {item,batches,amount};
}
// A guide can show the complete job it describes. The catalogue still
// opens with one run and linked ingredients quote the remaining shortfall.
constexpr WorkshopLayout face(WorkshopFace kind, WorkshopMarks guides = 0,
                              uint8_t runs = 1, Item extra = Blank, Item returned = Blank)
{
    return {uint8_t(kind), extra, runs, returned, guides};
}

// The same six operations work for all three metals. These helpers keep
// the costs and the order of the follow-up steps consistent.
constexpr WorkshopProcess dissolve(Item slurry, Item ore)
{
    return {slurry,Dissolve,5,{supply(ore),supply(Hydrogen,80),supply(Oxygen,40)},
            "Run a Separator on water and power. Connect both gases to Dissolution and put ore in its centre. Send all five slurry to the Chemical Washer.",
            "One ore needs 80 mB hydrogen and 40 mB oxygen. A Universal Pipe carries both gases.", face(FACE_DISSOLVE,slurry == OsSlurry ? Q_DISSOLVE : 0)};
}
constexpr WorkshopProcess wash(Item clean, Item slurry)
{
    return {clean,Washer,1,{supply(slurry),supply(Water,100)},
            "Connect power and water. Put slurry in the centre. Move each clean slurry into a powered Crystallizer.",
            "A Sink or source beside the Washer supplies water. Five washes use 500 mB from a tank.", face(FACE_WASH,clean == OsClean ? Q_WASHER : 0,5)};
}
constexpr WorkshopProcess crystallize(Item crystal, Item clean)
{
    return {crystal,Grow,1,{supply(clean)},
            "Put clean slurry in the Crystallizer. Each crystal makes one shard in Chemical Injection. Feed shards to Purification for clumps.",
            "Keep two osmium crystals each for the reactor, the helmet and a Space Drill. Process the rest for ingots.", face(FACE_FILTER,crystal == Crystal ? Q_CRYSTAL : 0,5)};
}
constexpr WorkshopProcess inject(Item shard, Item ore)
{
    return {shard,Inject,4,{supply(ore),supply(Hydrogen,40)},
            "Connect power and hydrogen. Put ore in the centre of Chemical Injection for four shards. A crystal makes one shard here instead.",
            "Keep two osmium shards for Dissolution. Feed the rest to Purification with oxygen.", face(FACE_HYDROGEN,shard == Shard ? Q_SHARD : 0)};
}
constexpr WorkshopProcess purify(Item clump, Item ore)
{
    return {clump,Purify,3,{supply(ore),supply(Oxygen,20)},
            "Supply power and oxygen. Put ore in the centre of the Purification Chamber. You can also use one shard to make one clump.",
            "Save two osmium clumps for Chemical Injection. Crush extra clumps into dirty dust.", face(FACE_OXYGEN,clump == Clump ? Q_CLUMP : 0)};
}
constexpr WorkshopProcess crushClump(Item dust, Item clump)
{
    return {dust,Crusher,1,{supply(clump)},
            "Put a clump in the centre of the Crusher. Run the dirty dust through an Enrichment Chamber. Smelt the clean dust for an ingot.",
            "Raw ore determines your yield. Keep every piece together through the later machines.", face(FACE_FUEL)};
}

// Both gas views use the very same split. Connecting to a gas consumer
// selects the relevant output, so its shortfall sets the water budget.
constexpr WorkshopProcess splitGas(Item gas)
{
    return {gas,Separator,uint8_t(gas == Hydrogen ? 2 : 1),{supply(Water)},
            "Power the Separator. Place a Sink or water source beside it or add a water bucket. Each 1 mB makes 2 mB hydrogen and 1 mB oxygen together.",
            "Pipe gas to a Gas Tank or controller. With a burner attached, start a job to request gas.",
            face(FACE_SEPARATOR,gas == Hydrogen ? Q_SEPARATOR : 0,1,WaterBucket,Bucket)};
}

// The read-only Processing group is alphabetical. No extra table slots.
static constexpr WorkshopProcess processes[] = {
    {Basic,Infuser,1, {supply(Osmium),supply(Redstone,2)},
     "Smelt osmium ore. Put redstone on the left of the Infuser and osmium ingots in the centre. Each circuit uses 20 redstone points.",
     "Save your first two circuits for the Enrichment Chamber. Enriched Redstone makes four circuits.", face(FACE_REDSTONE,Q_INFUSER | Q_CIRCUIT,2)},
    {BioFuel,Crusher,4, {supply(Wheat)},
     "Wheat or a pumpkin gives 4 Bio Fuel. Carrots, potatoes, beetroot, cane, cactus, apples and saplings give 2.",
     "Melon slices, leaves and all seeds give 1. Save eight Bio Fuel for four Substrate.", face(FACE_FUEL,Q_BIO,2)},
    {Coke,OvenBricks,1, {supply(Coal)},
     "Put up to 3 regular coal in the centre. Take the Coal Coke from the right after 90 seconds.",
     "For your first steel, move the coke to the left and put iron in the centre.", face(FACE_COKE,Q_OVEN)},
    {Core,Barrel,1, {supply(Waste)},
     "Collect waste from a working reactor. Put it in the barrel or let storage supply it. Wait 60 seconds per core. Several barrels can run together.",
     "Save eight cores for the full suit, both Meka tools and the flight module.", face(FACE_BARREL,Q_CORE)},
    {Carbon,Enrich,1, {supply(Coal)},
     "Put coal or charcoal in a powered Enrichment Chamber. Feed the result into the left slot of the Infuser for 80 carbon points.",
     "Making steel uses 10 points for each of two passes. One Enriched Carbon covers four steel.", face(FACE_FUEL,Q_ENRICH)},
    {RichGem,Enrich,1, {supply(Diamond)},
     "Use a diamond in the centre of the chamber. An Enriched Diamond holds 80 infusion points. Store it for your next machine or use it in an Infuser.",
     "Keep two for the Crystallizer. Each spare diamond can reinforce four alloys after enrichment.", face(FACE_FUEL)},
    {RichIron,Infuser,1, {supply(Iron),supply(Coal)},
     "Put coal on the left and iron in the centre. The first pass uses 10 carbon. Feed the result back through with more carbon for Steel Dust.",
     "Coal Coke supplies 40 carbon. Enriched Carbon supplies 80. Unused points stay in the Infuser.", face(FACE_CARBON)},
    {RichRed,Enrich,1, {supply(Redstone)},
     "Put redstone into a powered Enrichment Chamber. Feed the result into the left slot of the Infuser for 80 redstone points.",
     "Spend 10 points on iron for an Infused Alloy or 20 on osmium for a Basic Control Circuit.", face(FACE_FUEL)},
    {Fuel,Enrich,2, {supply(Uranium)},
     "Put Uranium Ore in the powered chamber. Feed Fissile Fuel into a cooled Fission Reactor. A reactor linked to storage can take it automatically.",
     "One fuel makes six waste. The full Meka kit takes eight, so one ore is enough.", face(FACE_FUEL)},
    wash(AuClean,AuSlurry),
    purify(AuClump,GoldOre),
    crystallize(AuCrystal,AuClean),
    crushClump(AuDirty,AuClump),
    {GoldDust,Enrich,2, {supply(GoldOre)},
     "Mine gold with an iron pickaxe or better. Put the ore in the centre of the chamber. Keep at least 1 dust for an Energy Upgrade.",
     "Out of ore? Crush a gold ingot for 1 Gold Dust.", face(FACE_FUEL,Q_ENERGY)},
    inject(AuShard,GoldOre),
    dissolve(AuSlurry,GoldOre),
    splitGas(Hydrogen),
    {Alloy,Infuser,1, {supply(Iron),supply(Redstone)},
     "Put redstone on the left, then iron in the centre. Each alloy uses 10 redstone points. Check your network chest for the result.",
     "An Enrichment Chamber turns one redstone into enough material for eight alloys.", face(FACE_REDSTONE,Q_ADV_CIRCUIT,2)},
    wash(FeClean,FeSlurry),
    purify(FeClump,IronOre),
    crystallize(FeCrystal,FeClean),
    crushClump(FeDirty,FeClump),
    {IronDust,Enrich,2, {supply(IronOre)},
     "Put raw iron ore in a powered Enrichment Chamber for two dust. Smelt each dust in a furnace or Energized Smelter.",
     "A Crusher turns a spare iron ingot back into one dust. Enrichment also cleans dirty dust.", face(FACE_FUEL,Q_DOUBLE)},
    inject(FeShard,IronOre),
    dissolve(FeSlurry,IronOre),
    {Waste,Reactor,6, {supply(Fuel),supply(Water,1000)},
     "Form the shell. Add water before fuel. Cubes and machines take its power, 1,920,000 FE in 30 seconds. Send waste to a Waste Barrel.",
     "A water source in the core replaces the bucket. Collect the empty bucket on the left.", face(FACE_REACTOR,Q_REACTOR | Q_BURN,1,WaterBucket)},
    wash(OsClean,OsSlurry),
    purify(Clump,OsOre),
    crystallize(Crystal,OsClean),
    crushClump(OsDirty,Clump),
    {OsDust,Enrich,2, {supply(OsOre)},
     "Mine osmium below Y60 in fresh terrain. Put the raw ore in the centre of a powered chamber. Save the dust for upgrades or smelt it.",
     "If you already smelted your ore, a Crusher turns 1 osmium ingot back into 1 dust.", face(FACE_FUEL,Q_SPEED)},
    inject(Shard,OsOre),
    dissolve(OsSlurry,OsOre),
    splitGas(Oxygen),
    {Strong,Infuser,1, {supply(Alloy),supply(RichGem,1,4)},
     "Infuse iron with redstone for the first alloy. Put an Enriched Diamond on the left, then the alloy in the centre. Each upgrade uses 20 points.",
     "Run a diamond through the Enrichment Chamber first. Its 80 points cover four alloys.", face(FACE_DIAMOND)},
    {SteelDust,Infuser,1, {supply(Iron),supply(Coke,1,2)},
     "Put Coal Coke on the left and iron in the centre. Put the resulting Enriched Iron back in the centre to make Steel Dust. Smelt it for steel.",
     "A Coal Coke gives 40 carbon. Each pass uses 10. The remaining points stay in the Infuser.", face(FACE_CARBON,Q_POWER_STEEL,2,RichIron)},
    {Steel,OvenBricks,1, {supply(Coal),supply(Iron)},
     "Bake up to 3 coal for 90s. Move the coke from right to left. Add iron in the centre. Take your steel after 60s.",
     "A Compact Coke Oven needs 8 seconds a pass. For cheaper steel later, see Power / Carbon.", face(FACE_COKE,Q_STEEL,3,Coke)},
    {Substrate,Reaction,1, {supply(BioFuel,2),supply(Hydrogen,100),supply(Water,100)},
     "Put Bio Fuel in the centre. Connect power, water and hydrogen. Pipe out ethylene or burn it. The left slot is an optional filter.",
     "Out of Bio Fuel? Crush one wheat for four. If the gas tank fills, burn the ethylene.", face(FACE_REACTION,Q_REACTION | Q_SUBSTRATE,4)},
    {Wheat,Cloche,1, {supply(WheatSeeds,1,0),supply(Water,100)},
     "Leave one plant in the centre with water beside it. Every farm crop grows, the Kitchen's too. So do cane, cactus and nether wart.",
     "Every harvest crushes into 4 Bio Fuel, except nether wart. Pauses at 64 of the crop or Bio Fuel in storage.", face(FACE_CLOCHE,Q_CLOCHE,2)},
};

static_assert(sizeof items / sizeof *items < 255 && sizeof recipes / sizeof *recipes < 255, "our own items and cards fit a byte");
} // namespace data
#include "workshop_index.inc"

inline WorkshopRecipes catalogue(const uint8_t *(*icon)(int,int)=nullptr, WorkshopBench *bench=nullptr)
{
    WorkshopRecipes book = {data::items, data::recipes, data::categories,
            sizeof data::items / sizeof *data::items, sizeof data::recipes / sizeof *data::recipes,
            sizeof data::categories / sizeof *data::categories, icon, bench,
            data::processes, sizeof data::processes / sizeof *data::processes, nullptr,
            sizeof data::recipes / sizeof *data::recipes, sizeof data::categories / sizeof *data::categories,
            sizeof data::items / sizeof *data::items, nullptr, nullptr, nullptr, 0, 0};
    // Plain zeroed storage: this plugin has no guard for static objects.
    enum { Items = sizeof data::items / sizeof *data::items, Entries = sizeof data::recipes / sizeof *data::recipes + sizeof data::processes / sizeof *data::processes };
    static uint16_t space[3*Items + Entries*RECIPE_KINDS];
    static WorkshopIndex index;
    if (!index.byName) index = buildIndex(book,space);
    book.index = &index;
    return book;
}
} // namespace workshop_recipes
