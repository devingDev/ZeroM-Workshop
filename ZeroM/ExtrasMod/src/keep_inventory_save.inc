// Included inside keepInventory. The game's own player tag already
// contains health, inventory, armour, offhand and XP. Only record whether
// this particular death used the keep rule. Never serialize a pointer.
namespace marker {
using zitems::gameFn;
using zitems::GameWString;
static const char16_t KEY[] = u"Zm.Keep"; // fits the game's inline wstring

static void *get(void *tag, GameWString *key)
{
    return gameFn<void *(*)(void *, GameWString *)>(0x81102C98)(tag, key);
}

static bool valid(void *value)
{
    // getBoolean also accepts other numeric types and every nonzero byte.
    // Only the canonical native ByteTag(true) is ours.
    return value && field<void *>(value, 0) == zitems::gameText(0x81CFA8A0) &&
           field<uint8_t>(value, 4) == 1;
}

static bool write(void *tag, bool keep)
{
    zitems::GameString key(KEY);
    void *old = get(tag, &key.s);
    if (!keep) {
        // Normally the game saves to a fresh compound (8115DCB6). Remove
        // a previous marker too if a caller reuses the destination.
        if (!old) return true;
        gameFn<void (*)(void *, GameWString *)>(0x81103CAA)(tag, &key.s);
        if (get(tag, &key.s)) return false;
        // CompoundTag::remove erases only the map node. Release the value
        // with the deleting destructor used by __put at 81102E6E.
        auto destroy = reinterpret_cast<void *(*)(void *)>((*static_cast<void ***>(old))[6]);
        destroy(old);
        return true;
    }
    if (valid(old)) return true;
    // putBoolean (811035BC) can insert a null element on allocation
    // failure. Allocate the same 8-byte ByteTag before replacing anything.
    void *value = zitems::gameNew(8);
    if (!value) return false;
    gameFn<void *(*)(void *, uint8_t)>(0x810C5B7A)(value, 1);
    gameFn<void (*)(void *, GameWString *, void *)>(0x81102E58)(tag, &key.s, value);
    return valid(get(tag, &key.s)); // the game now owns the value
}
} // namespace marker

static void save(ServerPlayer *player, void *tag)
{
    ZEROM_NEXT(save, saveRef, player, tag);
    if (!optionRef || !tag || !player) return;
    bool keep = (protectedDeath.matches(player) || loadedDeath.matches(player)) &&
                player->getHealth() == 0.0f && soloHost(player, true);
    if (!marker::write(tag, keep)) LOG("Keep inventory: failed to update player marker");
}

static void load(ServerPlayer *player, void *tag)
{
    ZEROM_NEXT(load, loadRef, player, tag);
    if (!optionRef || !player) return;
    clear(player);
    if (player->getHealth() != 0.0f) return;
    // Guest status and mConnection are assigned later (81832520/25C2).
    // An unmarked dead player may already have dropped their XP.
    zitems::GameString key(marker::KEY);
    if (tag && marker::valid(marker::get(tag, &key.s))) loadedDeath.set(player);
    else dropped.set(player);
}
