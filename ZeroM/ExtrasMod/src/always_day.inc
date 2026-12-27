// The loader calls tick on the server thread before queued menu commands.
// Only change the solo host's overworld. A queued button tap must still
// belong to the same live player when it reaches the server.
namespace alwaysDay {
static bool localOverworld(void *owner)
{
    if (!owner || owner != zm->Server || !zm->Player || zitems::field<int>(owner,0x248) != 0)
        return false;
    auto *player = static_cast<ServerPlayer *>(owner);
    Level *level = player->getLevel();
    // Share the native local-socket, single-player and mini-game checks
    // with Keep Inventory. Its preference is independent of this one.
    return level && !zitems::field<uint8_t>(level,0x170) && keepInventory::localWorld(player);
}

static void napTick(void *owner);   // nap.inc

// Never write the preferences file or format a label on the server. If
// the main queue was full, retry once on each following server tick.
static bool savePending;
static void saveDayOption(void *) { publishFeature(F_ALWAYS_DAY); }
static void queueSave()
{
    savePending = zm->runOnMainThread(saveDayOption,nullptr) != 0;
}

// Both Set night and the developer night command call this after success.
// Disable the lock immediately so the next tick cannot undo the request.
static void nightApplied(void *)
{
    if (setFeature(F_ALWAYS_DAY,false)) queueSave();
}

static void tick(void *owner)
{
    foodInfo::tick(owner);   // the loader has one tick service for Extras
    if (savePending) queueSave();
    napTick(owner);
    if (!featureEnabled(F_ALWAYS_DAY) || !localOverworld(owner)) return;
    // Level::forceDayTime syncs the same day's noon to the client without
    // touching the simulation counter, game rules or weather.
    daylight::Change ignored;
    daylight::set(zm->gameTextBase,zm->gameDataBase,false,ignored);
}

template<bool Night> static void applyTime(void *owner)
{
    daylight::Change change;
    if (!localOverworld(owner) ||
        !daylight::set(zm->gameTextBase,zm->gameDataBase,Night,change)) {
        LOG("Daylight needs a loaded solo overworld");
        return;
    }
    if (Night) nightApplied(nullptr);
    LOG("Daylight %d -> %d, tick delta %d",change.before,change.after,change.tickDelta);
}

static void requestTime(void *night)
{
    void *owner = zm ? zm->Server : nullptr;
    if (!owner || !zm->runOnServerTick ||
        zm->runOnServerTick(night ? applyTime<true> : applyTime<false>,owner) != 0)
        LOG("Could not queue daylight change");
}

static bool install()
{
    return zm->apiVersion >= 9 && zm->registerService &&
           zm->registerService("extras.daylight.v1",reinterpret_cast<void *>(tick)) == 0 &&
           zm->registerService("extras.night.v1",reinterpret_cast<void *>(nightApplied)) == 0;
}
} // namespace alwaysDay
