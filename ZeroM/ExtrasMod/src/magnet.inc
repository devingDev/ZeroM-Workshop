// Item magnet. A dropped item near the player is picked up as if they had
// walked into it. ItemEntity::playerTouch does everything else: owner,
// a partly full bag, statistics, the pickup animation and the removal.
// Crouching does not pause it: holding Down for a vein toggles sneaking.
namespace magnet {
using zitems::field;
using zitems::gameFn;

static const uint32_t ITEM_TICK = 0x81230382, PLAYER_TOUCH = 0x81231824;
static const uint32_t IS_SPECTATOR = 0x81856A56;           // ServerPlayer
static const uint32_t LEVEL = 0xFC, POSITION = 0x118, REMOVED = 0x197;
static const uint32_t AGE = 0x350, PICKUP_DELAY = 0x354;
static const uint32_t THROWER_SIZE = 0x370;                // of the string saved as "Thrower" (0x81230E8C)
static const double REACH = 5.0;
static const int EVERY = 4;                                // ticks between tries for one item

static void *tickRef;

static bool near(void *item, void *player)
{
    double sum = 0;
    for (int i = 0; i < 3; ++i) {
        double d = field<double>(item,POSITION + 8 * i) - field<double>(player,POSITION + 8 * i);
        sum += d * d;
    }
    return sum <= REACH * REACH;
}

// An item that merged into another one is marked removed but still ticks
// once in the same pass. Picking it up would double it.
static bool ready(void *item)
{
    return !field<uint8_t>(item,REMOVED) && field<int>(item,PICKUP_DELAY) == 0 &&
           field<int>(item,THROWER_SIZE) == 0 &&           // thrown on purpose: leave it there
           field<int>(item,AGE) % EVERY == 0;
}

static void pull(void *item)
{
    void *level = field<void *>(item,LEVEL);
    if (!level || field<uint8_t>(level,0x170) || !ready(item)) return;
    auto *player = static_cast<ServerPlayer *>(zm->Server);
    if (!player || player->getLevel() != level || !near(item,player) ||
        !keepInventory::localWorld(player) || !player->isAlive() ||
        gameFn<bool (*)(void *)>(IS_SPECTATOR)(player)) return;
    gameFn<void (*)(void *,void *)>(PLAYER_TOUCH)(item,static_cast<Level *>(level)->players().begin());
}

static void itemTick(void *item)
{
    if (featureEnabled(F_MAGNET)) {
        pull(item);
        if (field<uint8_t>(item,REMOVED)) return;
    }
    ZEROM_NEXT(itemTick,tickRef,item);
}

static bool install()
{
    tickRef = zm->hookGameFunction(ITEM_TICK,reinterpret_cast<const void *>(itemTick));
    return tickRef != nullptr;
}
} // namespace magnet
