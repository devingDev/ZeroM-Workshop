// EU 1.84. Every block drop goes through Block::popResource(Level *, const BlockPos *, stack *), a static
// function, and ore XP through Block::popExperience. vein.inc decides where they land.
namespace vein {
static void *dropRef, *xpRef;

// The seed that stays in the ground when a crop is harvested by hand (harvest.inc).
static struct Spare { int id, aux; bool wanted; } spare;
static bool planted(void *stack)
{
    void *s = spare.wanted && stack ? *static_cast<void **>(stack) : nullptr;
    void *item = s ? field<void *>(s,0x10) : nullptr;
    if (!item || field<int>(s,0x1C) != spare.aux || zitems::itemIdOf(item) != spare.id) return false;
    spare.wanted = false;
    return --field<int>(s,8) <= 0;                // the caller still owns the stack and frees it
}

static void popResource(Level *level, const Pos *p, void *stack)
{
    if (planted(stack)) return;
    ZEROM_NEXT(popResource,dropRef,level,landing(level,p),stack);
}
static void popExperience(void *block, Level *level, const Pos *p, int amount)
{
    ZEROM_NEXT(popExperience,xpRef,block,level,landing(level,p),amount);
}
static bool installDrops()
{
    dropRef = zm->hookGameFunction(0x81060096,(const void *)popResource);
    xpRef = zm->hookGameFunction(0x810606EA,(const void *)popExperience);
    return dropRef && xpRef;
}
} // namespace vein
