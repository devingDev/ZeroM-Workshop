// v1.84 asks GameRules::getBoolean(2) at server death (8184A78E),
// client death (81334746), XP reward (8133D5C6) and respawn (81855B20).
// That function starts with a PC-relative jump table. Its keep-inventory
// case reads host option 25 at 811D67D8. Override only that option during
// those callbacks. The stored host options never change. A player saved
// while protected and dead gets one marker for the next respawn.
namespace keepInventory {
using zitems::field;

static const uint32_t APP = 0x81DF8BC8, GET_HOST_OPTION = 0x8167E820;
static const int KEEP = 0x19, MINI_GAME = 0x1F;
static void *dieRef, *clientRef, *rewardRef, *restoreRef, *destructorRef, *optionRef;
static void *saveRef, *loadRef;
static int serverThread, clientThread;

// The game can ask for options on several threads at once. The server
// and the local client each have one game thread and may overlap.
struct RuleScope {
    int &thread;
    int previous;
    bool entered;

    RuleScope(int &slot, bool enabled)
        : thread(slot), previous(__atomic_load_n(&slot, __ATOMIC_RELAXED)), entered(false)
    {
        if (!enabled && !previous) return;
        int current = sceKernelGetThreadId();
        if (current <= 0 || (previous && previous != current)) return;
        __atomic_store_n(&thread, enabled ? current : 0, __ATOMIC_RELAXED);
        entered = true;
    }

