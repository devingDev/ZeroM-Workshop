// Called inside namespace persistence, shared with the offline save tests.
// The container can outlive its owner. Hold the index only for the identity
// check and flag update. No allocation or native calls on an inventory edit.
static void wakeFactory(void *be, void *extra) {
    if (!records || !be || !extra) return;
    Guard lock;
    auto *node = *records->machines.find(be);
    if (node && node->value.extra == extra) node->value.idleFactory = false;
}

static void forget(void *be) {
    if (auto *node = records->machines.detach(be)) {
        records->tanks.remove(node->value);
        records->fronts.remove(node->value.front);
        releaseExtra(node->value);
        dispose(node);
    }
}
static void destroyHook(void *be, void *vtt) {
    forget(be);
    ZEROM_NEXT(destroyHook, destroyRef, be, vtt);
}
static void cloneHook(SharedPtr *out, void *be) {
    ZEROM_NEXT(cloneHook, cloneRef, out, be);
    Upgrades *src = records->machines.get(be, false);
    if (!src || !out->ptr || out->ptr == be)
        return;
    Upgrades *dst = records->machines.get(out->ptr, true);
    if (!dst)
        return;
    releaseExtra(*dst);
    records->tanks.remove(*dst);
    {
        Guard lock;
        records->fronts.removeLocked(dst->front);
        *dst = *src;
        dst->tankLink = nullptr;
        dst->idleFactory = false;
        dst->front.next = nullptr;
        dst->front.linked = false;
    }
    dst->extra = dst->extraCtrl = nullptr;
    if (!src->extra || !extrasOf(dst))
        return;
    copySlots(src, dst);
}

static void *saveHook(void *be, void *tag) {
    void *result = ZEROM_NEXT(saveHook, saveRef, be, tag);
    Upgrades *u = records->machines.get(be, false);
    if (!u || u->legacy || !result)
        return result;
    void *child = saveInventory(u);
    if (!child)
        return result;
    StateData state = encodeMachine(u);
    putInts(child, u"State", state.values, META);
    if (u->cubeRemainder > 0 && u->cubeRemainder < PACKET_J)
        putInts(child, u"CubeJ", &u->cubeRemainder, 1);
    int code = u->front.code;
    if (FrontIndex::valid(code) && (code & 7) != 2)
        putInts(child, u"Front", &code, 1);  // optional, leaves v1-v4 State unchanged
    put(result, u"ZmMek", child);   // also marks an empty machine as migrated
    return result;
}
static void loadHook(void *be, void *tag) {
    ZEROM_NEXT(loadHook, loadRef, be, tag);
    forget(be);
    // Level and block type may still be unknown. Leave untagged furnaces alone until
    // the server identifies a machine at first tick, first use or removal.
    Upgrades *u = records->machines.get(be, true);
    if (!u)
        return;
    void *child = tagOf(tag, u"ZmMek");
    u->legacy = !child;
    if (!child || !isCompound(child))
        return;
    loadInventory(child, u);
    unsigned count = 0;
    const int *d = ints(child, u"State", count);
    decodeMachine(u, d, count);
    count = 0;
    const int *fraction = ints(child,u"CubeJ",count);
    if (fraction && count == 1 && *fraction > 0 && *fraction < PACKET_J)
        u->cubeRemainder = *fraction;
    count = 0;
    const int *front = ints(child, u"Front", count);
    if (front && count == 1 && FrontIndex::valid(*front)) {
        // Native load has already populated BlockPos, even before Level
        // is assigned. Publish before the client's first chunk mesh.
        auto p = savedPosition(be);
        records->fronts.publish(u->front, *front, p.x, p.y, p.z);
    }
}

// LevelData owns network resources, journal bits and pipe settings. Inventories stay on block entities.

