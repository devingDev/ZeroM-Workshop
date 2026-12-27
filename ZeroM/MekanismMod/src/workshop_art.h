#pragma once
#include "machines.h"

// The loader, recipe guide and host previews all use these resident pixels.
// The generated files contain the original 16 x 16 artwork in RGBA order.
#include "../include/icon_zerom_mek_ore_white.h"
#include "../include/icon_zerom_mek_ore_orange.h"
#include "../include/icon_zerom_mek_machine_white.h"
#include "../include/icon_zerom_mek_machine_orange.h"
#include "../include/icon_zerom_mek_machine_magenta.h"
#include "../include/icon_zerom_mek_machine_light_blue.h"
#include "../include/icon_zerom_mek_machine_yellow.h"
#include "../include/icon_zerom_mek_machine_lime.h"
#include "../include/icon_zerom_mek_machine_pink.h"
#include "../include/icon_zerom_mek_machine_gray.h"
#include "../include/icon_zerom_mek_machine_silver.h"
#include "../include/icon_zerom_mek_machine_cyan.h"
#include "../include/icon_zerom_mek_machine_purple.h"
#include "../include/icon_zerom_mek_machine_blue.h"
#include "../include/icon_zerom_mek_machine_brown.h"
#include "../include/icon_zerom_mek_machine_green.h"
#include "../include/icon_zerom_osmium_ingot.h"
#include "../include/icon_zerom_osmium_dust.h"
#include "../include/icon_zerom_iron_dust.h"
#include "../include/icon_zerom_gold_dust.h"
#include "../include/icon_zerom_steel_ingot.h"
#include "../include/icon_zerom_enriched_carbon.h"
#include "../include/icon_zerom_enriched_redstone.h"
#include "../include/icon_zerom_enriched_diamond.h"
#include "../include/icon_zerom_enriched_iron.h"
#include "../include/icon_zerom_steel_dust.h"
#include "../include/icon_zerom_infused_alloy.h"
#include "../include/icon_zerom_reinforced_alloy.h"
#include "../include/icon_zerom_basic_circuit.h"
#include "../include/icon_zerom_advanced_circuit.h"
#include "../include/icon_zerom_steel_casing.h"
#include "../include/icon_zerom_speed_upgrade.h"
#include "../include/icon_zerom_energy_upgrade.h"
#include "../include/icon_zerom_muffling_upgrade.h"
#include "../include/icon_zerom_bio_fuel.h"
#include "../include/icon_zerom_mek_machine_red.h"
#include "../include/icon_zerom_mek_machine_black.h"
#include "../include/icon_zerom_mek_gas_white.h"
#include "../include/icon_zerom_mek_gas_orange.h"
#include "../include/icon_zerom_mek_gas_magenta.h"
#include "../include/icon_zerom_mek_gas_light_blue.h"
#include "../include/icon_zerom_mek_ore_magenta.h"
#include "../include/icon_zerom_mek_ore_light_blue.h"
#include "../include/icon_zerom_mek_ore_yellow.h"
#include "../include/icon_zerom_mek_ore_lime.h"
#include "../include/icon_zerom_mek_ore_pink.h"
#include "../include/icon_zerom_coke_oven.h"
#include "../include/icon_zerom_oven_00.h"
#include "../include/icon_zerom_oven_01.h"
#include "../include/icon_zerom_oven_02.h"
#include "../include/icon_zerom_oven_03.h"
#include "../include/icon_zerom_oven_04.h"
#include "../include/icon_zerom_oven_05.h"
#include "../include/icon_zerom_oven_06.h"
#include "../include/icon_zerom_oven_07.h"
#include "../include/icon_zerom_oven_08.h"
#include "../include/icon_zerom_oven_09.h"
#include "../include/icon_zerom_oven_10.h"
#include "../include/icon_zerom_oven_11.h"
#include "../include/icon_zerom_oven_12.h"
#include "../include/icon_zerom_oven_13.h"
#include "../include/icon_zerom_oven_14.h"
#include "../include/icon_zerom_oven_15.h"
#include "../include/icon_zerom_oven_16.h"
#include "../include/icon_zerom_oven_17.h"
#include "../include/icon_zerom_oven_18.h"
#include "../include/icon_zerom_oven_19.h"
#include "../include/icon_zerom_oven_20.h"
#include "../include/icon_zerom_oven_21.h"
#include "../include/icon_zerom_core_00.h"
#include "../include/icon_zerom_core_01.h"
#include "../include/icon_zerom_core_02.h"
#include "../include/icon_zerom_core_03.h"
#include "../include/icon_zerom_core_04.h"
#include "../include/icon_zerom_core_05.h"
#include "../include/icon_zerom_core_06.h"
#include "../include/icon_zerom_core_07.h"
#include "../include/icon_zerom_core_08.h"
#include "../include/icon_zerom_core_09.h"
#include "../include/icon_zerom_core_10.h"
#include "../include/icon_zerom_core_11.h"
#include "../include/icon_zerom_core_12.h"
#include "../include/icon_zerom_core_13.h"
#include "../include/icon_zerom_core_14.h"
#include "../include/icon_zerom_core_15.h"
#include "../include/icon_zerom_core_16.h"
#include "../include/icon_zerom_core_17.h"
#include "../include/icon_zerom_core_18.h"
#include "../include/icon_zerom_core_19.h"
#include "../include/icon_zerom_core_20.h"
#include "../include/icon_zerom_core_21.h"
#include "../include/icon_zerom_core_22.h"
#include "../include/icon_zerom_core_23.h"
#include "../include/icon_zerom_core_24.h"
#include "../include/icon_zerom_core_25.h"
#include "../include/icon_zerom_core_26.h"
#include "../include/icon_zerom_core_27.h"
#include "../include/icon_zerom_core_28.h"
#include "../include/icon_zerom_core_29.h"
#include "../include/icon_zerom_core_30.h"
#include "../include/icon_zerom_core_31.h"
#include "../include/icon_zerom_core_32.h"
#include "../include/icon_zerom_core_33.h"
#include "../include/icon_zerom_core_34.h"
#include "../include/icon_zerom_core_35.h"
#include "../include/icon_zerom_core_36.h"
#include "../include/icon_zerom_core_37.h"
#include "../include/icon_zerom_core_38.h"
#include "../include/icon_zerom_core_39.h"
#include "../include/icon_zerom_fissile_fuel.h"
#include "../include/icon_zerom_nuclear_waste.h"
#include "../include/icon_zerom_quarry_card.h"
#include "../include/icon_zerom_mek_gas_yellow.h"
#include "../include/icon_zerom_mek_gas_lime.h"
#include "../include/icon_zerom_mek_gas_pink.h"
#include "../include/icon_zerom_mek_gas_gray.h"
#include "../include/icon_zerom_mek_gas_silver.h"
#include "../include/icon_zerom_mek_gas_cyan.h"
#include "../include/icon_zerom_mek_gas_purple.h"
#include "../include/icon_zerom_mek_gas_blue.h"
#include "../include/icon_zerom_mek_gas_brown.h"
#include "../include/icon_zerom_mek_gas_green.h"
#include "../include/icon_zerom_mek_gas_red.h"
#include "../include/icon_zerom_mek_gas_black.h"
#include "../include/icon_zerom_configurator.h"
#include "../include/icon_zerom_substrate.h"
#include "../include/icon_zerom_iron_clump.h"
#include "../include/icon_zerom_iron_dirty_dust.h"
#include "../include/icon_zerom_iron_shard.h"
#include "../include/icon_zerom_iron_slurry.h"
#include "../include/icon_zerom_iron_clean_slurry.h"
#include "../include/icon_zerom_iron_crystal.h"
#include "../include/icon_zerom_gold_clump.h"
#include "../include/icon_zerom_gold_dirty_dust.h"
#include "../include/icon_zerom_gold_shard.h"
#include "../include/icon_zerom_gold_slurry.h"
#include "../include/icon_zerom_gold_clean_slurry.h"
#include "../include/icon_zerom_gold_crystal.h"
#include "../include/icon_zerom_osmium_clump.h"
#include "../include/icon_zerom_osmium_dirty_dust.h"
#include "../include/icon_zerom_osmium_shard.h"
#include "../include/icon_zerom_osmium_slurry.h"
#include "../include/icon_zerom_osmium_clean_slurry.h"
#include "../include/icon_zerom_osmium_crystal.h"
#include "../include/icon_zerom_coke.h"
#include "../include/icon_zerom_core.h"
#include "../include/icon_zerom_helmet.h"
#include "../include/icon_zerom_chest.h"
#include "../include/icon_zerom_legs.h"
#include "../include/icon_zerom_boots.h"
#include "../include/icon_zerom_pick.h"
#include "../include/icon_zerom_blade.h"
#include "../include/icon_zerom_gravity_unit.h"
#include "../include/icon_zerom_workshop_white.h"
#include "../include/icon_zerom_workshop_yellow.h"
#include "../include/icon_zerom_workshop_orange.h"
#include "../include/icon_zerom_workshop_magenta.h"
#include "../include/icon_zerom_workshop_light_blue.h"
#include "../include/icon_zerom_workshop_lime.h"
#include "../include/icon_zerom_workshop_silver.h"
#include "../include/icon_zerom_workshop_cyan.h"
#include "../include/icon_zerom_workshop_blue.h"
#include "../include/icon_zerom_workshop_brown.h"
#include "../include/icon_zerom_workshop_green.h"
#include "../include/icon_zerom_workshop_purple.h"
#include "../include/icon_zerom_workshop_red.h"
#include "../include/icon_zerom_mek_ore_blue.h"
#include "../include/icon_zerom_melt_00.h"
#include "../include/icon_zerom_melt_01.h"
#include "../include/icon_zerom_melt_02.h"
#include "../include/icon_zerom_melt_03.h"
#include "../include/icon_zerom_melt_04.h"
#include "../include/icon_zerom_melt_05.h"
#include "../include/icon_zerom_melt_06.h"
#include "../include/icon_zerom_melt_07.h"
#include "../include/icon_zerom_melt_08.h"
#include "../include/icon_zerom_melt_09.h"
#include "../include/icon_zerom_melt_10.h"
#include "../include/icon_zerom_melt_11.h"
#include "../include/icon_zerom_melt_12.h"
#include "../include/icon_zerom_melt_13.h"
#include "../include/icon_zerom_melt_14.h"
#include "../include/icon_zerom_melt_15.h"
#include "../include/icon_zerom_melt_16.h"
#include "../include/icon_zerom_melt_17.h"
#include "../include/icon_zerom_melt_18.h"
#include "../include/icon_zerom_melt_19.h"
#include "../include/icon_zerom_melt_20.h"
#include "../include/icon_zerom_melt_21.h"
#include "../include/icon_zerom_melt_22.h"
#include "../include/icon_zerom_melt_23.h"
#include "../include/icon_zerom_melt_24.h"
#include "../include/icon_zerom_melt_25.h"
#include "../include/icon_zerom_melt_26.h"
#include "../include/icon_zerom_melt_27.h"
#include "../include/icon_zerom_melt_28.h"
#include "../include/icon_zerom_melt_29.h"
#include "../include/icon_zerom_melt_30.h"
#include "../include/icon_zerom_melt_31.h"
#include "../include/icon_zerom_melt_32.h"
#include "../include/icon_zerom_melt_33.h"
#include "../include/icon_zerom_melt_34.h"
#include "../include/icon_zerom_melt_35.h"
#include "../include/icon_zerom_melt_36.h"
#include "../include/icon_zerom_melt_37.h"
#include "../include/icon_zerom_melt_38.h"
#include "../include/icon_zerom_melt_39.h"
#include "../include/icon_zerom_melt_40.h"
#include "../include/icon_zerom_melt_41.h"
#include "../include/icon_zerom_melt_42.h"
#include "../include/icon_zerom_melt_43.h"
#include "../include/icon_zerom_melt_44.h"
#include "../include/icon_zerom_melt_45.h"
#include "../include/icon_zerom_melt_46.h"
#include "../include/icon_zerom_melt_47.h"
#include "../include/icon_zerom_melt_48.h"
#include "../include/icon_zerom_melt_49.h"
#include "../include/icon_zerom_melt_50.h"
#include "../include/icon_zerom_melt_51.h"
#include "../include/icon_zerom_melt_52.h"
#include "../include/icon_zerom_melt_53.h"
#include "../include/icon_zerom_melt_54.h"
#include "../include/icon_zerom_melt_55.h"
#include "../include/icon_zerom_melt_56.h"
#include "../include/icon_zerom_melt_57.h"
#include "../include/icon_zerom_melt_58.h"
#include "../include/icon_zerom_melt_59.h"
#include "../include/icon_zerom_melt_60.h"
#include "../include/icon_zerom_melt_61.h"
#include "../include/icon_zerom_melt_62.h"
#include "../include/icon_zerom_melt_63.h"
#include "../include/icon_zerom_workshop_pink.h"
#include "../include/icon_zerom_workshop_gray.h"
#include "../include/icon_zerom_mob_card.h"

