// Read-only migration for the v2/v3 sidecar. This is only used on old saves.
// Parse complete lines, bound the integers, and never add a duplicate slot twice.
static bool nextNumber(const char *&p, int &v)
{
    while (*p == ' ')
        ++p;
    bool neg = *p == '-';
    if (neg)
        ++p;
    if (*p < '0' || *p > '9')
        return false;
    int value = 0;
    while (*p >= '0' && *p <= '9') {
        int digit = *p++ - '0';
        if (value > (2147483647 - digit) / 10)
            return false;
        value = value * 10 + digit;
    }
    v = neg ? -value : value;
    return true;
}
template<class Visitor> static void eachLegacy(uint64_t seed, Visitor visit)
{
    char path[96], buf[1024];
    sceClibSnprintf(path, sizeof path, "ux0:data/zerom/mekanism_%08X%08X.txt", (unsigned)(seed >> 32), (unsigned)seed);
    SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
    if (fd < 0)
        return;
    int len, used = 0;
    char line[140];
    while ((len = sceIoRead(fd, buf, sizeof buf)) > 0) {
        for (int i = 0; i < len; ++i) {
            if (buf[i] != '\n') {
                if (used < (int)sizeof line)
                    line[used++] = buf[i];
                continue;
            }
            if (used > 1 && used < (int)sizeof line) {
                line[used] = 0;
                const char *p = line + 1;
                int a[10], n = 0;
                while (n < 10 && nextNumber(p, a[n]))
                    ++n;
                if (n >= 5 && (!*p || *p == '\r'))
                    visit(line[0], a, n);
            }
            used = 0;
        }
    }
    sceIoClose(fd);
}
static void importEnergy(World &w, uint64_t seed)
{
    int count = 0;
    eachLegacy(seed, [&](char kind, const int *a, int n) {
        if (kind == 'E' && n == 5 && count < MAX_NETS && a[4] > 0 && a[4] <= NET_CAPACITY)
            w.pools[count++] = {true, a[0], a[1], a[2], a[3], a[4], 0, 0, 0, 0, 0};
    });
}
static void importMachine(Upgrades &u, void *be, void *level, int type)
{
    u.legacy = false;
    if (type >= NUM_MACHINES) return;
    const int dim = dimOf(level);
    const BlockPos &pos = field<BlockPos>(be, BE_POS);
    auto restore = [&](int slot, int id, int count, int aux) {
        if (slot < 0 || slot >= extraSlotsOf(type) || id <= 0 || id > 2254 || count <= 0 ||
            (slot < NUM_UP && (isGenerator(type) || id != UP_ITEM[slot] || count > UP_MAX[slot])) ||
            (slot >= FILTER_FIRST && slot < LANE_IN && count != 1) ||
            (slot >= LANE_IN && (slot - LANE_IN) % MAX_LANES >= lanesOf(type)))
            return;
        void *item = anyItem(id);
        if (item && count <= maxStackOf(item) && extrasOf(&u) && !readSlot(u.extra, slot).item)
            addToSlot(u.extra, slot, item, aux, count);
    };
    eachLegacy(gameFn<uint64_t (*)(void *)>(FN_LEVEL_GET_SEED)(level), [&](char kind, const int *a, int n) {
        if (a[0] != dim || a[1] != pos.x || a[2] != pos.y || a[3] != pos.z)
            return;
        if (kind == 'X' && n == 8)
            restore(a[4], a[5], a[6], a[7]);
        if (kind == 'U' && (n == 6 || n == 7))
            for (int k = 0; k < n - 4; ++k)
                restore(k, UP_ITEM[k], a[4 + k], 0);
        if (kind == 'I' && n == 6 && type == M_INFUSE && a[4] > INF_NONE && a[4] < NUM_INF &&
            a[5] > 0 && a[5] <= INFUSE_MAX)
            u.tank = {a[4], a[5]};
        if (kind == 'S' && n == 10)
            for (int k = 0; k < SIDES; ++k)
                u.sides[k] = (int8_t)a[4 + k];
    });
}
