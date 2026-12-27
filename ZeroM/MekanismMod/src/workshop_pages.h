#pragma once
#include "../../common/include/workshop_book.h"
#include "../../common/include/zerom_blocks.h"
#include "guide_pictures.h"
#include "../include/icon_zerom_sign_water.h"
#include "../include/icon_zerom_sign_hydrogen.h"
#include "../include/icon_zerom_sign_oxygen.h"
#include "../include/icon_zerom_sign_ethylene.h"
#include "../include/icon_zerom_sign_power.h"
#include "../include/icon_zerom_sign_mob.h"
#include "../include/icon_zerom_sign_funnel.h"
#include "../include/icon_zerom_sign_grass.h"
#include "../include/icon_zerom_sign_leaves.h"
#include "../include/icon_zerom_sign_alien.h"
#include "../include/icon_zerom_sign_warden.h"
#include "../include/icon_zerom_sign_safe.h"
#include "../include/icon_zerom_tip_axe.h"
#include "../include/icon_zerom_tip_bed.h"
#include "../include/icon_zerom_tip_craft.h"
#include "../include/icon_zerom_tip_food.h"
#include "../include/icon_zerom_tip_magnet.h"
#include "../include/icon_zerom_tip_map.h"
#include "../include/icon_zerom_tip_sort.h"

static const char *const workshopChapters[] = {
    "Heat", "Storage", "Power", "Pipes", "Crops", "Ores", "Fission", "Flight", "Food", "Tools", "Beyond", "Tips"
};

// Reuse the artwork Pipez already publishes for the recipe guide. A null
// page icon asks for it without storing a pointer into another plugin.
static const uint8_t *recipeIcon(int id, int aux);
static const uint8_t *workshopNetworkIcon(WorkshopMarks mark)
{
    const uint8_t *icon = nullptr;
    if (mark == Q_REMOTE) icon = recipeIcon(1030, 0);
    else if (mark == Q_DISK) icon = recipeIcon(1020, 0);
    else {
        if (mark == Q_STORAGE_CRAFT) mark = Q_PIPE;
        for (int i = 0; i <= 13; ++i) {
            if (workshopPipeMark(i) != mark) continue;
            icon = recipeIcon(ZM_BLOCK_PIPEZ, i);
            break;
        }
    }
    return icon ? icon : ZEROM_CONFIGURATOR;
}

// Symbols for the picture steps: what is not an item.
static const uint8_t *guideSign(int id)
{
    static const uint8_t *const signs[] = {ZEROM_SIGN_WATER, ZEROM_SIGN_HYDROGEN, ZEROM_SIGN_OXYGEN, ZEROM_SIGN_ETHYLENE,
                                           ZEROM_SIGN_POWER, ZEROM_SIGN_MOB, ZEROM_SIGN_FUNNEL, ZEROM_SIGN_GRASS, ZEROM_SIGN_LEAVES, ZEROM_SIGN_ALIEN, ZEROM_SIGN_WARDEN, ZEROM_SIGN_SAFE};
    static const uint8_t *const tips[] = {ZEROM_TIP_AXE, ZEROM_TIP_BED, ZEROM_TIP_CRAFT, ZEROM_TIP_FOOD, ZEROM_TIP_MAGNET, ZEROM_TIP_MAP, ZEROM_TIP_SORT};
    static_assert(sizeof signs / sizeof *signs == GUIDE_SIGN_COUNT && sizeof tips / sizeof *tips == GUIDE_TIP_COUNT, "guide symbols");
    if (id >= GUIDE_SIGNS && id < GUIDE_SIGNS + GUIDE_SIGN_COUNT) return signs[id - GUIDE_SIGNS];
    return id >= GUIDE_TIPS && id < GUIDE_TIPS + GUIDE_TIP_COUNT ? tips[id - GUIDE_TIPS] : nullptr;
}