// Keep item order in sync with the persistent IDs in machines.h.
struct ItemDef { int id; const char16_t *reg, *name, *desc; const unsigned char *icon; bool ingot; };
static const ItemDef ITEMS[NUM_ITEMS] = {
    {OSMIUM_INGOT, u"zerom_osmium_ingot", u"Osmium Ingot", u"A hard, blue-grey metal for machines.", ZEROM_OSMIUM_INGOT, true},
    {OSMIUM_DUST, u"zerom_osmium_dust", u"Osmium Dust", u"Smelt it into an ingot.", ZEROM_OSMIUM_DUST, false},
    {IRON_DUST, u"zerom_iron_dust", u"Iron Dust", u"Smelt it into an ingot.", ZEROM_IRON_DUST, false},
    {GOLD_DUST, u"zerom_gold_dust", u"Gold Dust", u"Smelt it into an ingot.", ZEROM_GOLD_DUST, false},
    {STEEL_INGOT, u"zerom_steel_ingot", u"Steel Ingot", u"For Steel Casings.", ZEROM_STEEL_INGOT, true},
    {ENRICHED_CARBON, u"zerom_enriched_carbon", u"Enriched Carbon", u"80 carbon in a Metallurgic Infuser (coal: 10).", ZEROM_ENRICHED_CARBON, false},
    {ENRICHED_REDSTONE, u"zerom_enriched_redstone", u"Enriched Redstone", u"80 redstone in a Metallurgic Infuser (redstone dust: 10).", ZEROM_ENRICHED_REDSTONE, false},
    {ENRICHED_DIAMOND, u"zerom_enriched_diamond", u"Enriched Diamond", u"80 diamond in a Metallurgic Infuser (a diamond: 10).", ZEROM_ENRICHED_DIAMOND, false},
    {ENRICHED_IRON, u"zerom_enriched_iron", u"Enriched Iron", u"Infuse it with carbon again for Steel Dust.", ZEROM_ENRICHED_IRON, false},
    {STEEL_DUST, u"zerom_steel_dust", u"Steel Dust", u"Smelt it into a Steel Ingot.", ZEROM_STEEL_DUST, false},
    {INFUSED_ALLOY, u"zerom_infused_alloy", u"Infused Alloy", u"Iron infused with redstone. For Advanced Control Circuits.", ZEROM_INFUSED_ALLOY, false},
    {REINFORCED_ALLOY, u"zerom_reinforced_alloy", u"Reinforced Alloy", u"Infused Alloy infused with diamond.", ZEROM_REINFORCED_ALLOY, false},
    {BASIC_CIRCUIT, u"zerom_basic_circuit", u"Basic Control Circuit", u"Osmium infused with redstone. Machines need them.", ZEROM_BASIC_CIRCUIT, false},
    {ADVANCED_CIRCUIT, u"zerom_advanced_circuit", u"Advanced Control Circuit", u"A Basic Control Circuit with two Infused Alloys.", ZEROM_ADVANCED_CIRCUIT, false},
    {STEEL_CASING, u"zerom_steel_casing", u"Steel Casing", u"The frame of a machine.", ZEROM_STEEL_CASING, false},
    {SPEED_UPGRADE, u"zerom_speed_upgrade", u"Speed Upgrade", u"Use it on a machine: faster, uses more energy (max 8).", ZEROM_SPEED_UPGRADE, false},
    {ENERGY_UPGRADE, u"zerom_energy_upgrade", u"Energy Upgrade", u"Use it on a machine: less energy, bigger buffer (max 8).", ZEROM_ENERGY_UPGRADE, false},
    {MUFFLING_UPGRADE, u"zerom_muffling_upgrade", u"Muffling Upgrade", u"Makes a machine quieter. Four make it silent.", ZEROM_MUFFLING_UPGRADE, false},
    {BIO_FUEL, u"zerom_bio_fuel", u"Bio Fuel", u"Crushed plants (Crusher). The Bio-Generator burns it.", ZEROM_BIO_FUEL, false},
    {FISSILE_FUEL, u"zerom_fissile_fuel", u"Fissile Fuel", u"Enrich Uranium Ore. Fuels a cooled Fission Reactor.", ZEROM_FISSILE_FUEL, false},
    {NUCLEAR_WASTE, u"zerom_nuclear_waste", u"Nuclear Waste", u"Collected automatically by a network Waste Barrel.", ZEROM_NUCLEAR_WASTE, false},
    {QUARRY_CARD, u"zerom_quarry_card", u"Quarry Card", u"Insert into a Builder to mine 7x7 below it. Remove to pause.", ZEROM_QUARRY_CARD, false},
    {IRON_CLUMP, u"zerom_iron_clump", u"Iron Clump", u"Crush into dirty dust.", ZEROM_IRON_CLUMP, false},
    {IRON_DIRTY_DUST, u"zerom_iron_dirty_dust", u"Iron Dirty Dust", u"Clean in an Enrichment Chamber.", ZEROM_IRON_DIRTY_DUST, false},
    {IRON_SHARD, u"zerom_iron_shard", u"Iron Shard", u"Feed into the Purification Chamber.", ZEROM_IRON_SHARD, false},
    {IRON_SLURRY, u"zerom_iron_slurry", u"Iron Slurry", u"Clean in the Chemical Washer.", ZEROM_IRON_SLURRY, false},
    {IRON_CLEAN_SLURRY, u"zerom_iron_clean_slurry", u"Iron Clean Slurry", u"Process in the Crystallizer.", ZEROM_IRON_CLEAN_SLURRY, false},
    {IRON_CRYSTAL, u"zerom_iron_crystal", u"Iron Crystal", u"Feed into Chemical Injection.", ZEROM_IRON_CRYSTAL, false},
    {GOLD_CLUMP, u"zerom_gold_clump", u"Gold Clump", u"Crush into dirty dust.", ZEROM_GOLD_CLUMP, false},
    {GOLD_DIRTY_DUST, u"zerom_gold_dirty_dust", u"Gold Dirty Dust", u"Clean in an Enrichment Chamber.", ZEROM_GOLD_DIRTY_DUST, false},
    {GOLD_SHARD, u"zerom_gold_shard", u"Gold Shard", u"Feed into the Purification Chamber.", ZEROM_GOLD_SHARD, false},
    {GOLD_SLURRY, u"zerom_gold_slurry", u"Gold Slurry", u"Clean in the Chemical Washer.", ZEROM_GOLD_SLURRY, false},
    {GOLD_CLEAN_SLURRY, u"zerom_gold_clean_slurry", u"Gold Clean Slurry", u"Process in the Crystallizer.", ZEROM_GOLD_CLEAN_SLURRY, false},
    {GOLD_CRYSTAL, u"zerom_gold_crystal", u"Gold Crystal", u"Feed into Chemical Injection.", ZEROM_GOLD_CRYSTAL, false},
    {OSMIUM_CLUMP, u"zerom_osmium_clump", u"Osmium Clump", u"Crush into dirty dust.", ZEROM_OSMIUM_CLUMP, false},
    {OSMIUM_DIRTY_DUST, u"zerom_osmium_dirty_dust", u"Osmium Dirty Dust", u"Clean in an Enrichment Chamber.", ZEROM_OSMIUM_DIRTY_DUST, false},
    {OSMIUM_SHARD, u"zerom_osmium_shard", u"Osmium Shard", u"Feed into the Purification Chamber.", ZEROM_OSMIUM_SHARD, false},
    {OSMIUM_SLURRY, u"zerom_osmium_slurry", u"Osmium Slurry", u"Clean in the Chemical Washer.", ZEROM_OSMIUM_SLURRY, false},
    {OSMIUM_CLEAN_SLURRY, u"zerom_osmium_clean_slurry", u"Osmium Clean Slurry", u"Process in the Crystallizer.", ZEROM_OSMIUM_CLEAN_SLURRY, false},
    {OSMIUM_CRYSTAL, u"zerom_osmium_crystal", u"Osmium Crystal", u"Feed into Chemical Injection.", ZEROM_OSMIUM_CRYSTAL, false},
    {CONFIGURATOR, u"zerom_configurator", u"Configurator", u"Use on an item or universal pipe for push/pull. Use on machines to cycle the channel of that face.", ZEROM_CONFIGURATOR, false},
    {SUBSTRATE, u"zerom_substrate", u"Substrate", u"Made with Bio Fuel, water and hydrogen. Used in the Builder and Chemical Injection.", ZEROM_SUBSTRATE, false},
    {COAL_COKE, u"zerom_coke", u"Coal Coke", u"Heat coal in a Coke Oven. Put coke left and iron in the centre for steel. Also supplies 40 carbon in an Infuser.", ZEROM_COKE, false},
    {DECAY_CORE, u"zerom_core", u"Decay Core", u"Recovered from Nuclear Waste in a Waste Barrel. Powers Meka equipment.", ZEROM_CORE, false},
    {MEKA_HELM, u"zerom_helmet", u"MekaSuit Helmet", u"Osmium crystal visor. Wear all four pieces with a charged Gravitational Modulating Unit to fly.", ZEROM_HELMET, false},
    {MEKA_CHEST, u"zerom_chest", u"MekaSuit Bodyarmor", u"An Advanced Energy Cube powers the flight harness. Double-tap jump to fly with the full suit and charged unit.", ZEROM_CHEST, false},
    {MEKA_LEGS, u"zerom_legs", u"MekaSuit Leggings", u"Flexible Substrate joints. Use a Basic Energy Cube and a Decay Core.", ZEROM_LEGS, false},
    {MEKA_BOOTS, u"zerom_boots", u"MekaSuit Boots", u"Cushions six extra blocks of a fall, even without the rest of the suit.", ZEROM_BOOTS, false},
    {MEKA_PICK, u"zerom_pick", u"Meka Pickaxe", u"High durability. Made with a Decay Core and an Advanced Energy Cube.", ZEROM_PICK, false},
    {MEKA_BLADE, u"zerom_blade", u"Meka Blade", u"High durability. Made with a Decay Core and an Advanced Energy Cube.", ZEROM_BLADE, false},
    {GRAVITY_UNIT, u"zerom_gravity_unit", u"Gravitational Modulating Unit", u"Charge on a cube. Use on top of an Ultimate Cube for wireless power. Double-tap jump in a full MekaSuit.", ZEROM_GRAVITY_UNIT, false},
    {MOB_CARD, u"zerom_mob_card", u"Mob Card", u"Carry it. The first mob you kill fills it, and more kills rank it up. Then put it in a Mob Farm.", ZEROM_MOB_CARD, false},
};

