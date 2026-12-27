static void reload(Tag &tag, bool enabled)
{
    // The title builds a fresh server player before it sets mIsGuest or
    // attaches a connection. Loading must not trust the constructor defaults.
    keep::destroy(&player);
    assert(!keep::owner() && !keep::loadedDeath.get() && !keep::dropped.get());
    keep::optionRef = nullptr;
    attempts = 0;
    assert(keep::install());
    setFeature(F_KEEP_INVENTORY, enabled);
    zm->Server = nullptr;
    roster.clear();
    level.list.clear();
    attached = false;
    keep::load(&rejoined, &tag);
    assert(!keep::owner() && rejoined.items == tag.vanilla.items);
    attached = true;
    roster = {&rejoined};
    level.list = {&rejoined};
    zm->Server = &rejoined;
}

static void respawn(bool expected)
{
    // PlayerList::respawn removes the old player before calling restoreFrom.
    roster.clear();
    level.list.clear();
    GameSharedPtr<Player> old = {&rejoined,nullptr,nullptr};
    keep::restore(&replacement, &old, false);
    assert(replacement.items == (expected ? rejoined.items : std::array<int, 41>{}));
    assert(replacement.total == (expected ? 245 : 0));
    assert(replacement.xpLevel == (expected ? 12 : 0));
    assert(replacement.progress == (expected ? 0.75f : 0));
    assert(replacement.hp == 20 && replacement.hunger == 20);
    assert(!keep::owner() && !keep::loadedDeath.get() && !keep::dropped.get());
    ServerPlayer duplicate = {};
    keep::restore(&duplicate, &old, false);
    assert(!duplicate.total && !duplicate.items[0]);
    keep::destroy(&rejoined);
    zm->Server = &replacement;
    roster = {&replacement};
    level.list = {&replacement};
}

static void testRejoin()
{
    byteTable[6] = otherTable[6] = reinterpret_cast<void *>(deleteValue);
    for (int mask=0; mask<32; ++mask) {
        bool expected = mask & 1;
        bool paidBeforeSave = mask & 2;
        bool futureSetting = mask & 4;
        bool immediateRespawn = mask & 8;
        bool repeat = mask & 16;
        start(expected);
        auto items = player.items;
        Tag tag;
        int first = inserts;
        keep::die(&player, &damage);
        setFeature(F_KEEP_INVENTORY, !expected);
        if (repeat) keep::die(&player, &damage);
        assert(bool(keep::owner()) == expected && drops == !expected);
        if (paidBeforeSave) {
            assert(keep::reward(&player, nullptr) == (expected ? 0 : 84));
            level.list.clear();
        }
        keep::save(&player, &tag);
        if (repeat) keep::save(&player, &tag);
        assert(inserts == first+expected);
        assert(keep::marker::valid(tag.marker) == expected);
        assert(tag.vanilla.items == (expected ? items : std::array<int, 41>{}));
        reload(tag, futureSetting);
        if (repeat) {
            keep::load(&rejoined, &tag);
            keep::save(&rejoined, &tag);
            assert(keep::marker::valid(tag.marker) == expected);
        }
        if (!immediateRespawn && !paidBeforeSave)
            assert(keep::reward(&rejoined, nullptr) == (expected ? 0 : 84));
        respawn(expected);
        assert(featureEnabled(F_KEEP_INVENTORY) == futureSetting);
        // Fresh saves and a deliberately reused tag must both lose the marker.
        Tag next;
        keep::save(&replacement, &next);
        keep::save(&replacement, &tag);
        assert(!next.marker && !tag.marker && next.vanilla.hp == 20);
        assert(next.vanilla.items == replacement.items && next.vanilla.total == replacement.total);
    }

    // Missing marker covers v36. Invalid byte values, other numeric types
    // and a stale true marker on a live character cannot recover XP.
    for (int bad=0; bad<11; ++bad) {
        start();
        Tag tag;
        tag.vanilla = player;
        if (bad) tag.marker = new Value(bad == 4 ? otherTable : byteTable,
                                        bad == 1 ? 0 : bad == 2 ? 2 : bad == 3 ? 255 : 1);
        if (bad == 5) tag.vanilla.hp = 20;
        reload(tag, true);
        if (bad == 6) rejoined.guest = 1;
        if (bad == 7) local = 0;
        if (bad == 8) roster.push_back(&remote);
        if (bad == 9) miniGame = true;
        if (bad == 10) attached = false;
        assert(keep::reward(&rejoined, nullptr) == 84);
        assert(!keep::owner());
        keep::save(&rejoined, &tag);
        assert(!tag.marker);
        respawn(false);
    }

    // A failed NBT operation cannot drop items, consume the pending
    // decision or leave a null value owned by a game compound.
    start();
    keep::die(&player, &damage);
    Tag tag;
    keep::save(&player, nullptr);
    failAlloc = true;
    keep::save(&player, &tag);
    failAlloc = false;
    assert(keep::owner() == &player && !tag.marker && tag.vanilla.items == player.items);
    failPut = true;
    keep::save(&player, &tag);
    failPut = false;
    assert(keep::owner() == &player && !tag.marker && !valuesAlive);
    keep::save(&player, &tag);
    assert(tag.marker && valuesAlive == 1);
    keep::destroy(&player);
    failErase = true;
    keep::save(&replacement, &tag);
    failErase = false;
    assert(tag.marker && valuesAlive == 1);
    keep::save(&replacement, &tag);
    assert(!tag.marker && !valuesAlive);
    assert(nativeSaves && nativeLoads && erases);
    std::puts("PASS  32 death/save/rejoin sequences, v36 and 10 invalid cases, NBT failures, live marker removal");
}
