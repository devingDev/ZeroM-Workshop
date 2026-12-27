// ---- recipes (Recipes::addShaped / addShapeless format: s row, c key char, i Item* (aux 0), t Block*,
//      z ItemInstance*, g group: S structure, T tool, F food, A armour, M mechanism, V transport, X decoration) ----
static const uint32_t RECIPES_INSTANCE = 0x81DA6570;      // Recipes* (data)
static const uint32_t FN_ADD_SHAPED = 0x813AB3FC;         // (Recipes*, ItemInstance* result, const wchar_t* types, ...)
static const uint32_t FN_ADD_SHAPELESS = 0x813AB91C;
static const uint32_t FN_BUILD_INGREDIENTS = 0x813AD1D8;  // (Recipes*): rebuilds the crafting menu's lists
static const int IRON_INGOT_ID = 265, DIAMOND_ID = 264, REDSTONE_ID = 331, GLASS_ID = 20, HOPPER_ID = 154,
                 DROPPER_ID = 158, CRAFTING_TABLE_ID = 58, CHEST_ID = 54, GOLD_INGOT_ID = 266, EMERALD_ID = 388;
typedef void (*AddRecipeFn)(void *recipes, void *result, const char16_t *types, ...);

static void *newStack(void *item, int count, int aux)
{
    void *ii = gameNew(0x48);
    if (ii)
        gameFn<void *(*)(void *, void *, int, int)>(FN_ITEMINSTANCE_CTOR)(ii, item, count, aux);
    return ii;
}

static void addRecipes()
{
    void *recipes = *static_cast<void **>(gameData(RECIPES_INSTANCE));
    void *iron = itemById(IRON_INGOT_ID), *diamond = itemById(DIAMOND_ID), *redstone = itemById(REDSTONE_ID), *gold = itemById(GOLD_INGOT_ID),
         *glass = itemById(GLASS_ID);
    if (!recipes || !pipeItem || !iron || !diamond || !gold || !redstone || !glass) {
        LOG("recipes not added");
        return;
    }
    AddRecipeFn shaped = gameFn<AddRecipeFn>(FN_ADD_SHAPED), shapeless = gameFn<AddRecipeFn>(FN_ADD_SHAPELESS);
    const int pipeColumn = 52;
    shaped(recipes, newStack(pipeItem, 8, V_PIPE), u"scicigb", u"IGI", (int)u'I', iron, (int)u'G', glass, (int)u'V', pipeColumn);
    // Keep all pipe recipes in one Transport column.
    const int materials[] = {REDSTONE_ID, BUCKET_ID, GOLD_INGOT_ID, DIAMOND_ID};
    shaped(recipes, newStack(pipeItem, 1, V_FILTER), u"sczcigb", u"ER", (int)u'E',
           newStack(pipeItem, 1, V_EXTRACT), (int)u'R', redstone, (int)u'V', pipeColumn);
    int n = 5;
    for (int i = 0; i < 4; ++i) {
        void *core = itemById(materials[i]);
        if (!core)
            continue;
        shaped(recipes, newStack(pipeItem, 4, V_RF + i), u"sscicicigb", u"IGI", u" C ",
               (int)u'I', iron, (int)u'G', glass, (int)u'C', core, (int)u'V', pipeColumn);
        ++n;
    }
    // Last in the Item Pipe column, one step up from the initial selection.
    if (void *bucket = itemById(BUCKET_ID)) {
        shaped(recipes, newStack(pipeItem, 1, V_SINK), u"sscicicigb", u"GBG", u"III",
               (int)u'G', glass, (int)u'B', bucket, (int)u'I', iron, (int)u'V', pipeColumn);
        ++n;
    }
    shapeless(recipes, newStack(pipeItem, 1, V_EXTRACT), u"iiig", pipeItem, redstone, iron, (int)u'V');
    shaped(recipes, newStack(pipeItem, 1, V_CONTROLLER), u"ssscicicig", u"IRI", u"RGR", u"IRI", (int)u'I', iron,
           (int)u'R', redstone, (int)u'G', gold, (int)u'V');
    shaped(recipes, newStack(pipeItem, 8, V_CABLE), u"scicig", u"GRG", (int)u'G', glass, (int)u'R', redstone, (int)u'V');
    void *hopper = itemById(HOPPER_ID), *dropper = itemById(DROPPER_ID), *table = itemById(CRAFTING_TABLE_ID);
    if (table) {
        shaped(recipes, newStack(pipeItem, 1, V_GRID), u"ssscicicicig", u"GGG", u"RTR", u"III", (int)u'G', glass, (int)u'R',
               redstone, (int)u'T', table, (int)u'I', iron, (int)u'V');
        n++;
    }
    if (hopper) {   // z: an ItemInstance ingredient, so the aux value (cable = 9) counts
        shapeless(recipes, newStack(pipeItem, 1, V_IMPORTER), u"zig", newStack(pipeItem, 1, V_CABLE), hopper, (int)u'V');
        n++;
    }
    if (dropper) {
        shapeless(recipes, newStack(pipeItem, 1, V_EXPORTER), u"zig", newStack(pipeItem, 1, V_CABLE), dropper, (int)u'V');
        n++;
    }
    // Armour group: Transport is full, Armour has 7 free entries
    if (void *chest = itemById(CHEST_ID)) {
        shaped(recipes, newStack(pipeItem, 1, V_DRIVE), u"ssscicicig", u"IRI", u"ICI", u"IRI", (int)u'I', iron,
               (int)u'R', redstone, (int)u'C', chest, (int)u'A');
        n++;
    }
    static const int cores[DISK_TIERS] = {IRON_INGOT_ID, GOLD_INGOT_ID, DIAMOND_ID, EMERALD_ID};
    for (int t = 0; t < DISK_TIERS; t++) {
        void *core = itemById(cores[t]);
        if (!diskItems[t] || !core)
            continue;
        shaped(recipes, newStack(diskItems[t], 1, 0), u"ssscicicicig", u"GRG", u"RXR", u"III", (int)u'G', glass,
               (int)u'R', redstone, (int)u'X', core, (int)u'I', iron, (int)u'A');
        n++;
    }
    void *pearl = itemById(ENDER_PEARL_ID);
    if (wirelessItem && pearl) {   // the Storage Grid itself (z: with its aux value) + ender pearl
        shaped(recipes, newStack(wirelessItem, 1, 0), u"sssciciciczg", u"IPI", u"IGI", u"IRI", (int)u'I', iron,
               (int)u'P', pearl, (int)u'R', redstone, (int)u'G', newStack(pipeItem, 1, V_GRID), (int)u'A');
        n++;
    }
    gameFn<void (*)(void *)>(FN_BUILD_INGREDIENTS)(recipes);
    LOG("%d crafting recipes added", n);
}