// Chapters keep their main route first and optional projects below it.
// Prerequisites are navigation hints. Discovery always works out of order.
static const WorkshopQuest workshopPages[] = {
    // Heat
    {Q_OVEN, 0, 0, 0, BOOK_OVEN, ZEROM_COKE_OVEN, "Oven", "Build a Coke Oven",
     "Smelt 12 clay balls into bricks. Add 12 cobblestone and 3 coal. Craft 3 batches for a solid 3x3x3 oven.",
     P_Brick "4+" P_Cobble "4+" P_Coal ">" P_OvenBricks "9\nCraft 3 batches" "\f"
     P_OvenBricks "27>" P_BigOven "\n3 layers of 9. Fill the centre",
     "Smelt 12 clay balls from a river. Try a Stone Wand for layers 2 and 3. Tap L to open."},

    {Q_STEEL, Q_OVEN, 0, 0, BOOK_ICON, ZEROM_STEEL_INGOT, "Steel", "Forge your first steel",
     "Set aside 3 more coal and 3 iron ingots. Bake the coal into coke, then heat the iron with it.",
     P_Coal "3>" P_Coke "3\nBake 3 coal in the middle" "\f"
     "[" P_Coke "3[" P_Iron "3>[" P_Steel "3\nCoal Coke left, iron in the middle" "\f"
     P_Steel "3>" P_Heat P_Infuser "\n1 for the generator, 2 for the Infuser",
     "Up to 3 per batch. Coke takes 90s, steel 60s. Smelt 5 sand for storage while you wait."},

    {Q_HEAT, Q_STEEL, 0, 0, BOOK_ICON, ZEROM_MEK_MACHINE_LIGHT_BLUE, "Generator", "Craft a Heat Generator",
     "Your first power. Osmium ore lies below Y60 in fresh terrain.",
     P_OsOre ">" P_Furnace ">" P_Osmium "\nMine osmium, then smelt it" "\f"
     P_Heat P_Controller "\nSet it against a Storage Controller" "\f"
     P_Coal ">" P_Heat ">" P_SignPower "\nBurn coal for 80 FE/t",
     "Next, open Storage and make a Controller. It shares power with connected machines."},

    {Q_STEEL_CASING, Q_HEAT, 0, 1, BOOK_CASING, ZEROM_STEEL_CASING, "Casing", "Make a Steel Casing",
     "The frame for your bigger machines. Set aside 2 steel for the Infuser first.",
     P_Casing ">" P_Enrich "\nSave it for the Enrichment Chamber" "\f"
     P_Coke ">" P_Steel "2\nShort on coal? See Power, Carbon",
     "Every machine that needs a casing uses up its own."},

    {Q_OSMIUM_BLOCK, Q_HEAT, 0, 1, BOOK_ICON, ZEROM_MEK_ORE_ORANGE, "Osmium", "Pack a Block of Osmium",
     "Nine spare ingots in one block. Keep one ingot for the Infuser.",
     P_OsOre ">" P_Furnace ">" P_Osmium "\nMine below Y60, then smelt" "\f"
     P_Osmium "9>" P_OsBlock "\nPack 9 into a block" "\f"
     P_OsBlock ">" P_Osmium "9\nUnpack it in Quick Craft, Parts",
     "Steel packs the same way. Need your first osmium? Smelt ore."},

    // Storage
    {Q_CONTROLLER, 0, 1, 0, BOOK_CONTROLLER, nullptr, "Controller", "Make a Storage Controller",
     "Set a Controller against a chest. Connect a Heat Generator for machines. Storage works without power.",
     P_Iron "3>" P_Chest "\nPut 3 iron in the chest" "\f"
     P_Controller ">" P_Iron "3\nUse it empty-handed to see them",
     "Within 8 blocks of the controller, Quick Craft uses your bag first, then storage."},

    {Q_CABLE, Q_CONTROLLER, 1, 0, BOOK_CABLE, nullptr, "Cable", "Extend storage with cables",
     "Lead a line from the controller to more chests.",
     P_Cable P_Chest "\nSet a chest beside any cable" "\f"
     P_Cable P_Infuser P_SignPower "\nMachines on a cable share its power",
     "In an older world, use a cable once to find the network again."},

    {Q_GRID, Q_CONTROLLER | Q_CABLE, 1, 0, BOOK_GRID, nullptr, "Grid", "Craft a Storage Grid",
     "All your chests on one screen. Press Down for storage projects.",
     P_Cable P_Grid "\nPlace it on a cable, open it empty-handed" "\f"
     P_Grid "{Stick}\nRight stick: scroll and sort",
     "Rename paper to Iron at an anvil. Use it on the Grid to find items with iron in the name."},

    {Q_DRIVE, Q_CABLE, 1, 1, BOOK_DRIVE, nullptr, "Drive", "Make a Disk Drive",
     "Holds up to 9 Storage Disks. One drive replaces a room full of chests.",
     P_Cable P_Drive "\nPlace it against a cable" "\f"
     P_Disk1 ">" P_Drive "\nPut disks in and close it",
     "The drive pauses while you move disks. Take them out before you move the drive."},

    {Q_DISK, Q_DRIVE, 1, 1, BOOK_DISK, nullptr, "Disks", "Make a Storage Disk",
     "Works in a connected Disk Drive. Any size will do.",
     P_Diamond ">" P_Disk16 "\nA finer gem in the middle holds more" "\f"
     P_Disk1 ">" P_Drive ">" P_Grid "\nIts room shows up in the Grid",
     "Disks keep their contents. Store named or enchanted items in a chest."},

    {Q_IMPORTER, Q_CABLE, 1, 1, BOOK_IMPORT, nullptr, "Import", "Make a Storage Importer",
     "Empties a delivery chest into your network.",
     P_Cable "+" P_Hopper ">" P_Importer "\nJoin them in your bag" "\f"
     P_Cobble ">" P_Importer ">" P_Grid "\nWhat you put in lands in storage",
     "Moves up to 8 items at a time. Beside a furnace it takes only the result."},

    {Q_EXPORTER, Q_CABLE, 1, 1, BOOK_EXPORT, nullptr, "Export", "Make a Storage Exporter",
     "Keeps a supply chest full from your network.",
     P_Cable "+" P_Dropper ">" P_Exporter "\nJoin them in your bag" "\f"
     P_Iron "1>" P_Exporter ">" P_Iron "64\nLeave 1 as a sample, more will come",
     "An empty chest asks for nothing. Keep Importers away or they send it all back."},

    {Q_STORAGE_CRAFT, Q_GRID, 1, 1, BOOK_CRAFT, nullptr, "Craft", "Craft on a wired Grid",
     "Press Triangle for Item Pipes. Make one batch, then let the Grid make more.",
     P_Iron "2" P_Glass "1>" P_Chest "\nStore 2 iron and 1 glass" "\f"
     P_ItemPipe ">" P_Grid ">" P_ItemPipe "8\nUse a pipe on the Grid. You keep it",
     "Or put iron, glass, iron in a row in a dropper below the table. Use a stick on the Grid."},

    {Q_REMOTE, Q_GRID, 1, 1, BOOK_REMOTE, nullptr, "Remote", "Use a Wireless Grid",
     "Your storage in your pocket, in every dimension.",
     P_Wireless "{L}" P_Controller "\nUse it on the controller to link" "\f"
     P_Wireless "{L}!" P_Grid "\nAim at the sky and use it anywhere",
     "Keep your wired Grid for crafting. If you move the controller, link the handheld one again."},

    // Power
    {Q_INFUSER, Q_CONTROLLER, 2, 0, BOOK_WIRING, ZEROM_MEK_MACHINE_YELLOW, "Infuser", "Craft a Metallurgic Infuser",
     "Mixes metal with redstone, carbon or diamond.",
     P_Coal ">" P_Heat ">" P_SignPower "\nFuel the generator" "\f"
     "[" P_Redstone "[" P_Osmium ">[" P_Basic "\nRedstone left, metal in the middle",
     "Missing your output? The network puts finished items into the chest."},

    {Q_CIRCUIT, Q_INFUSER, 2, 0, BOOK_ICON, ZEROM_BASIC_CIRCUIT, "Circuit", "Make a Basic Control Circuit",
     "Nearly every machine needs one. Make 2 now for the next machine.",
     "[" P_Redstone "2[" P_Osmium ">[" P_Basic "\nRedstone left, osmium in the middle" "\f"
     "[" P_Redstone "1[" P_Iron ">[" P_Alloy "\nWith iron you get Infused Alloy" "\f"
     P_Alloy "+" P_Basic "+" P_Alloy "\nTogether: an Advanced Circuit",
     "Press Square here for the Infuser slots. Press Triangle for the machine recipe."},

    {Q_ENRICH, Q_CIRCUIT, 2, 0, BOOK_CHAMBER, ZEROM_MEK_MACHINE_WHITE, "Chamber", "Build an Enrichment Chamber",
     "Doubles your ore and enriches coal, redstone and diamonds.",
     "[][" P_Coal ">[" P_Carbon "\nCoal in the middle is enriched" "\f"
     "[" P_Coal "[" P_IronOre ">[" P_IronDust "2\nCoal on the left is fuel, put it there by hand",
     "One Enriched Carbon makes 4 steel. One Enriched Redstone makes 4 circuits."},

    {Q_DOUBLE, Q_ENRICH, 2, 0, BOOK_ICON, ZEROM_IRON_DUST, "2x yield", "Double your first ore",
     "Raw iron, gold and osmium all give two dust each.",
     P_IronOre ">" P_Enrich ">" P_IronDust "2\nOne ore gives 2 dust" "\f"
     P_IronDust ">" P_Furnace ">" P_Iron "\nSmelt each dust" "\f"
     P_SignFunnel P_IronOre "\nA sample in a filter slot keeps ore coming",
     "Keep 3 raw osmium ore in your inventory for chemistry."},

    {Q_POWER_STEEL, Q_INFUSER, 2, 1, BOOK_ICON, ZEROM_STEEL_DUST, "Carbon", "Infuse your first Steel Dust",
     "Stretch your coal: one Coal Coke makes 2 steel this way.",
     "[" P_Coke "[" P_Iron "2>[" P_RichIron "2\nCoal Coke left, iron in the middle" "\f"
     "[][" P_RichIron "2>[" P_SteelDust "2\nSend it through once more" "\f"
     P_SteelDust ">" P_Furnace ">" P_Steel "\nSmelt the dust",
     "Enriched Carbon goes twice as far: 4 steel from one."},

    {Q_ADV_CIRCUIT, Q_CIRCUIT, 2, 1, BOOK_ICON, ZEROM_ADVANCED_CIRCUIT, "Advanced", "Make an Advanced Circuit",
     "For the Builder, chemistry machines and Energy Cubes.",
     "[" P_Redstone "1[" P_Iron ">[" P_Alloy "\nMake 2 Infused Alloys" "\f"
     P_Alloy "+" P_Basic "+" P_Alloy "\nOne on each side of a circuit" "\f"
     P_Advanced ">" P_Builder P_Cube2 "\nMake several, you will need them",
     "An Enrichment Chamber turns 1 redstone into enough for 4 Basic Circuits."},

    {Q_SMELTER, Q_CIRCUIT, 2, 1, BOOK_ICON, ZEROM_MEK_MACHINE_MAGENTA, "Smelter", "Craft an Energized Smelter",
     "A furnace that runs on power.",
     P_IronDust ">" P_Smelter ">" P_Iron "\nNo coal needed" "\f"
     P_SignFunnel P_IronDust "\nA sample in a filter slot keeps dust coming" "\f"
     P_Smelter ">" P_Chest "\nThe iron lands in storage",
     "With an Enrichment Chamber, 1 ore becomes 2 ingots. Save some raw ore for later."},

    {Q_SPEED, Q_ENRICH, 2, 1, BOOK_UPGRADES, ZEROM_SPEED_UPGRADE, "Speed", "Craft a Speed Upgrade",
     "Faster machines. Osmium Dust comes from the Enrichment Chamber.",
     P_Speed "{L}" P_Enrich "\nHold it and use it on a machine" "\f"
     P_Speed "8" P_SignPower "\nUp to 8. Faster, but hungrier",
     "Running out of power? Add Energy Upgrades or a better generator first."},

    {Q_ENERGY, Q_ENRICH, 2, 1, BOOK_UPGRADES, ZEROM_ENERGY_UPGRADE, "Energy", "Craft an Energy Upgrade",
     "Cheaper machines. Gold Dust comes from the Enrichment Chamber.",
     P_Energy "{L}" P_Enrich "\nHold it and use it on a machine" "\f"
     P_Energy "8" P_SignPower "\nUp to 8. Cheaper to run, stores more",
     "Start with the machines that run most often."},

    {Q_FACTORY, Q_ENRICH, 2, 1, BOOK_ICON, ZEROM_MEK_MACHINE_LIME, "Factory", "Run a factory",
     "Several items at once. Upgrade a chamber, Crusher or Smelter.",
     P_Enrich ">" P_Enrich1 "\nUpgrade the machine you have" "\f"
     P_Enrich1 "3 " P_Enrich2 "5 " P_Enrich3 "7\n3, 5 or 7 lanes share the work" "\f"
     P_IronOre ">" P_Enrich1 ">" P_Chest "\nFill the top row, results go to storage",
     "Power running low? Feed the network before adding lanes. Energy Upgrades lower the cost."},

    // Pipes
    {Q_PIPE, Q_CONTROLLER, 3, 0, BOOK_ICON, nullptr, "Item Pipe", "Make your first Item Pipes",
     "Carry items from one chest to another.",
     P_Chest P_ItemPipe P_Chest "\nJoin 2 chests, away from storage" "\f"
     P_Cobble "16>" P_Chest "\nFill the first one" "\f"
     P_Wrench ">" P_ItemPipe "\nThe next page starts the flow",
     "Pipes connect on all six faces. A machine also needs power from a generator or cube."},

    {Q_WRENCH, Q_PIPE, 3, 0, BOOK_PIPES, ZEROM_CONFIGURATOR, "Wrench", "Craft a Configurator",
     "Chooses which chest gives and which one takes.",
     P_Wrench "{L}" P_ItemPipe "\nUse it on the pipe by the first chest" "\f"
     P_Chest ">" P_ItemPipe ">" P_Chest "\nSet that side to Pull, leave the other on Push",
     "Use the tool directly on a machine face to cycle item, power, fluid and gas settings."},

    {Q_UNIVERSAL, Q_CONTROLLER, 3, 0, BOOK_CHANNELS, nullptr, "Universal", "Craft Universal Pipes",
     "One line for items, power, water and gas. Needs a diamond.",
     P_Controller P_Universal P_Enrich "\nOne pipe does it all" "\f"
     P_Sink P_Universal P_Separator "\nA Sink beside it adds water",
     "A mixed line passes only what each piece carries. Keep one pipe for the reactor floor."},

    {Q_EXTRACT, Q_PIPE, 3, 1, BOOK_ICON, nullptr, "Extract", "Make an Extracting Pipe",
     "A pipe that pulls on its own, without a Configurator.",
     P_ItemPipe "+" P_Redstone "+" P_Iron "\nJoin these three" "\f"
     P_Chest ">" P_Extract "\nPut it on the chest you want to empty" "\f"
     P_ItemPipe ">" P_Chest "\nItem Pipes to the other chest",
     "It moves up to 4 items at a time. Power it with redstone to pause."},

    {Q_FILTER, Q_EXTRACT, 3, 1, BOOK_FILTER, nullptr, "Filter", "Craft a Filtered Extracting Pipe",
     "Moves only the items you show it.",
     P_Extract "+" P_Redstone ">" P_Filter "\nAdd redstone" "\f"
     P_Iron ">" P_Filter ">" P_Iron "\nLeave 1 iron inside: only iron moves",
     "The sample stays in the pipe. Slot 9 takes up to 3 Speed Upgrades. Redstone pauses the line."},

    {Q_RF_PIPE, Q_CONTROLLER, 3, 1, BOOK_CHANNELS, nullptr, "RF", "Craft RF Energy Pipes",
     "Power only. For machines that should keep their output.",
     P_Cube1 P_RfPipe P_Enrich "\nFrom a cube or controller to a machine" "\f"
     P_Enrich ">" P_IronDust "\nTake the result out by hand",
     "The machine bars show stored energy in FE and its rate in FE/t."},

    {Q_FLUID_PIPE, Q_CONTROLLER, 3, 1, BOOK_CHANNELS, nullptr, "Fluid", "Craft Fluid Pipes",
     "Water only. Needs a bucket below the glass.",
     P_Sink P_FluidPipe P_Separator "\nFrom a Sink to a machine" "\f"
     P_WaterTank P_FluidPipe P_Washer "\nOr from a Fluid Tank",
     "Water freezing? Cover the source with a solid roof or make a Sink in Crops."},

    {Q_GAS_PIPE, Q_CONTROLLER, 3, 1, BOOK_CHANNELS, nullptr, "Gas", "Craft Gas Pipes",
     "Hydrogen, oxygen and ethylene. Needs a gold ingot below the glass.",
     P_Separator P_GasPipe P_GasTank "\nFrom the Separator into a tank" "\f"
     P_GasTank P_GasPipe P_Reaction "\nAnd on to your gas machines",
     "These pipes do not power machines. Use RF Energy Pipes or a Universal Pipe as well."},

    // Crops
    {Q_BIO, Q_CIRCUIT, 4, 0, BOOK_ICON, ZEROM_BIO_FUEL, "Bio Fuel", "Make Bio Fuel from crops",
     "Crush wheat, or carrots, potatoes, cane, cactus, seeds, apples and saplings.",
     P_Wheat "2>" P_Crusher ">" P_BioFuel "8\nCrush 2 wheat" "\f"
     P_BioFuel "8>" P_Substrate "\nSave the first 8 for Substrate" "\f"
     P_BioFuel ">" P_BioGen ">" P_SignPower "\nBurn the rest",
     "One Bio Fuel gives 14,000 FE in 5 seconds. As gas it gives more, see Burner."},

    {Q_SEPARATOR, Q_CIRCUIT, 4, 0, BOOK_ICON, ZEROM_MEK_MACHINE_BLACK, "Separator", "Craft an Electrolytic Separator",
     "Splits water into hydrogen and oxygen.",
     P_Sink P_Universal P_Separator "\nBring water and power" "\f"
     P_Separator ">" P_SignHydrogen P_SignOxygen "\nOut come hydrogen and oxygen" "\f"
     P_GasPipe ">" P_GasTank "\nKeep the gas in a tank",
     "Each 1 mB of water makes 2 mB hydrogen for reactions and 1 mB oxygen for purification."},

    {Q_SUBSTRATE, Q_SEPARATOR | Q_BIO, 4, 0, BOOK_ICON, ZEROM_SUBSTRATE, "Substrate", "Make your first Substrate",
     "Run the Reaction Chamber 4 times for 4 Substrate.",
     P_BioFuel "2+" P_SignWater "+" P_SignHydrogen "\nFuel, water and hydrogen" "\f"
     P_Reaction ">" P_Substrate "\nMakes one per run" "\f"
     P_Substrate "4>" P_Inject P_Builder "\nEach of these needs 4",
     "You also get ethylene, a gas you can burn. A Bio Fuel sample on the left pulls more fuel."},

    {Q_BIO_GEN, Q_BIO, 4, 1, BOOK_ICON, ZEROM_MEK_MACHINE_RED, "BioGen", "Craft a Bio-Generator",
     "Turns Bio Fuel into 140 FE/t.",
     P_BioFuel ">" P_BioGen ">" P_SignPower "\n5 seconds per item" "\f"
     P_BioGen P_Controller "\nSet it against your controller" "\f"
     P_Cloche ">" P_Crusher ">" P_BioGen "\nA Garden Cloche keeps it fed",
     "A full controller pauses the burn. Save your first 8 Bio Fuel for Substrate."},

    {Q_CLOCHE, Q_BIO, 4, 1, BOOK_ICON, ZEROM_WORKSHOP_LIME, "Cloche", "Craft a Garden Cloche",
     "Grows wheat, carrots, cane, melons and more, a harvest every 30 seconds.",
     P_WheatSeeds ">" P_Cloche ">" P_Wheat "\nOne seed is enough for good" "\f"
     P_Sink P_Cloche P_SignPower "\nWater beside it, and power" "\f"
     P_Cloche P_Crusher P_BioGen "\nSide by side, no pipes needed",
     "Start with a Heat Generator. In a storage network, leave 1 wheat in the Crusher filter."},

    {Q_REACTION, Q_BIO | Q_SEPARATOR, 4, 1, BOOK_ICON, ZEROM_MEK_GAS_GREEN, "React", "Make a Reaction Chamber",
     "Makes Substrate and burnable ethylene.",
     P_SignPower P_SignWater P_SignHydrogen "\nIt needs all three" "\f"
     P_Sink P_Reaction P_Separator "\nSink beside it, gas from a Separator" "\f"
     P_BioFuel "2>" P_Reaction ">" P_Substrate "\nBio Fuel in the middle",
     "A spare Bio Fuel on the left acts as a filter. It pulls more Bio Fuel from storage."},

    {Q_GAS_POWER, Q_SUBSTRATE, 4, 1, BOOK_ICON, ZEROM_MEK_GAS_WHITE, "Burner", "Burn your spare gas",
     "Craft a Gas-Burning Generator. Use a spare Heat Generator in its recipe.",
     P_Universal P_Burner "\nJoin it to your gas network" "\f"
     P_SignEthylene ">" P_Burner ">" P_SignPower "\nEthylene: up to 800 FE/t" "\f"
     P_SignHydrogen ">" P_Burner "\nThen it burns spare hydrogen",
     "A full controller pauses the burn. Charge a cube or put a factory to work."},

    {Q_SINK, Q_CONTROLLER, 4, 1, BOOK_ICON, nullptr, "Sink", "Craft a Sink",
     "Endless water, no power needed.",
     P_Glass P_Bucket P_Glass "\nEmpty bucket between glass" "\f"
     P_Iron P_Iron P_Iron "\n3 iron ingots below" "\f"
     P_Sink P_FluidPipe P_Separator "\nSet it against a pipe or a machine",
     "A Fluid or Universal Pipe carries the water to several machines."},

    {Q_WATER_TANK, Q_CONTROLLER, 4, 1, BOOK_ICON, ZEROM_MEK_GAS_RED, "Fluid", "Craft a Fluid Tank",
     "Holds 16,000 mB of water, that is 16 buckets.",
     P_WaterBucket ">" P_WaterTank "\nFill it with buckets" "\f"
     P_Sink P_WaterTank "\nOr set a Sink beside it" "\f"
     P_WaterTank P_FluidPipe P_Washer "\nPipe it to your machines",
     "Drain the tank before moving it. Water stored inside belongs to the placed block."},

    {Q_GAS_TANK, Q_SEPARATOR, 4, 1, BOOK_ICON, ZEROM_MEK_GAS_BLACK, "Gas", "Craft a Gas Tank",
     "The Chemical Tank holds 16,000 mB of each gas, a controller only 8,000 mB.",
     P_Separator P_GasPipe P_GasTank "\nConnect it to the Separator" "\f"
     P_SignHydrogen P_SignOxygen P_SignEthylene "\nOne tank holds all three" "\f"
     P_GasTank P_GasPipe P_Purify "\nGas machines draw from it",
     "A Gas-Burning Generator can pause idle gas production. Start a job to request gas."},

    // Ores
    {Q_CLUMP, Q_SEPARATOR, 5, 0, BOOK_ICON, ZEROM_OSMIUM_CLUMP, "Clumps", "Purify osmium for 3x yield",
     "Craft a Purification Chamber. Three clumps from every raw ore.",
     P_SignOxygen "+" P_OsOre ">" P_Clump "3\nOxygen and raw ore" "\f"
     P_Clump "2>" P_Inject "\nSave 2 for the next machine" "\f"
     P_Clump ">" P_OsDirty ">" P_OsDust "\nSpare ones: crush, enrich, smelt",
     "If oxygen runs low, check the powered Separator, water supply and gas pipe."},

    {Q_SHARD, Q_CLUMP | Q_SUBSTRATE, 5, 0, BOOK_ICON, ZEROM_OSMIUM_SHARD, "Shards", "Inject hydrogen for 4x yield",
     "Build Chemical Injection with 2 clumps and 4 Substrate.",
     P_SignHydrogen "+" P_OsOre ">" P_Shard "4\nHydrogen and raw ore" "\f"
     P_Shard "2>" P_Dissolve "\nSave 2 for the next machine" "\f"
     P_Shard ">" P_Purify ">" P_Clump "\nSpare ones go to Purification",
     "Injection needs 40 mB hydrogen per job. Only raw ore multiplies."},

    {Q_DISSOLVE, Q_SHARD, 5, 0, BOOK_ICON, ZEROM_MEK_GAS_PURPLE, "Dissolve", "Craft a Dissolution Chamber",
     "Melts one raw ore into 5 slurry.",
     P_SignHydrogen "+" P_SignOxygen "+" P_OsOre "\nBoth gases and raw ore" "\f"
     P_Dissolve ">" P_OsSlurry "5\nOne ore gives 5 slurry" "\f"
     P_OsSlurry "5>" P_Washer "\nSave all of it for washing",
     "Leave an ore sample in the left slot to pull more from storage."},

    {Q_WASHER, Q_DISSOLVE, 5, 0, BOOK_ICON, ZEROM_MEK_GAS_BLUE, "Wash", "Craft a Chemical Washer",
     "Washes slurry clean. Bring 2 empty buckets for the recipe.",
     P_SignWater "+" P_OsSlurry "5>" P_OsClean "5\nWater and slurry" "\f"
     P_Sink P_Washer "\n100 mB of water for each" "\f"
     P_OsClean "5>" P_Grow "\nOn to the Crystallizer",
     "Put a Sink or source water beside the Washer or a Fluid or Universal Pipe."},

    {Q_CRYSTAL, Q_WASHER, 5, 0, BOOK_CRYSTALS, ZEROM_OSMIUM_CRYSTAL, "Crystals", "Crystallize for 5x yield",
     "Make the Crystallizer with 2 Enriched Diamonds.",
     P_OsClean "5>" P_Grow ">" P_Crystal "5\n5 crystals from one ore" "\f"
     P_Crystal "6>" P_Reactor P_Helmet P_Drill "\nSave 2 for each of these",
     "Spare crystals go back through Injection, Purification, Crusher and Chamber."},

    {Q_BUILDER, Q_SUBSTRATE, 5, 1, BOOK_BUILDER, ZEROM_MEK_GAS_MAGENTA, "Builder", "Craft a Builder",
     "A quarry that digs on its own. Keep the Quarry Card out for now.",
     P_Controller P_Builder P_SignPower "\nConnect storage and power" "\f"
     P_Card ">" P_Builder "\nCard in: it starts. Card out: it stops",
     "It takes natural blocks, also those in a building. Check the whole shaft before you start."},

    {Q_DIG, Q_BUILDER, 5, 1, BOOK_ICON, ZEROM_QUARRY_CARD, "Quarry", "Mine your first block",
     "Craft a Quarry Card and put it in a connected Builder.",
     P_Card ">" P_Builder "\nPut the card in to start" "\f"
     P_Builder ">" P_Cobble P_IronOre "\nThe blocks land in storage" "\f"
     P_SignPower P_Builder "\nTop speed: 4 blocks a second for 240 FE/t",
     "Plan for cobble. A full output slot stops mining until storage has room again."},

    // Fission
    {Q_REACTOR, Q_CRYSTAL, 6, 0, BOOK_REACTOR, ZEROM_MEK_GAS_ORANGE, "Reactor", "Craft a Fission Reactor",
     "Big power from uranium. Build a hollow 3x4x3 shell around it.",
     P_Shell "33" P_WaterBucket "2\nFill both inner cells, then close the roof" "\f"
     P_Universal P_Controller "\nA pipe on any side joins it to your controller",
     "W water, R reactor. The bottom edge faces you. Add a Waste Barrel before fuel."},

    {Q_BURN, Q_REACTOR, 6, 0, BOOK_ICON, ZEROM_FISSILE_FUEL, "Burn fuel", "Make Nuclear Waste",
     "Build the shell from the Reactor guide. Connect an empty Advanced Cube.",
     P_Uranium ">" P_Enrich ">" P_Fuel "2\nEnrich uranium ore" "\f"
     P_Fuel ">" P_Reactor ">" P_SignPower "\nOne fuel burns 30 seconds at 3,200 FE/t" "\f"
     P_Reactor ">" P_Waste "6>" P_Barrel "\nThe waste needs a Waste Barrel",
     "No uranium nearby? Combine 2 Osmium Dust with an Enriched Diamond to make the ore."},

    {Q_CORE, Q_BURN, 6, 0, BOOK_ICON, ZEROM_CORE, "Core", "Recover a Decay Core",
     "A Waste Barrel turns Nuclear Waste into cores. Keep 8 in all.",
     P_Waste ">" P_Barrel ">" P_Core "\n60 seconds each" "\f"
     P_Barrel P_Controller "\nConnect it to storage" "\f"
     P_Core "8>" P_Body P_Unit "\n4 for the suit, 2 for tools, 2 for flight",
     "1 Enriched Diamond upgrades 4 Infused Alloys. Raw diamonds cost 2 per alloy."},

    {Q_REACTOR_SHELL, Q_CRYSTAL, 6, 1, BOOK_CORE, ZEROM_MEK_ORE_MAGENTA, "Casings", "Craft Reactor Casings",
     "33 casings and the reactor become one machine. The windows glow while it burns.",
     P_Steel "4 " P_Glass "4 " P_Iron "1 > " P_Shell "6\n6 casings per batch" "\f"
     P_Shell "36\n6 batches are enough",
     "The Reactor guide shows where each block goes. Press L on any side to open it."},

    {Q_CHARGE, Q_CIRCUIT, 6, 1, BOOK_ICON, ZEROM_MEK_GAS_LIME, "Battery", "Charge an Energy Cube",
     "A battery for your base. Cubes side by side or on one pipe share.",
     P_Heat P_RfPipe P_Cube1 "\nFrom a generator into the cube" "\f"
     P_Cube1 P_RfPipe P_Enrich "\nFrom the cube to a machine" "\f"
     P_Controller P_Cube1 "\nOn a controller it charges above 80,000 FE",
     "Use a flight unit on top of an Ultimate Cube for wireless power in any dimension."},

    // Flight
    {Q_SUIT, Q_CORE, 7, 0, BOOK_SUIT, ZEROM_HELMET, "MekaSuit", "Assemble the full MekaSuit",
     "Four pieces, one Decay Core each. Try the helmet for night vision.",
     P_Core "+" P_Strong "2+" P_DHelmet "\nEach piece takes its diamond piece" "\f"
     P_Cube2 ">" P_Body "\nThe body takes an Advanced Cube, the rest Basic",
     "Helmet: night vision. Body: fireproof. Legs: speed. Boots: climb. All: flight."},

    {Q_TOOLS, Q_CORE, 7, 0, BOOK_TOOLS, ZEROM_PICK, "Tools", "Upgrade the pickaxe and blade",
     "Look under Meka gear in Quick Craft for both upgrades.",
     P_Core "+" P_Strong "2+" P_Cube2 "\nEach tool takes these" "\f"
     P_DPick ">" P_Pick "\nAnd its diamond tool",
     "Try the pickaxe on your next ore run. Both tools can take enchantments."},

    {Q_GRAVITY, Q_CORE, 7, 0, BOOK_MODULE, ZEROM_GRAVITY_UNIT, "Module", "Gravitational Modulating Unit",
     "Your flight unit needs a Star Core. Press Start for the trip to the Moon and Mars.",
     P_SignWarden ">" P_StarCore "\nMars. Take 4 Ember to the blue light" "\f"
     P_Unit "{L}" P_Cube1 "\nBeat the Warden. Charge on a cube",
     "The Warden always drops a Star Core. Wrecks and vaults can hold one too. Save one for flight."},

    {Q_FLIGHT, Q_GRAVITY | Q_SUIT, 7, 0, BOOK_FLIGHT, ZEROM_CHEST, "Flight", "First powered flight",
     "Wear the whole suit, carry the charged unit and jump twice.",
     P_Helmet P_Body P_Legs P_Boots "+" P_Unit "\nWear all four, carry the unit" "\f"
     "{X}{X}\nJump twice to fly. Hold Jump to rise, Down to sink",
     "Land before reading or saving. Amber means 30s left and red means 10s. A charged cube refills it."},

    {Q_WIRELESS, Q_GRAVITY | Q_SUIT, 7, 1, BOOK_ICON, ZEROM_MEK_GAS_GRAY, "Wireless", "Charge your suit wirelessly",
     "Upgrade a spare Elite Cube to Ultimate and power it at your base.",
     P_Unit "{L}" P_Cube4 "\nUse the unit on top of the cube" "\f"
     P_Cube4 "!" P_Body "\nIt charges your suit in any dimension" "\f"
     P_Controller P_Cube4 "\nKeep the cube fed at home",
     "Tap the top again to unlink. An unloaded base can only send stored energy."}
};