static void worldSaveHook(void *ld, void *tag) {
    ZEROM_NEXT(worldSaveHook, worldSaveRef, ld, tag);
    World *world = records->worlds.get(ld, false);
    if (!world)
        return;
    int d[1 + MAX_NETS * WIDTH];
    unsigned k = encodeWorld(world, d);
    putInts(tag, u"ZmNetworks", d, k);
    if (world->wireless.paired) {
        int link[flight::Wireless::SAVE_WIDTH];
        world->wireless.save(link);
        putInts(tag, u"ZmWireless", link, flight::Wireless::SAVE_WIDTH);
    }
    if (world->pipeCount)
        putInts(tag,u"ZmPipeFaces",reinterpret_cast<const int *>(world->pipes),5*world->pipeCount);
    if (world->waystones.count) {
        int stones[waystone::SAVE_MAX];
        unsigned n = world->waystones.save(stones);
        putInts(tag,u"ZmWaystones",stones,n);
    }
    if (world->torches.count) {
        int torches[bigTorch::SAVE_MAX];
        unsigned n = world->torches.save(torches);
        putInts(tag,u"ZmTorches",torches,n);
    }
    if (world->death[0]) putInts(tag,u"ZmDeath",world->death+1,4);
    // Keep both original arrays exactly readable by Workshop 33. A third
    // optional integer holds the new discoveries, without signed overflow.
    int original = world->milestones & 0x7fffffffu;
    int extra = (world->milestones >> 31) & 1u;
    int more = (world->milestones & WORKSHOP_ALL) >> 32;
    if (original) putInts(tag,u"ZmWorkshop",&original,1);
    if (extra) putInts(tag,u"ZmWorkshopPlus",&extra,1);
    if (more) putInts(tag,u"ZmWorkshopMore",&more,1);
}
static void *worldLoadHook(void *ld, void *tag) {
    void *r = ZEROM_NEXT(worldLoadHook, worldLoadRef, ld, tag);
    World *w = records->worlds.get(ld, true);
    if (!w)
        return r;
    *w = {};
    unsigned count = 0;
    const int *link = ints(tag,u"ZmWireless",count);
    w->wireless.load(link,count);
    count = 0;
    const int *rules = ints(tag,u"ZmPipeFaces",count);
    if (rules && count <= PIPE_LIMIT*5 && count%5 == 0)
        for (unsigned i=0; i<count; i+=5) {
            const int *p = rules+i;
            if (p[0]>=-1 && p[0]<=1 && p[2]>=0 && p[2]<=255 && p[4]>=0 && p[4]<=63)
                w->rule(p[0],p[1],p[2],p[3],p[4]);
        }
    count = 0;
    const int *stones = ints(tag,u"ZmWaystones",count);
    w->waystones.load(stones,count);
    count = 0;
    const int *torches = ints(tag,u"ZmTorches",count);
    w->torches.load(torches,count);
    count = 0;
    const int *death = ints(tag,u"ZmDeath",count);
    if (death && count == 4 && death[0] >= -1 && death[0] <= 1 && death[2] >= 0 && death[2] <= 512) {
        w->death[0] = 1;
        for (int i=0; i<4; ++i) w->death[i+1] = death[i];
    }
    count = 0;
    const int *quests = ints(tag,u"ZmWorkshop",count);
    if (quests && count == 1 && *quests > 0) w->milestones = *quests;
    count = 0;
    const int *extra = ints(tag,u"ZmWorkshopPlus",count);
    if (extra && count == 1 && *extra == 1) w->milestones |= 1u << 31;
    count = 0;
    const int *more = ints(tag,u"ZmWorkshopMore",count);
    if (more && count == 1 && *more > 0 && unsigned(*more) <= (WORKSHOP_ALL >> 32))
        w->milestones |= WorkshopMarks(*more) << 32;
    count = 0;
    const int *d = ints(tag, u"ZmNetworks", count);
    if (!d && !tagOf(tag, u"ZmNetworks")) {
        importEnergy(*w, field<uint64_t>(ld, 8));
        return r;
    }
    decodeWorld(w, d, count);
    return r;
}
static void *worldCopyHook(void *ld, void *source) {
    void *r = ZEROM_NEXT(worldCopyHook, worldCopyRef, ld, source);
    if (World *src = records->worlds.get(source, false))
        if (World *dst = records->worlds.get(ld, true))
            *dst = *src;
    return r;
}
static void worldDestroyHook(void *ld) {
    if (auto *node = records->worlds.detach(ld)) {
        if (active == &node->value) {
            records->fronts.clear();
            records->tanks.disconnect(nullptr);
            active = nullptr;
        }
        dispose(node);
    }
    ZEROM_NEXT(worldDestroyHook, worldDestroyRef, ld);
}
