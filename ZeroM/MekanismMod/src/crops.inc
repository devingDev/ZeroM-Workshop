// What the Garden Cloche grows. The planted item stays in the machine. Every crop takes the same
// time, power and water, and each harvest is worth 4 Bio Fuel in the Crusher, so no plant is the
// best one. Nether Wart is for potions and makes no fuel.
struct Crop {
    int plant, product, yield;
    bool fuel;
    const char *name;   // "Growing ..."
};
static const Crop CROPS[] = {
    {WHEAT_SEEDS, WHEAT, 1, true, "wheat"},
    {CARROT, CARROT, 2, true, "carrots"},
    {POTATO, POTATO, 2, true, "potatoes"},
    {BEETROOT_SEEDS, BEETROOT, 2, true, "beetroot"},
    {SUGAR_CANE, SUGAR_CANE, 2, true, "sugar cane"},
    {CACTUS, CACTUS, 2, true, "cactus"},
    {PUMPKIN_SEEDS, PUMPKIN, 1, true, "pumpkins"},
    {MELON_SEEDS, MELON_SLICE, 4, true, "melons"},
    {NETHER_WART, NETHER_WART, 2, false, "nether wart"},
    // The Kitchen's crops, in the order of farm::LIST.
#define KITCHEN(n, label) {farm::plantedOf(n), farm::produceOf(n), 2, true, label}
    KITCHEN(0, "tomatoes"), KITCHEN(1, "onions"), KITCHEN(2, "garlic"), KITCHEN(3, "cabbages"),
    KITCHEN(4, "spinach"), KITCHEN(5, "corn"), KITCHEN(6, "rice"), KITCHEN(7, "beans"),
    KITCHEN(8, "cucumbers"), KITCHEN(9, "eggplants"), KITCHEN(10, "bell peppers"), KITCHEN(11, "chili"),
    KITCHEN(12, "strawberries"), KITCHEN(13, "blueberries"), KITCHEN(14, "grapes"), KITCHEN(15, "pineapples"),
#undef KITCHEN
};
static const Crop *cropOf(const Slot &s)
{
    if (!s.item || s.aux || s.tagged) return nullptr;
    for (const Crop &c : CROPS)
        if (s.item == itemById(c.plant)) return &c;
    return nullptr;
}
