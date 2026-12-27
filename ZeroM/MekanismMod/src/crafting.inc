// 4J shaped recipes: s row, c key, i Item* (aux 0), t Block*, z ItemInstance*, g tab, b column type.
// IDs >=1024 default to their block's type, even for standalone items. Supply the column
// explicitly on these recipes or they overflow the 12 visible columns of the table.
static const int CRAFT_WORKSTATIONS = 30, CRAFT_INGOTS = 31;
// The flight unit takes the Star Core of the Mars Warden, an item that only exists once every mod has made its own.
// It shares the body armour column. Crafting uses up an elite cube, then a placed cube charges the unit from its stored FE.
static void addFlightRecipe()
{
    void *recipes = *static_cast<void **>(gameData(RECIPES_INSTANCE)), *star = itemById(STAR_CORE_ITEM);
    if (!star) star = itemById(368);                             // no BeyondMod: an Ender Pearl
    if (!recipes || !gasItem || !ourItem(GRAVITY_UNIT) || !star) return;
    gameFn<AddRecipeFn>(FN_ADD_SHAPED)(recipes,newStack(ourItem(GRAVITY_UNIT),1,0),u"sssciciciciczgb",u"APA",u"CEC",u"S S",
        (int)u'A',ourItem(REINFORCED_ALLOY),(int)u'C',ourItem(DECAY_CORE),(int)u'P',star,(int)u'S',ourItem(SUBSTRATE),
        (int)u'E',newStack(gasItem,1,M_ELITE_CUBE-M_GAS),(int)u'A',8);
    gameFn<void (*)(void *)>(FN_BUILD_INGREDIENTS)(recipes);
}
// The small oven is the later, fast one: it needs titanium from the Moon, and BeyondMod makes its items after ours.
static void addCompactOven()
{
    void *recipes = *static_cast<void **>(gameData(RECIPES_INSTANCE)), *titanium = itemById(1381);
    if (!titanium) titanium = itemById(264);
    if (!recipes || !workshopItem || !oreItem || !titanium) return;
    gameFn<AddRecipeFn>(FN_ADD_SHAPED)(recipes,newStack(workshopItem,1,V_OVEN),u"sssczcicigb",u"BTB",u"TFT",u"BTB",
        (int)u'B',newStack(oreItem,1,V_OVEN_BRICK),(int)u'T',titanium,(int)u'F',itemById(FURNACE),(int)u'S',CRAFT_WORKSTATIONS);
    gameFn<void (*)(void *)>(FN_BUILD_INGREDIENTS)(recipes);
}
// The Big Smeltery starts from the small one, which KitchenMod makes after our items.
static void addFoundry()
{
    void *recipes = *static_cast<void **>(gameData(RECIPES_INSTANCE)), *small = itemById(ZM_BLOCK_FORGE + 0x300), *steel = ourItem(STEEL_INGOT), *alloy = ourItem(INFUSED_ALLOY);
    if (!recipes || !workshopItem || !oreItem || !small || !steel || !alloy) return;
    AddRecipeFn shaped = gameFn<AddRecipeFn>(FN_ADD_SHAPED);
    shaped(recipes,newStack(oreItem,9,V_MELT_BRICK),u"ssscicicigb",u"BGB",u"GSG",u"BGB",
        (int)u'B',itemById(336),(int)u'G',itemById(GRAVEL),(int)u'S',steel,(int)u'S',CRAFT_WORKSTATIONS);
    shaped(recipes,newStack(workshopItem,1,V_FOUNDRY),u"sssciciczgb",u"SAS",u"AMA",u"SAS",
        (int)u'S',steel,(int)u'A',alloy,(int)u'M',newStack(small,1,1),(int)u'S',CRAFT_WORKSTATIONS);
    gameFn<void (*)(void *)>(FN_BUILD_INGREDIENTS)(recipes);
}
static void addRecipes()
{
    void *recipes = *static_cast<void **>(gameData(RECIPES_INSTANCE));
    void *osmium = ourItem(OSMIUM_INGOT), *steel = ourItem(STEEL_INGOT), *casing = ourItem(STEEL_CASING),
         *basic = ourItem(BASIC_CIRCUIT), *advanced = ourItem(ADVANCED_CIRCUIT), *alloy = ourItem(INFUSED_ALLOY);
    void *iron = itemById(IRON_INGOT), *redstone = itemById(REDSTONE), *glass = itemById(GLASS), *furnace = itemById(FURNACE),
         *piston = itemById(PISTON);
    if (!recipes || !osmium || !steel || !casing || !basic || !advanced || !alloy || !iron || !redstone || !glass ||
        !furnace || !piston || !oreItem || !machineItem) {
        LOG("recipes not added");
        return;
    }
    AddRecipeFn shaped = gameFn<AddRecipeFn>(FN_ADD_SHAPED);
    // metal block <-> 9 ingots, like the vanilla ones (group D, the metal blocks' slot)
    shaped(recipes, newStack(oreItem, 1, V_STEEL_BLOCK), u"ssscig", u"###", u"###", u"###", (int)u'#', steel, (int)u'D');
    shaped(recipes, newStack(steel, 9, 0), u"sczgb", u"#", (int)u'#', newStack(oreItem, 1, V_STEEL_BLOCK), (int)u'D', CRAFT_INGOTS);
    shaped(recipes, newStack(oreItem, 1, V_OSMIUM_BLOCK), u"ssscig", u"###", u"###", u"###", (int)u'#', osmium, (int)u'D');
    shaped(recipes, newStack(osmium, 9, 0), u"sczgb", u"#", (int)u'#', newStack(oreItem, 1, V_OSMIUM_BLOCK), (int)u'D', CRAFT_INGOTS);
    // parts
    shaped(recipes, newStack(casing, 1, 0), u"ssscicicigb", u"SGS", u"GOG", u"SGS", (int)u'S', steel, (int)u'G', glass,
           (int)u'O', osmium, (int)u'S', CRAFT_WORKSTATIONS);
    shaped(recipes, newStack(advanced, 1, 0), u"scicigb", u"ACA", (int)u'A', alloy, (int)u'C', basic, (int)u'S', CRAFT_WORKSTATIONS);
    // Three times this is a Coke Oven. No powered components.
    shaped(recipes,newStack(oreItem,9,V_OVEN_BRICK),u"ssscicicigb",u"BCB",u"CKC",u"BCB",
           (int)u'B',itemById(336),(int)u'C',itemById(COBBLESTONE),(int)u'K',itemById(COAL),(int)u'S',CRAFT_WORKSTATIONS);
    if (workshopItem) {
        // The normal workstation column is full. Armor has one free column after Pipez.
        if (void *bucket = itemById(BUCKET))
            shaped(recipes,newStack(workshopItem,1,V_CLOCHE),u"ssscicicicigb",u"GGG",u"GCG",u"SBS",
                   (int)u'G',glass,(int)u'C',basic,(int)u'S',steel,(int)u'B',bucket,
                   (int)u'A',CRAFT_WORKSTATIONS);
    }
    // Pipez registers its recipes before our steel exists, so the Waystone
    // is added here. It shares the Cloche column in Armor. Makes a pair.
    if (void *pipes = itemById(ZM_BLOCK_PIPEZ))
        shaped(recipes,newStack(pipes,2,waystone::DATA),u"ssscicicicicigb",u"CGC",u"ORO",u"CSC",
               (int)u'C',itemById(COBBLESTONE),(int)u'G',glass,(int)u'O',osmium,(int)u'R',redstone,(int)u'S',steel,
               (int)u'A',CRAFT_WORKSTATIONS);
    // Also from Pipez, and also third in this column. Vanilla parts, for the first evening.
    if (void *pack = itemById(1016))
        shaped(recipes,newStack(pack,1,0),u"ssscicicigb",u"SLS",u"LCL",u"LLL",
               (int)u'S',itemById(287),(int)u'L',itemById(334),(int)u'C',itemById(54),
               (int)u'A',CRAFT_WORKSTATIONS);
    // The Builder's Wand is Pipez too. Fourth in this column.
    if (void *wand = itemById(1017))
        shaped(recipes,newStack(wand,1,0),u"ssscicicigb",u" GP",u" SG",u"S  ",
               (int)u'G',itemById(266),(int)u'P',itemById(368),(int)u'S',itemById(280),
               (int)u'A',CRAFT_WORKSTATIONS);
    // The Mob Farm and its card end the column.
    if (workshopItem && ourItem(MOB_CARD)) {
        shaped(recipes,newStack(workshopItem,1,V_FARM),u"ssscicicicicigb",u"GGG",u"ACA",u"SDS",
               (int)u'G',glass,(int)u'A',alloy,(int)u'C',casing,(int)u'S',steel,(int)u'D',advanced,
               (int)u'A',CRAFT_WORKSTATIONS);
        shaped(recipes,newStack(ourItem(MOB_CARD),1,0),u"ssscicicigb",u" S ",u"LCL",u" S ",
               (int)u'S',itemById(287),(int)u'L',itemById(334),(int)u'C',basic,
               (int)u'A',CRAFT_WORKSTATIONS);
    }
    // Solar panels. From the Titanium one on they need finds of the Moon and Mars, Beyond's items exist after ours: see starRecipe there.
    if (workshopItem) {
        shaped(recipes,newStack(workshopItem,1,V_SOLAR),u"ssscicicicicigb",u"GGG",u"RCR",u"ISI",
               (int)u'G',glass,(int)u'R',redstone,(int)u'C',basic,(int)u'I',iron,(int)u'S',steel,(int)u'A',CRAFT_WORKSTATIONS);
        shaped(recipes,newStack(workshopItem,1,V_SOLAR2),u"sczcigb",u"PSP",(int)u'P',newStack(workshopItem,1,V_SOLAR),(int)u'S',casing,(int)u'A',CRAFT_WORKSTATIONS);
        shaped(recipes,newStack(workshopItem,1,V_SOLAR3),u"sczcigb",u"PCP",(int)u'P',newStack(workshopItem,1,V_SOLAR2),(int)u'C',advanced,(int)u'A',CRAFT_WORKSTATIONS);
    }
    // After the three early panels and before Beyond registers the space tiers.
    if (void *stoneWand = itemById(1018))
        shaped(recipes,newStack(stoneWand,1,0),u"ssscicigb",u" CC",u" SC",u"S  ",
               (int)u'C',itemById(COBBLESTONE),(int)u'S',itemById(280),(int)u'A',CRAFT_WORKSTATIONS);
    if (gasItem && ourItem(DECAY_CORE)) {
        const int bases[] = {310,311,312,313,278,276};
        // Vita workstation variants stop scrolling after 48. Match the
        // diamond item's native base type so gear shares its existing column.
        const int columns[] = {7,8,9,10,3,1};
        for (int id = MEKA_HELM; id <= MEKA_BLADE; ++id) {
            void *base = itemById(bases[id-MEKA_HELM]);
            if (!base || !ourItem(id)) continue;
            // Lightweight pieces use a basic cell and one job-specific pair.
            // The chest harness, pick and blade retain the advanced cell.
            int trim = id == MEKA_HELM ? OSMIUM_CRYSTAL : id == MEKA_LEGS ? SUBSTRATE : id == MEKA_BOOTS ? 288 : 0;
            if (trim) {
                if (void *part = anyItem(trim))
                    shaped(recipes,newStack(ourItem(id),1,0),u"sssciciciciczgb",u"ACA",u"XDX",u" E ",
                           (int)u'A',ourItem(REINFORCED_ALLOY),(int)u'C',ourItem(DECAY_CORE),
                           (int)u'D',base,(int)u'X',part,(int)u'E',newStack(gasItem,1,M_CUBE-M_GAS),
                           (int)u'A',columns[id-MEKA_HELM]);
            } else {
                shaped(recipes,newStack(ourItem(id),1,0),u"sssciciciczgb",u"ACA",u" D ",u" E ",
                       (int)u'A',ourItem(REINFORCED_ALLOY),(int)u'C',ourItem(DECAY_CORE),
                       (int)u'D',base,(int)u'E',newStack(gasItem,1,M_ADV_CUBE-M_GAS),
                       (int)(id == MEKA_CHEST ? u'A' : u'T'),columns[id-MEKA_HELM]);
            }
        }
    }
    // Three steel for the first generator and infuser.
    shaped(recipes, newStack(machineItem, 1, M_INFUSE), u"ssscicicicicig", u"SFS", u"ROR", u"IFI", (int)u'I', iron, (int)u'S', steel,
           (int)u'F', furnace, (int)u'R', redstone, (int)u'O', osmium, (int)u'S');
    if (void *bio = ourItem(BIO_FUEL))   // Bio-Generator: Bio Fuel, redstone, iron, a furnace, a circuit
        shaped(recipes, newStack(machineItem, 1, M_BIO), u"ssscicicicicig", u"RBR", u"IFI", u"ICI", (int)u'R', redstone,
               (int)u'B', bio, (int)u'I', iron, (int)u'F', furnace, (int)u'C', basic, (int)u'S');
    shaped(recipes, newStack(machineItem, 1, M_GENERATOR), u"ssscicicicicig", u"ISI", u"OFO", u"IRI", (int)u'I', iron, (int)u'S', steel,
           (int)u'O', osmium, (int)u'F', furnace, (int)u'R', redstone, (int)u'S');
    // the processing machines: Steel Casing + Basic Control Circuits
    shaped(recipes, newStack(machineItem, 1, M_ENRICH), u"ssscicicicig", u"RCR", u"ISI", u"RCR", (int)u'R', redstone,
           (int)u'C', basic, (int)u'I', iron, (int)u'S', casing, (int)u'S');
    // The native menu uses aux -1 for block ingredients with any facing.
    // Supply a fresh ingredient stack for each recipe, as the game owns it.
    shaped(recipes, newStack(machineItem, 1, M_CRUSH), u"sssciciczcig", u"RCR", u"PSP", u"RCR", (int)u'R', redstone,
           (int)u'C', basic, (int)u'P', newStack(piston,1,-1), (int)u'S', casing, (int)u'S');
    shaped(recipes, newStack(machineItem, 1, M_SMELT), u"ssscicicicig", u"RCR", u"GSG", u"RCR", (int)u'R', redstone,
           (int)u'C', basic, (int)u'G', glass, (int)u'S', casing, (int)u'S');
    shaped(recipes, newStack(machineItem, 1, M_SEPARATOR), u"ssscicicicig", u"ICI", u"GSG", u"ICI",
           (int)u'I', iron, (int)u'C', basic, (int)u'G', glass, (int)u'S', casing, (int)u'S');
    if (gasItem)
        shaped(recipes, newStack(gasItem, 1, 0), u"sssciciciczg", u"ACA", u"GHG", u"ACA",
               (int)u'A', alloy, (int)u'C', advanced, (int)u'G', glass, (int)u'H', newStack(machineItem, 1, M_GENERATOR), (int)u'S');
    // factories: basic = the machine + osmium, circuits, redstone; advanced = basic + infused alloy, advanced
    // circuits; elite = advanced + reinforced alloy, advanced circuits (Mekanism's tier installers, in one step)
    if (void *reinforced = ourItem(REINFORCED_ALLOY))
        for (int b = 0; b < 3; b++) {
            int f = M_FACTORY + b * 3;
            shaped(recipes, newStack(machineItem, 1, f), u"sssciciciczg", u"RCR", u"OMO", u"RCR", (int)u'R', redstone,
                   (int)u'C', basic, (int)u'O', osmium, (int)u'M', newStack(machineItem, 1, b), (int)u'S');
            shaped(recipes, newStack(machineItem, 1, f + 1), u"sssciciczg", u"ACA", u"CFC", u"ACA", (int)u'A', alloy,
                   (int)u'C', advanced, (int)u'F', newStack(machineItem, 1, f), (int)u'S');
            shaped(recipes, newStack(machineItem, 1, f + 2), u"sssciciczg", u"ACA", u"CFC", u"ACA", (int)u'A',
                   reinforced, (int)u'C', advanced, (int)u'F', newStack(machineItem, 1, f + 1), (int)u'S');
        }
    // upgrades (Mekanism 10: glass, alloy, a dust in the middle)
    static const int UP_DUST[NUM_UP] = {OSMIUM_DUST, GOLD_DUST, STEEL_DUST};
    for (int k = 0; k < NUM_UP; k++)
        if (void *u = ourItem(UP_ITEM[k]))
            shaped(recipes, newStack(u, 1, 0), u"ssscicicigb", u" G ", u"ADA", u" G ", (int)u'G', glass, (int)u'A', alloy,
                   (int)u'D', ourItem(UP_DUST[k]), (int)u'S', CRAFT_WORKSTATIONS);
    if (gasItem && ourItem(QUARRY_CARD) && ourItem(ENRICHED_DIAMOND)) {
        // The alternate ore recipe also works in fully explored Vita worlds.
        shaped(recipes, newStack(oreItem, 1, V_URANIUM), u"scicigb", u"ODO",
               (int)u'O', ourItem(OSMIUM_DUST), (int)u'D', ourItem(ENRICHED_DIAMOND), (int)u'S', CRAFT_WORKSTATIONS);
        shaped(recipes, newStack(oreItem, 6, V_CASING), u"ssscicicigb", u"SGS", u"GIG", u"SGS",
               (int)u'S', steel, (int)u'G', glass, (int)u'I', iron, (int)u'S', CRAFT_WORKSTATIONS);
        shaped(recipes, newStack(gasItem, 1, M_REACTOR - M_GAS), u"ssscicicicigb", u"ACA", u"XSX", u"ACA",
               (int)u'A', ourItem(REINFORCED_ALLOY), (int)u'C', advanced, (int)u'S', casing,
               (int)u'X', ourItem(OSMIUM_CRYSTAL), (int)u'S', CRAFT_WORKSTATIONS);
        shaped(recipes, newStack(gasItem, 1, M_BUILDER - M_GAS), u"sssciciczcigb", u"ACA", u"PSP", u"ACA",
               (int)u'A', ourItem(SUBSTRATE), (int)u'C', advanced, (int)u'P', newStack(piston,1,-1),
               (int)u'S', casing, (int)u'S', CRAFT_WORKSTATIONS);
        shaped(recipes, newStack(gasItem, 1, M_BARREL - M_GAS), u"ssscicigb", u"SSS", u"S S", u"SCS",
               (int)u'S', steel, (int)u'C', basic, (int)u'S', CRAFT_WORKSTATIONS);
        shaped(recipes, newStack(ourItem(QUARRY_CARD), 1, 0), u"ssscicicigb", u"GGG", u"RCR", u"GGG",
               (int)u'G', glass, (int)u'R', redstone, (int)u'C', basic, (int)u'S', CRAFT_WORKSTATIONS);
    }
    if (gasItem && ourItem(REINFORCED_ALLOY) && ourItem(ENRICHED_DIAMOND)) {
        shaped(recipes, newStack(gasItem,1,M_CUBE-M_GAS), u"ssscicicicigb", u"RCR",u"ISI",u"RCR",
               (int)u'R',redstone,(int)u'C',basic,(int)u'I',steel,(int)u'S',casing,(int)u'S',CRAFT_WORKSTATIONS);
        void *tiers[] = {alloy,ourItem(REINFORCED_ALLOY),ourItem(ENRICHED_DIAMOND)};
        for (int i = 0; i < 3; ++i)
            shaped(recipes,newStack(gasItem,1,M_ADV_CUBE+i-M_GAS),u"sssciciczgb",u"ACA",u"CSC",u"ACA",
                   (int)u'A',tiers[i],(int)u'C',advanced,(int)u'S',newStack(gasItem,1,M_CUBE+i-M_GAS),
                   (int)u'S',CRAFT_WORKSTATIONS);
        // Same chassis and control board, different centre material on each side.
        void *parts[] = {glass, nullptr, ourItem(OSMIUM_SHARD), itemById(BUCKET), ourItem(ENRICHED_DIAMOND)};
        for (int i = 0; i < 5; ++i)
            if (parts[i])
                shaped(recipes,newStack(gasItem,1,M_PURIFY+i-M_GAS),u"ssscicicicigb",u"SCS",u"PBP",u"SCS",
                       (int)u'S',steel,(int)u'C',advanced,(int)u'P',parts[i],(int)u'B',casing,(int)u'S',CRAFT_WORKSTATIONS);
    }
    // One osmium ore gives enough clumps to unlock injection. Each tier can
    // supply its successor without requiring the next tier's machinery.
    if (gasItem && ourItem(CONFIGURATOR) && ourItem(SUBSTRATE)) {
        shaped(recipes,newStack(gasItem,1,M_INJECT-M_GAS),u"ssscicicicigb",u"SCS",u"PBP",u"SCS",
               (int)u'S',ourItem(SUBSTRATE),(int)u'C',advanced,(int)u'P',ourItem(OSMIUM_CLUMP),
               (int)u'B',casing,(int)u'S',CRAFT_WORKSTATIONS);
        shaped(recipes,newStack(gasItem,1,M_PRC-M_GAS),u"sssciciczcigb",u"GCG",u"PBP",u"GCG",
               (int)u'G',glass,(int)u'C',advanced,(int)u'P',newStack(piston,1,-1),
               (int)u'B',casing,(int)u'S',CRAFT_WORKSTATIONS);
        shaped(recipes,newStack(gasItem,1,M_FLUID_TANK-M_GAS),u"ssscicigb",u"IGI",u"G G",u"IGI",
               (int)u'I',iron,(int)u'G',glass,(int)u'S',CRAFT_WORKSTATIONS);
        shaped(recipes,newStack(gasItem,1,M_CHEM_TANK-M_GAS),u"ssscicicigb",u"SGS",u"GCG",u"SGS",
               (int)u'S',steel,(int)u'G',glass,(int)u'C',basic,(int)u'S',CRAFT_WORKSTATIONS);
        shaped(recipes,newStack(ourItem(CONFIGURATOR),1,0),u"ssscicigb",u"I I",u" R ",u" I ",
               (int)u'I',iron,(int)u'R',redstone,(int)u'S',CRAFT_WORKSTATIONS);
    }
    gameFn<void (*)(void *)>(FN_BUILD_INGREDIENTS)(recipes);
    // smelting
    addSmelting(ORE_ITEM_ID, V_ORE, OSMIUM_INGOT, 0.7f);
    addSmelting(OSMIUM_DUST, 0, OSMIUM_INGOT, 0.2f);
    addSmelting(IRON_DUST, 0, IRON_INGOT, 0.2f);
    addSmelting(GOLD_DUST, 0, GOLD_INGOT, 0.2f);
    addSmelting(STEEL_DUST, 0, STEEL_INGOT, 0.2f);
    LOG("recipes registered, gas generator %s", gasItem ? "available" : "unavailable");
}