static const uint8_t *workshopLocalIcon(int id, int aux)
{
    static const uint8_t *const ore[] = {
        ZEROM_MEK_ORE_WHITE, ZEROM_MEK_ORE_ORANGE, ZEROM_MEK_ORE_MAGENTA, ZEROM_MEK_ORE_LIGHT_BLUE, ZEROM_MEK_ORE_YELLOW, ZEROM_MEK_ORE_LIME, ZEROM_MEK_ORE_PINK
    };
    static_assert(sizeof ore / sizeof *ore == V_OVEN_BRICK + 1, "ore block pictures");
    static const uint8_t *const machines[] = {
        ZEROM_MEK_MACHINE_WHITE, ZEROM_MEK_MACHINE_ORANGE, ZEROM_MEK_MACHINE_MAGENTA, ZEROM_MEK_MACHINE_LIGHT_BLUE,
        ZEROM_MEK_MACHINE_YELLOW, ZEROM_MEK_MACHINE_LIME, ZEROM_MEK_MACHINE_PINK, ZEROM_MEK_MACHINE_GRAY,
        ZEROM_MEK_MACHINE_SILVER, ZEROM_MEK_MACHINE_CYAN, ZEROM_MEK_MACHINE_PURPLE, ZEROM_MEK_MACHINE_BLUE,
        ZEROM_MEK_MACHINE_BROWN, ZEROM_MEK_MACHINE_GREEN, ZEROM_MEK_MACHINE_RED, ZEROM_MEK_MACHINE_BLACK,
        ZEROM_MEK_GAS_WHITE, ZEROM_MEK_GAS_ORANGE, ZEROM_MEK_GAS_MAGENTA, ZEROM_MEK_GAS_LIGHT_BLUE,
        ZEROM_MEK_GAS_YELLOW, ZEROM_MEK_GAS_LIME, ZEROM_MEK_GAS_PINK, ZEROM_MEK_GAS_GRAY,
        ZEROM_MEK_GAS_SILVER, ZEROM_MEK_GAS_CYAN, ZEROM_MEK_GAS_PURPLE, ZEROM_MEK_GAS_BLUE,
        ZEROM_MEK_GAS_BROWN, ZEROM_MEK_GAS_GREEN, ZEROM_MEK_GAS_RED, ZEROM_MEK_GAS_BLACK,
        ZEROM_WORKSHOP_WHITE, ZEROM_WORKSHOP_LIME, ZEROM_WORKSHOP_PINK
    };
    static_assert(sizeof machines / sizeof *machines == NUM_MACHINES, "Recipe fronts");
    if (id >= FIRST_ITEM && id < ITEMS_END) return ITEMS[id - FIRST_ITEM].icon;
    if (aux < 0 || aux >= 16) return nullptr;
    if (id == ORE_ITEM_ID && aux == V_MELT_BRICK) return ZEROM_MEK_ORE_BLUE;
    if (id == ORE_ITEM_ID) return aux <= V_OVEN_BRICK ? ore[aux] : nullptr;
    if (id == MACHINE_ITEM_ID) return machines[aux];
    if (id == GAS_ITEM_ID) return machines[M_GAS + aux];
    if (id == WORKSHOP_ITEM_ID && aux == V_OVEN) return machines[M_OVEN];
    if (id == WORKSHOP_ITEM_ID && aux == 1) return ZEROM_COKE_OVEN;        // the big one, for guides and the page of a pipe. Not an item
    if (id == WORKSHOP_ITEM_ID && aux == V_CLOCHE) return machines[M_CLOCHE];
    if (id == WORKSHOP_ITEM_ID && aux == V_FARM) return machines[M_FARM];
    if (id == WORKSHOP_ITEM_ID && aux == V_SOLAR) return ZEROM_WORKSHOP_SILVER;
    if (id == WORKSHOP_ITEM_ID && aux == V_STAR) return ZEROM_WORKSHOP_CYAN;
    if (id == WORKSHOP_ITEM_ID && aux == V_FOUNDRY) return ZEROM_WORKSHOP_RED;
    if (id == WORKSHOP_ITEM_ID && aux == V_DRILL) return ZEROM_WORKSHOP_PURPLE;
    if (id == WORKSHOP_ITEM_ID && aux >= V_SOLAR2 && aux <= V_SOLAR4) return aux == V_SOLAR2 ? ZEROM_WORKSHOP_BLUE : aux == V_SOLAR3 ? ZEROM_WORKSHOP_BROWN : ZEROM_WORKSHOP_GREEN;
    return nullptr;
}