// Extras switches on the first row, everything else on the second. A label that matches a
// recipe opens it with Triangle.
static const WorkshopQuest workshopTips[] = {
    // The Kitchen: from the first seed to a pizza. Pictures come from KitchenMod.
    {0, 0, WORKSHOP_FOOD, 0, BOOK_ICON, nullptr, "Seeds", "Find 16 new crops",
     "Tall grass now drops seeds, onions, rice, berries and more.",
     P_SignGrass ">" P_TomatoSeeds " " P_Onion "\nBreak tall grass" "\f"
     P_TomatoSeeds "+" P_SignWater "\nPlant on wet farmland" "\f"
     "{L}>" P_Tomato "\nL picks it and plants it again",
     "The Garden Cloche grows all of them too.", 1200 << 5 | 0},

    {0, 0, WORKSHOP_FOOD, 0, BOOK_ICON, nullptr, "Board", "Build a Cutting Board",
     "For dough, pasta, minced meat, salads and sushi. Needs no heat.",
     P_Iron "+" P_Planks "2>" P_Board "\nTriangle opens the recipe" "\f"
     "{L}" P_Board "\nL shows what you can make" "\f"
     P_Wheat "2>" P_Dough "\nTwo wheat make dough",
     "At a crafting table: Food tab, first picture, then scroll with the left stick.", 1901 << 5 | 0},

    {0, 0, WORKSHOP_FOOD, 0, BOOK_ICON, nullptr, "Stove", "Build a Stove",
     "Always hot and needs no fuel. Bakes pizza, burgers and fries.",
     P_Brick "5+" P_Furnace ">" P_Stove "\nTriangle opens the recipe" "\f"
     "{L}" P_Stove "\nL shows what you can make" "\f"
     P_Potato "2>" P_Fries "\nFries for a start",
     "Dishes you can make now are on top. Grey parts are the ones you lack.", 1903 << 5 | 0},

    {0, 0, WORKSHOP_FOOD, 0, BOOK_ICON, nullptr, "Pot", "Build a Cooking Pot",
     "For soups, pasta, cheese and juice. It needs heat below.",
     P_Iron "3+" P_Bowl ">" P_Pot "\nTriangle opens the recipe" "\f"
     P_Pot "+" P_Stove "\nPut it on top of a stove" "\f"
     P_Tomato "2+" P_Garlic ">" P_Sauce "\nTomato sauce for a start",
     "Fire, lava or a burning furnace heat it too.", 1902 << 5 | 0},

    {0, 0, WORKSHOP_FOOD, 0, BOOK_ICON, nullptr, "Cookbook", "Look up all dishes",
     "The Cookbook lists every dish. You can read it anywhere.",
     "{Select}+{L}\nOpen ZeroM" "\f"
     P_Cookbook "\nChoose Cookbook" "\f"
     P_Burger "\nIt shows the parts and what you lack",
     "As an item it is made from a book and wheat.", 1236 << 5 | 0},

    {0, 0, WORKSHOP_FOOD, 1, BOOK_ICON, nullptr, "Fruit", "Plant four fruit trees",
     "Leaves in the wild sometimes drop a fruit sapling.",
     P_SignLeaves ">" P_Orange " " P_Lemon "\nOak: orange. Birch: lemon" "\f"
     P_SignLeaves ">" P_Banana " " P_Cherries "\nJungle: banana. Spruce: cherry" "\f"
     "{L}>" P_Orange "\nL picks ripe fruit, the tree stays",
     "Plant the sapling on grass or dirt.", 1216 << 5 | 0},

    {0, 0, WORKSHOP_FOOD, 1, BOOK_ICON, nullptr, "Pizza", "Bake a pizza",
     "All three stations work on this one.",
     P_Wheat "2>" P_Dough "\nBoard: dough" "\f"
     P_Milk ">" P_Cheese " " P_Tomato "2+" P_Garlic ">" P_Sauce "\nPot: cheese and sauce" "\f"
     P_Dough "+" P_Sauce "+" P_Cheese ">" P_Pizza "\nStove: pizza",
     "Put it down and press L for a slice. It has four.", 1245 << 5 | 0},

    {0, 0, WORKSHOP_FOOD, 1, BOOK_ICON, nullptr, "Burger", "Grill a burger",
     "Fills 7 drumsticks and makes you tougher.",
     P_Beef ">" P_Minced "2\nBoard: any raw meat, minced" "\f"
     P_Milk ">" P_Cheese "3\nPot: cheese, you keep the bucket" "\f"
     P_Bread P_Minced P_Cheese P_Cabbage P_Tomato ">" P_Burger "\nStove: burger",
     "No meat? The Veggie Burger takes beans and eggplant.", 1249 << 5 | 0},

    {0, 0, WORKSHOP_FOOD, 1, BOOK_ICON, nullptr, "Pasta", "Cook spaghetti and meatballs",
     "Fills 8 drumsticks and gives Strength for 3 minutes.",
     P_Dough ">" P_Pasta "2\nBoard: pasta" "\f"
     P_Tomato "2+" P_Garlic ">" P_Sauce "2\nPot: tomato sauce" "\f"
     P_Pasta "+" P_Sauce "+" P_Minced ">" P_Spaghetti "\nPot: with minced meat",
     "Mac and Cheese takes pasta and two cheese.", 1258 << 5 | 0},

    {0, 0, WORKSHOP_FOOD, 1, BOOK_ICON, nullptr, "Juice", "Make a drink",
     "Drinks fill little, but each gives a power.",
     P_Orange "2+" P_Bottle ">" P_OrangeJuice "\nPot: dig faster" "\f"
     P_Grapes "3+" P_Bottle ">" P_GrapeJuice "\nPot: run faster" "\f"
     P_Lemon "2+" P_Sugar "+" P_Bottle ">" P_Lemonade "\nPot: run faster for longer",
     "The smoothie is made on the board and lets you jump higher.", 1275 << 5 | 0},

    {0, 0, WORKSHOP_FOOD, 1, BOOK_ICON, nullptr, "Powers", "Eat for a power",
     "Big meals work like a potion.",
     P_Roast "\nStrength for 2 minutes" "\f"
     P_LemonFish "\nBreathe under water for 3 minutes" "\f"
     P_OrangeChicken "\nNo fire damage for 3 minutes",
     "The Cookbook shows the power of every meal.", 1257 << 5 | 0},

    {0, 0, WORKSHOP_FOOD, 1, BOOK_ICON, nullptr, "Supply", "Cook from your storage",
     "Your bag comes first, the rest comes from storage.",
     P_Controller "+" P_Stove "\nPut the kitchen beside your storage" "\f"
     P_Fries "8\nMake up to 8 at once" "\f"
     P_Pot "\nStay within 12 blocks until it is done",
     "Parts are only used when a dish is done.", 254 << 5 | 8},

    // Tinkers' tools: the way to the first one, then the nine metals.
    {0, 0, WORKSHOP_TOOLS, 0, BOOK_ICON, nullptr, "Melting", "Build a Smeltery",
     "It casts metal into parts for tools and mixes new metals.",
     P_Brick "8+" P_Bucket ">" P_Smeltery "\nTriangle opens the recipe" "\f"
     P_Smeltery "+" P_LavaBucket "\nPut it right on top of lava" "\f"
     "{L}" P_Smeltery "\nPick a metal and a part, then take it",
     "Magma blocks heat it as well.", 1058 << 5 | 1},

    {0, 0, WORKSHOP_TOOLS, 0, BOOK_ICON, nullptr, "Forge", "Build a Tool Forge",
     "It joins a head and a handle, and mends worn tools.",
     P_Iron "3+" P_Planks "3>" P_Forge "\nTriangle opens the recipe" "\f"
     P_IronPickHead "+" P_Stick ">" P_IronPickaxe "\nA head and a handle make a tool" "\f"
     "{L}" P_Forge "\nL shows what you can join",
     "At a crafting table: Tools tab, first picture, then scroll with the left stick.", 1905 << 5 | 0},

    {0, 0, WORKSHOP_TOOLS, 0, BOOK_ICON, nullptr, "Heads", "Cast a head",
     "Five kinds of tools from nine metals.",
     P_Iron "3>" P_IronPickHead " " P_IronAxeHead "\n3 ingots: pickaxe or axe" "\f"
     P_Iron "2>" P_IronSwordBlade " " P_Iron ">" P_IronShovelHead "\n2: sword. 1: shovel" "\f"
     P_Iron "5>" P_IronHammerHead "\n5: hammer, it digs 3 by 3",
     "Hold D-pad Down to dig a single block with the hammer.", 1286 << 5 | 0},

    {0, 0, WORKSHOP_TOOLS, 0, BOOK_ICON, nullptr, "Handles", "Choose a handle",
     "A metal handle adds its power to the one of the head.",
     P_Stick "\nA stick works" "\f"
     P_Gold ">" P_GoldRod "\nA rod adds the power of its metal" "\f"
     P_SteelPickHead "+" P_SteelRod "\nThe same metal twice makes it stronger",
     "Every tool lists its powers and the uses it has left.", 1293 << 5 | 0},

    {0, 0, WORKSHOP_TOOLS, 0, BOOK_ICON, nullptr, "Mending", "Mend a worn tool",
     "These tools never break. They wear out and wait for you.",
     P_IronPickaxe "\nWorn out: it stays in your bag" "\f"
     P_IronPickaxe "+" P_Iron "\nBring an ingot of its head" "\f"
     "{L}" P_Forge "\nOne ingot mends a quarter, for iron half",
     "Enchantments stay on the tool.", 1320 << 5 | 0},

    {0, 0, WORKSHOP_TOOLS, 0, BOOK_POOL, nullptr, "Big one", "Build the Big Smeltery",
     "One tank for all metals. The small one stays good for single casts.",
     P_MeltBricks "26+" P_BigSmeltery "\nA solid cube, the Smeltery in the middle of its front" "\f"
     P_LavaBucket "\nLava right below it keeps it hot",
     "Crafting the bricks 3 times is enough. Press L on any block. Pipes fit anywhere on it.", 1051 << 5 | 14},

    {0, 0, WORKSHOP_TOOLS, 0, BOOK_ICON, ZEROM_WORKSHOP_RED, "Mixing", "Mix metals in the tank",
     "The parts of an alloy mix by themselves once all are in.",
     P_Iron "+" P_Gold "+" P_GlisterMelon ">" P_RoseGold "2\nPut metal in: one press for a whole batch" "\f"
     P_Steel "2+" P_Titanium "+" P_Ember ">" P_MarsSteel "2\nIt says what is still missing" "\f"
     P_RoseGold "3>" P_IronPickHead " " P_RoseGold "\nPick a metal in the tank to cast it",
     "It holds 32. Without an Ember or a melon metals stay apart, so nothing mixes by accident."},

    {0, 0, WORKSHOP_TOOLS, 1, BOOK_ICON, nullptr, "Iron", "Iron: Magnetic",
     "What Iron does as a head or as a handle.",
     P_TraitIron P_IronPickaxe "\nWhat you dig lands at your feet" "\f"
     P_TraitIron P_IronSword "\nOne ingot mends half of it" "\f"
     P_IronHammer "\n350 uses, a hammer 1400",
     "Pickaxe, axe, shovel and hammer share the first power, the sword has the second.", 1320 << 5 | 0},

    {0, 0, WORKSHOP_TOOLS, 1, BOOK_ICON, nullptr, "Osmium", "Osmium: Dense",
     "What Osmium does as a head or as a handle.",
     P_TraitOsmium P_OsmiumPickaxe "\nThe more worn it is, the less it wears" "\f"
     P_TraitOsmium P_OsmiumSword "\nHits slow the enemy down" "\f"
     P_OsmiumHammer "\n600 uses, a hammer 2400",
     "Pickaxe, axe, shovel and hammer share the first power, the sword has the second.", 1328 << 5 | 0},

    {0, 0, WORKSHOP_TOOLS, 1, BOOK_ICON, nullptr, "Gold", "Gold: Lucky",
     "What Gold does as a head or as a handle.",
     P_TraitGold P_GoldPickaxe "\nGems and smelted ore may drop double" "\f"
     P_TraitGold P_GoldSword "\nSword and axe: more experience" "\f"
     P_GoldShovel "\nShovel: gravel gives more flint",
     "Double drops never work on a block that drops itself.", 1324 << 5 | 0},

    {0, 0, WORKSHOP_TOOLS, 1, BOOK_ICON, nullptr, "Steel", "Steel: Tough",
     "What Steel does as a head or as a handle.",
     P_TraitSteel P_SteelPickaxe "\nHalf of all uses cost nothing" "\f"
     P_TraitSteel P_SteelSword "\nHalf of all hits cost nothing" "\f"
     P_SteelHammer "\n900 uses, a hammer 3600",
     "Pickaxe, axe, shovel and hammer share the first power, the sword has the second.", 1332 << 5 | 0},

    {0, 0, WORKSHOP_TOOLS, 1, BOOK_ICON, nullptr, "Ember", "Ember Steel: Smelting",
     "What Ember Steel does as a head or as a handle.",
     P_Steel "+" P_BlazePowder "2>" P_EmberSteel "\nSmeltery: mix the metal" "\f"
     P_TraitEmber P_EmberPickaxe "\nBlocks drop already smelted" "\f"
     P_TraitEmber P_EmberSword "\nHits set the enemy on fire",
     "Pickaxe, axe, shovel and hammer share the first power, the sword has the second.", 1336 << 5 | 0},

    {0, 0, WORKSHOP_TOOLS, 1, BOOK_ICON, nullptr, "Rose", "Rose Gold: Living",
     "What Rose Gold does as a head or as a handle.",
     P_Iron "+" P_Gold "+" P_GlisterMelon ">" P_RoseGold "2\nSmeltery: mix the metal" "\f"
     P_TraitRose P_RosePickaxe "\nDigging heals you now and then" "\f"
     P_TraitRose P_RoseSword "\nEvery second hit heals you",
     "Pickaxe, axe, shovel and hammer share the first power, the sword has the second.", 1340 << 5 | 0},

    {0, 0, WORKSHOP_TOOLS, 1, BOOK_ICON, nullptr, "Slime", "Slime Steel: Growing",
     "What Slime Steel does as a head or as a handle.",
     P_Steel "+" P_Slime "2>" P_SlimeSteel "\nSmeltery: mix the metal" "\f"
     P_TraitSlimeS P_SlimeSPickaxe "\nIt mends itself in your bag" "\f"
     P_TraitSlimeS P_SlimeSSword "\nHits push the enemy far",
     "Pickaxe, axe, shovel and hammer share the first power, the sword has the second.", 1344 << 5 | 0},

    {0, 0, WORKSHOP_TOOLS, 1, BOOK_ICON, nullptr, "Titan", "Titanium: Swift",
     "What Titanium does as a head or as a handle.",
     P_TitaniumOre ">" P_Titanium "\nMine it on the Moon" "\f"
     P_TraitTi P_TiPickaxe "\nDigging makes you dig faster still" "\f"
     P_TraitTi P_TiSword "\nHits make you run faster",
     "As strong as diamond and much faster. 1500 uses, a hammer 6000.", 1451 << 5 | 0},

    {0, 0, WORKSHOP_TOOLS, 1, BOOK_ICON, nullptr, "Mars", "Mars Steel: Fierce",
     "What Mars Steel does as a head or as a handle.",
     P_Steel "2+" P_Titanium "+" P_Ember ">" P_MarsSteel "2\nSmeltery: mix the metal" "\f"
     P_TraitMars P_MarsPickaxe ">" P_Obsidian "\nIt breaks hard blocks fast" "\f"
     P_TraitMars P_MarsSword " " P_MarsAxe "\nEach kill makes you stronger",
     "Better than diamond. These tools also dig at full speed under water.", 1467 << 5 | 0},

    // Beyond: the rocket and the places of a dream. Pictures come from BeyondMod.
    {0, 0, WORKSHOP_BEYOND, 0, BOOK_ICON, nullptr, "Rocket", "Build a Rocket",
     "Reach the Moon with 1 Rocket Fuel. Save 2 more for Mars. Flying home costs nothing.",
     P_SteelBlock "2+" P_Casing "2+" P_Advanced ">" P_Rocket "\nAdd glass and a furnace. Triangle for recipe" "\f"
     P_BioFuel "6+" P_Substrate "+" P_Coke ">" P_RocketFuel "\nAdd 1 steel ingot for each fuel" "\f"
     P_Rocket "{L}+" P_RocketFuel ">" P_FlyMoon "\nPlace it, use it. Home is free",
     "A rocket stands ready where you land. Break yours to take it along.", 1386 << 5 | 0},

    {0, 0, WORKSHOP_BEYOND, 0, BOOK_ICON, nullptr, "Moon", "Walk on the Moon",
     "You jump high and fall slowly here. And it is made of cheese.",
     P_CheeseOre ">" P_MoonCheese "3\nFood for you" "\f"
     P_TitaniumOre ">" P_Titanium "\nMetal for tools and wings" "\f"
     P_RocketFuel "2+" P_MoonCheese "4+" P_Titanium "8>" P_FlyMars "\nTitanium: only the first time",
     "Bring a pickaxe, a few torches and something to eat.", 1907 << 5 | 0},

    {0, 0, WORKSHOP_BEYOND, 0, BOOK_ICON, ZEROM_WORKSHOP_WHITE, "Oven", "Shrink the Coke Oven",
     "An oven that fits in one block. It handles one item at a time, in 8 seconds per pass.",
     P_OvenBricks "4+" P_Titanium "4+" P_Furnace ">" P_Oven "\nTitanium comes from the Moon" "\f"
     P_Coal ">" P_Oven ">" P_Coke "\n8 seconds, no power" "\f"
     "[" P_Coke "[" P_Iron ">[" P_Steel "\n8 seconds, no power",
     "Small ovens from earlier worlds are Compact ones now.", 1051 << 5},

    {0, 0, WORKSHOP_BEYOND, 0, BOOK_ICON, nullptr, "Mars", "Travel on to Mars",
     "Red hills, two small moons and Endermen that seem to live here.",
     P_RustyOre ">" P_IronOre "3\nFull of iron" "\f"
     P_EmberOre ">" P_Ember "2\nFor Mars Steel" "\f"
     P_SignMob ">" P_Pearl "\nDo not look them in the eye",
     "The rocket here also flies to the Moon.", 1908 << 5 | 0},

    {0, 0, WORKSHOP_BEYOND, 0, BOOK_ICON, nullptr, "Wrecks", "Follow the green light",
     "Something crashes on the Moon or Mars before every trip by rocket.",
     P_Rocket ">" P_MoonDust " " P_MarsSand "\nLook for the green light in the sky" "\f"
     P_Crate "{L}>" P_Titanium " " P_StarMap " " P_StarCore "\nOpen the crate" "\f"
     P_StarMap "{L}>" P_Vault "\nA map shows a ruin with a better one",
     "It lies somewhere else each time. A golden light means a ruin.", 1028 << 5 | 6},

    {0, 0, WORKSHOP_BEYOND, 0, BOOK_ICON, nullptr, "Warden", "Beat the Mars Warden",
     "It sleeps under a blue light on Mars until you wake it.",
     P_Ember "4>" P_Altar "{L}\nUse the altar with four Ember" "\f"
     P_SignWarden "+" P_SignAlien P_SignAlien "\nTwo aliens help it, two more at half" "\f"
     P_SignWarden ">" P_WardenEye " " P_StarCore " " P_MarsSteel "\nThe Star Core is for flying",
     "Yellow sparks show where it fires: step aside or hide. Four more Ember wake it again.", 1395 << 5 | 0},

    {0, 0, WORKSHOP_BEYOND, 0, BOOK_ICON, nullptr, "Dreams", "Wake up somewhere else",
     "Some nights you do not wake up in your bed.",
     P_TipBed ">" P_PinkGrass " " P_PoolTile " " P_Wallpaper "\nSleep through a night" "\f"
     P_RedDoor "{L}>" P_TipBed "\nThe red door wakes you" "\f"
     P_DreamEye "\nOr wait. It lasts four minutes",
     "About one night in four. The switch Strange dreams in Extras turns them off.", 1062 << 5 | 14},

    {0, 0, WORKSHOP_BEYOND, 1, BOOK_ICON, nullptr, "Loot", "Things nobody can craft",
     "Each crate can hold one, a Star Vault always does.",
     P_Comet " " P_Idol " " P_Beetle " " P_WarmHeart "\nCarry them: run, hit, dig, heal" "\f"
     P_GravityBoots "\nWear them: jump high, no fall hurts" "\f"
     P_Blaster "{L}\nFires. It charges near a controller",
     "You get no find twice before you have all six.", 1391 << 5 | 0},

    {0, 0, WORKSHOP_BEYOND, 1, BOOK_ICON, nullptr, "Elytra", "Make wings from Titanium",
     "Titanium is light enough to fly with.",
     P_TitaniumOre ">" P_Titanium "4\nMine it on the Moon" "\f"
     P_Titanium "4+" P_Diamond "+" P_Leather "+" P_Feather "2>" P_Elytra "\nTriangle opens the recipe" "\f"
     "{X}{X}\nJump off a hill and jump again",
     "On the Moon you start from flat ground and glide much further.", 1381 << 5 | 0},

    {0, 0, WORKSHOP_BEYOND, 1, BOOK_ICON, nullptr, "Rod", "Make Blaze Rods from Ember",
     "Brewing and Ember Steel without a trip to the Nether.",
     P_EmberOre ">" P_Ember "2\nMine it on Mars" "\f"
     P_Ember "+" P_Stick ">" P_BlazeRod "\nTriangle opens the recipe" "\f"
     P_Steel "+" P_BlazePowder "2>" P_EmberSteel "\nSmeltery: mix Ember Steel",
     "One Blaze Rod gives two Blaze Powder.", 1382 << 5 | 0},

    {0, 0, WORKSHOP_BEYOND, 1, BOOK_ICON, nullptr, "Alien", "Meet the aliens",
     "They live on the Moon and guard the wrecks.",
     P_MoonDust P_SignAlien "\nThey leave you in peace" "\f"
     P_IronSword ">" P_SignAlien P_SignAlien P_SignAlien "\nHit one and they all shoot at you" "\f"
     P_SignAlien ">" P_MoonCheese " " P_StarMap "\nWhat they drop. The map is rare",
     "They also drop glowstone. Angry ones calm down after a while.", 1389 << 5 | 0},

    {0, 0, WORKSHOP_BEYOND, 1, BOOK_ICON, nullptr, "Gifts", "Keep something from a dream",
     "Every dream hides one present. What is inside is real.",
     P_PinkGrass P_Gift ">" P_Umbrella "\nHold it to float down" "\f"
     P_PoolTile P_Gift ">" P_PaperEye "\nHold it to see in the dark" "\f"
     P_Wallpaper P_Gift ">" P_RedKey "\nUse it to wake up at home",
     "The Red Key works on the Moon, on Mars and in the Overworld too.", 1028 << 5 | 5},

    {0, 0, WORKSHOP_BEYOND, 1, BOOK_ICON, nullptr, "Armor", "Wear Titanium or Mars Steel",
     "Two sets from other worlds. Wear all four pieces for the power.",
     P_Titanium "24>" P_TiHelmet P_TiBody P_TiLegs P_TiBoots "\nAll four: you run faster" "\f"
     P_MarsSteel "24>" P_MarsHelmet P_MarsBody P_MarsLegs P_MarsBoots "\nAll four: fire and lava are harmless" "\f"
     P_TiHelmet "+" P_Titanium ">" P_Forge "\nWorn out, it comes off. Mend it here",
     "Titanium is as good as diamond, Mars Steel is better. Good to have in the Nether.", 1464 << 5 | 0},

    {0, 0, WORKSHOP_BEYOND, 1, BOOK_ICON, nullptr, "Field", "The pink meadow",
     "The grass is soft. Something up there is awake.",
     P_Checker "\nFollow the path" "\f"
     P_DreamEye "\nIt closes when your time is up" "\f"
     P_RedDoor " " P_Gift "\nOne way has the door, one the present",
     "You fall slowly here. Try the clouds.", 1062 << 5 | 8},

    {0, 0, WORKSHOP_BEYOND, 1, BOOK_ICON, nullptr, "Pools", "The endless pools",
     "Warm water, white tiles and nobody else.",
     P_PoolTile P_SignWater "\nWade from room to room" "\f"
     P_RedDoor "\nRed is easy to see on white" "\f"
     P_Gift "\nThe present lies the other way",
     "You cannot get lost for long. It is only four minutes.", 1062 << 5 | 10},

    {0, 0, WORKSHOP_BEYOND, 1, BOOK_ICON, nullptr, "Halls", "The yellow hallway",
     "You have been here before.",
     P_Wallpaper "\nEvery hall looks the same" "\f"
     P_Checker "\nLook up when you are lost" "\f"
     P_RedDoor " " P_Gift "\nBoth are in the outer halls",
     "Nothing follows you. Probably.", 1062 << 5 | 11},

    {0, 0, WORKSHOP_TIPS, 0, BOOK_ICON, ZEROM_MEK_ORE_WHITE, "Veins", "Mine a whole vein",
     "Hold D-pad Down while you mine an ore.",
     "{Down}+" P_DPick "\nHold Down and mine an ore" "\f"
     P_OsOre P_OsOre P_OsOre "\nAll of it that touches comes along" "\f"
     P_OsOre "64\nUp to 64, right at your feet",
     "Down also toggles sneaking. If you end up crouched, tap it once more."},

    {0, 0, WORKSHOP_TIPS, 0, BOOK_ICON, ZEROM_TIP_AXE, "Trees", "Chop a whole tree",
     "Chop the bottom log with an axe.",
     P_TipAxe ">" P_Log "\nChop the lowest log" "\f"
     P_Log P_Log P_Log "\nThe rest follows" "\f"
     "{Down}+" P_Log "\nSneak to take one log",
     "Sneak when you change a wooden build. It can look like a tree."},

    {0, 0, WORKSHOP_TIPS, 0, BOOK_ICON, ZEROM_TIP_SORT, "Sorting", "Sort with one button",
     "Press R in your bag, a chest, a shulker box or the Backpack.",
     "{R}>" P_Chest "\nOne press sorts it" "\f"
     P_TipSort "\nSame things end up together" "\f"
     P_Pick P_Blade P_TipFood "\nYour hotbar keeps its order",
     "Named, enchanted and filled items move too, but they never merge."},

    {0, 0, WORKSHOP_TIPS, 0, BOOK_ICON, ZEROM_TIP_MAGNET, "Magnet", "Pull in dropped items",
     "Off until you switch it on in Extras.",
     "{Select}+{L}\nOpen Extras" "\f"
     P_TipMagnet "\nSwitch on Item magnet" "\f"
     P_Iron ">" P_TipMagnet "\nDrops within 5 blocks come to you",
     "What you throw away stays. Switch it off near farms that drop items into a hopper."},

    {0, 0, WORKSHOP_TIPS, 0, BOOK_ICON, ZEROM_TIP_MAP, "Minimap", "See the land around you",
     "Off until you switch it on in Extras. Shows 64 x 64 blocks.",
     "{Select}+{L}\nOpen Extras" "\f"
     P_TipMap "\nSwitch on Minimap" "\f"
     P_TipMap "\nWhite: you. House: home. Red: where you died",
     "North is up. In the Nether it shows the caves at your height instead of the roof."},

    {0, 0, WORKSHOP_TIPS, 0, BOOK_ICON, nullptr, "Build", "Raise a wall with a Stone Wand",
     "Place a row of 3 blocks. Carry more of the same kind. Aim at the middle block and tap L on top.",
     P_Cobble "3+" P_Stick "2>" P_StoneWand "\nTriangle opens the recipe" "\f"
     P_Cobble P_Cobble P_Cobble "\nAim at the middle. Tap L on top" "\f"
     "{Down}+{L}\nSneak and aim at the sky to undo",
     "For a 3x3 oven base, stand 2 blocks up beside it. Copy the top twice. Aim again each time.", 1018 << 5},

    {0, 0, WORKSHOP_TIPS, 0, BOOK_ICON, nullptr, "Torch", "Keep monsters away",
     "A Big Torch keeps monsters from appearing over a wide area. One is enough for a whole base.",
     P_Torch "4+" P_Coke "+" P_Steel "2>" P_BigTorch "\nTriangle opens the recipe" "\f"
     P_BigTorch ">" P_SignSafe "\nNone appear within 4 chunks, 9x9 in all" "\f"
     P_BigTorch "{L}\nPress L to check that it works",
     "Monsters that walk in still come. Animals and spawner blocks work as always.", 1028 << 5 | 9},

    {0, 0, WORKSHOP_TIPS, 1, BOOK_ICON, nullptr, "Wand", "Build a layer at once",
     "Copies the side of a block, up to 64 at once.",
     P_Wand "{L}" P_Cobble "\nUse it on a wall or floor" "\f"
     P_Wand "{L}" P_Controller "\nUse it here once: it builds from storage" "\f"
     "{Down}+{L}\nSneak and aim at the sky to undo",
     "It takes blocks from your bag first. Your storage works from any distance or dimension."},

    {0, 0, WORKSHOP_TIPS, 1, BOOK_ICON, ZEROM_WORKSHOP_PINK, "Farm", "Farm the drops of a mob",
     "A Mob Card remembers the first mob you kill with it in your bag.",
     P_MobCard "+" P_SignMob "5\nKill 5 of that kind" "\f"
     P_MobCard "+" P_BioFuel ">" P_MobFarm "\nCard and fuel go in, drops come out" "\f"
     P_Pearl ">" P_MobFarm "\nAt 20 kills: aim for one drop",
     "Nether mobs burn Coal Coke. 50 kills: faster. 120: two at a time and Wither Skulls."},

    {0, 0, WORKSHOP_TIPS, 1, BOOK_ICON, ZEROM_WORKSHOP_SILVER, "Solar", "Power from the sun",
     "No fuel and no screen. Look at a panel to see what it makes.",
     P_Glass "3+" P_Basic "+" P_Steel ">" P_Solar "\nTriangle opens the recipe" "\f"
     P_Solar ">" P_RfPipe ">" P_Controller "\nOpen sky above, a pipe below" "\f"
     P_Solar "2>" P_Solar2 "2>" P_Solar3 "2>" P_Solar4 ">" P_StarPanel "\nTwo make the next. The Star one works at night too",
     "On the Moon they make twice as much and never stop.", 1051 << 5 | 8},

    {0, 0, WORKSHOP_TIPS, 1, BOOK_ICON, ZEROM_WORKSHOP_PURPLE, "Drill", "It drills while you are away",
     "Leave a Space Drill on the Moon or Mars and come back later.",
     P_Solar " " P_Cube1 " " P_RfPipe ">" P_Drill "\nA panel, a cube or an RF pipe beside it" "\f"
     P_Drill ">" P_Diamond " " P_Redstone " " P_OsOre " " P_IronOre "\nIt works while you are at home" "\f"
     P_Drill ">" P_Chest "\nA chest beside it fills up. {L} empties it",
     "It never runs out and leaves the ground whole. More power: faster, up to 400 FE/t.", 1051 << 5 | 10},

    {0, 0, WORKSHOP_TIPS, 1, BOOK_ICON, ZEROM_TIP_FOOD, "Food", "Read your hunger bar",
     "The numbers are in the item description.",
     P_TipFood "\nGold outline: you do not get hungry yet" "\f"
     P_Carrot ">" P_TipFood "\nHold food to see what it fills" "\f"
     "{L}" P_Wheat "\nL picks and replants a ripe crop",
     "A hoe takes the 3 x 3 around the crop. Food info in Extras switches the bar off."},

    {0, 0, WORKSHOP_TIPS, 1, BOOK_ICON, nullptr, "Travel", "Travel between Waystones",
     "Place two or more, then use one.",
     P_Waystone "!" P_Waystone "\nPlace two or more" "\f"
     "{L}" P_Waystone "\nUse one and choose where to go" "\f"
     P_Waystone "\nThe last two lines change its name",
     "Only within the same dimension. Leave some free room beside each one.", ZM_BLOCK_PIPEZ << 5 | 15},

    {0, 0, WORKSHOP_TIPS, 1, BOOK_ICON, nullptr, "Bag", "Carry 27 more stacks",
     "A bag inside your bag.",
     P_Backpack "{L}\nHold it and press L" "\f"
     P_Backpack ">" P_Chest "\nIt keeps its contents when stored or dropped" "\f"
     "{Down}+{L}\nSneak to open it in front of a block",
     "Press R to sort it. Backpacks, shulker boxes and Storage Disks do not fit.", 1016 << 5 | 0},

    {0, 0, WORKSHOP_TIPS, 1, BOOK_ICON, ZEROM_TIP_CRAFT, "Craft", "Craft from your storage",
     "Press Square while playing, then Square again.",
     "{S}{S}\nSquare twice: Quick Craft" "\f"
     P_Controller P_Chest "\nWithin 8 blocks it uses your storage" "\f"
     "{S}>" P_Enrich ">" P_IronDust "\nParts missing? Square lets machines make them",
     "Look at a machine and press Square to fill it yourself. Start on the list finds items by name."},

    {0, 0, WORKSHOP_TIPS, 1, BOOK_ICON, ZEROM_TIP_BED, "Sleep", "Skip the day or the night",
     "Use any bed, by day or by night.",
     P_TipBed "\nBy day you wake up in the evening" "\f"
     "{Down}+{L}" P_TipBed "\nSneak and press L: it goes into your bag" "\f"
     P_TipBed ">" P_TipMap "\nPlace it wherever you are",
     "A nap by day does not move your home. Take your home bed along and your last home counts again."}
};
static const uint8_t *workshopTipIcon(int tip)
{
    // Pages without an embedded sprite borrow it from the owning mod.
    const auto &page = workshopTips[tip];
    if (page.picture) return recipeIcon(page.picture >> 5, page.picture & 31);
    return recipeIcon(1017,0);
}
static_assert(sizeof workshopChapters / sizeof *workshopChapters == WORKSHOP_TABS, "chapter names");
static const int workshopCount = sizeof workshopPages / sizeof *workshopPages;
static WorkshopBook workshopBook = {
    workshopPages, workshopChapters, workshopCount, workshopNetworkIcon, 0, {},
    workshopTips, sizeof workshopTips / sizeof *workshopTips, workshopTipIcon
};