    ~RuleScope() { if (entered) __atomic_store_n(&thread, previous, __ATOMIC_RELAXED); }
};

static uint32_t hostOption(void *app, int option)
{
    if (option == KEEP && app == zitems::gameData(APP)) {
        int server = __atomic_load_n(&serverThread, __ATOMIC_RELAXED);
        int client = __atomic_load_n(&clientThread, __ATOMIC_RELAXED);
        if (server > 0 || client > 0) {
            int current = sceKernelGetThreadId();
            if (current > 0 && (current == server || current == client)) return 1;
        }
    }
    return ZEROM_NEXT(hostOption, optionRef, app, option);
}

static bool soloHost(ServerPlayer *player, bool retiring)
{
    if (!player || field<uint8_t>(player, 0x801)) return false; // guest
    // PlayerList starts with the server-wide vector (8185F592, 81835A2A).
    // A dead player can have left the level and, during restoreFrom, the
    // server roster. Another resident, even in a different dimension, fails.
    void *server = *static_cast<void **>(zitems::gameData(0x81DABBB0));
    auto *players = server ? field<GameVector<ServerPlayer> *>(server, 0x14) : nullptr;
    if (!players) return false;
    if (players->size() == 0) {
        if (!retiring) return false;
    } else if (players->size() != 1 || (*players)[0] != player) return false;
    // Same local-socket check as the game at 81857622..81857630.
    void *listener = field<void *>(player, 0x8B4);
    void *connection = listener ? field<void *>(listener, 8) : nullptr;
    void *socket = connection ? field<void *>(connection, 0) : nullptr;
    return socket && field<uint8_t>(socket, 1) &&
           !zitems::gameFn<decltype(&hostOption)>(GET_HOST_OPTION)(zitems::gameData(APP), MINI_GAME);
}

// Shared by Always Day, independent of the Keep Inventory hook status.
static bool localWorld(ServerPlayer *player)
{
    if (!player || zm->Server != player) return false;
    Level *level = player->getLevel();
    return level && level->players().size() == 1 && level->players()[0] == player &&
           soloHost(player, false);
}

// Compare identities only. All reads of player fields use a live argument
// from a game callback. A stale destructor cannot retire a different player.
struct Identity {
    Player *value;
    Player *get() const { return __atomic_load_n(&value, __ATOMIC_RELAXED); }
    bool matches(Player *p) const { return p && get() == p; }
    void set(Player *p) { __atomic_store_n(&value, p, __ATOMIC_RELAXED); }
    bool take(Player *p)
    {
        return p && __atomic_compare_exchange_n(&value, &p, nullptr, false,
                                                 __ATOMIC_RELAXED, __ATOMIC_RELAXED);
    }
};
static Identity protectedDeath, loadedDeath, dropped;
static Player *owner() { return protectedDeath.get(); }

static void clear(Player *player)
{
    protectedDeath.take(player);
    loadedDeath.take(player);
    dropped.take(player);
}

#include "keep_inventory_save.inc"

// Loading runs before the title attaches the player's socket and guest
// flag. Validate those when the game first needs the marker. XP and
// respawn must agree even if the option changes in between.
static bool protects(Player *player)
{
    if (protectedDeath.matches(player)) return true;
    if (!loadedDeath.take(player)) return false;
    if (player->getHealth() != 0.0f || !soloHost(static_cast<ServerPlayer *>(player), true)) {
        dropped.set(player);
        return false;
    }
    protectedDeath.set(player);
    return true;
}

static void die(ServerPlayer *player, const void *source)
{
    bool keep = protects(player) || (optionRef && !dropped.matches(player) &&
                featureEnabled(F_KEEP_INVENTORY) && localWorld(player));
    RuleScope scope(serverThread, keep);
    if (keep && scope.entered) protectedDeath.set(player);
    else if (player && player == zm->Server) dropped.set(player);
    ZEROM_NEXT(die, dieRef, player, source);
    if (keep && scope.entered) LOG("Keep inventory: local death");
}

static void clientDie(Player *player, const void *source)
{
    Player *old = owner();
    RuleScope scope(clientThread, old && old == zm->Server && player && player == zm->Player);
    ZEROM_NEXT(clientDie, clientRef, player, source);
}

static int reward(Player *player, GameSharedPtr<Player> *killer)
{
    // LivingEntity::tickDeath can ask for orbs 20 ticks after die().
    RuleScope scope(serverThread, protects(player));
    return ZEROM_NEXT(reward, rewardRef, player, killer);
}

static void restore(ServerPlayer *replacement, GameSharedPtr<Player> *old, bool keepEverything)
{
    // The old entity has left the level by now. Match the actual source
    // passed to restoreFrom, even if ZeroM already sees the new player.
    // Preserve the End-return flag. Setting it would also copy dead HP.
    Player *player = old ? old->ptr : nullptr;
    bool keep = !keepEverything && protects(player);
    clear(player);
    RuleScope scope(serverThread, keep);
    ZEROM_NEXT(restore, restoreRef, replacement, old, keepEverything);
    if (keep && scope.entered) LOG("Keep inventory: native respawn");
}

static ServerPlayer *destroy(ServerPlayer *player)
{
    clear(player);
    return ZEROM_NEXT(destroy, destructorRef, player);
}

static bool install()
{
    zitems::init(zm);
    // Install the option reader last. A partial set of hooks leaves every
    // native decision intact, including an already-enabled world rule.
    dieRef = zm->hookGameFunction(0x8184A584, (const void *)die);
    clientRef = zm->hookGameFunction(0x81334556, (const void *)clientDie);
    rewardRef = zm->hookGameFunction(0x8133D5B8, (const void *)reward);
    restoreRef = zm->hookGameFunction(0x8185556C, (const void *)restore);
    destructorRef = zm->hookGameFunction(0x818492DA, (const void *)destroy);
    saveRef = zm->hookGameFunction(0x81849830, (const void *)save);
    loadRef = zm->hookGameFunction(0x81849562, (const void *)load);
    if (!dieRef || !clientRef || !rewardRef || !restoreRef || !destructorRef ||
        !saveRef || !loadRef) return false;
    optionRef = zm->hookGameFunction(GET_HOST_OPTION, (const void *)hostOption);
    return optionRef != nullptr;
}
} // namespace keepInventory
