#pragma once
// Included in namespace persistence.
// The chunk loader and server can operate on different objects concurrently. Only guard
// the index, never hold a lock across an allocation or a call into the game.
struct Guard {
    static unsigned busy;
    Guard() { while (__atomic_exchange_n(&busy, 1u, __ATOMIC_ACQUIRE)) {} }
    ~Guard() { __atomic_store_n(&busy, 0u, __ATOMIC_RELEASE); }
};
unsigned Guard::busy;

template<class T> struct Index {
    struct Node { void *key; Node *next; T value; };
    Node *buckets[128];
    Node **find(void *key) {
        Node **p = &buckets[((uintptr_t)key >> 4) % 128];
        while (*p && (*p)->key != key)
            p = &(*p)->next;
        return p;
    }
    T *get(void *key, bool create) {
        if (!key)
            return nullptr;
        {
            Guard lock;
            Node *p = *find(key);
            if (p || !create)
                return p ? &p->value : nullptr;
        }
        Node *n = static_cast<Node *>(gameNew(sizeof(Node)));
        if (!n)
            return nullptr;
        sceClibMemset(n, 0, sizeof(Node));
        n->key = key;
        Node *existing;
        {
            Guard lock;
            Node **p = find(key);
            existing = *p;
            if (!existing)
                *p = n;
        }
        if (existing)
            dispose(n);
        return &(existing ? existing : n)->value;
    }
    Node *detach(void *key) {
        Guard lock;
        Node **p = find(key), *n = *p;
        if (n)
            *p = n->next;
        return n;
    }
};

// A mesh rebuild can run on a worker while the server loads or removes a
// machine. Never expose a game pointer to that thread. The short critical
// sections below only compare coordinates and edit list links.
struct FrontIndex {
    MachineFront *heads[256];

    static unsigned hash(int x, int y, int z) {
        return (unsigned(x)*73u + unsigned(y)*17u + unsigned(z)*137u) & 255u;
    }
    static bool valid(int code) {
        return unsigned(code) < 24 && (code & 7) >= 2 && (code & 7) <= 5;
    }
    static bool matches(const MachineFront &f, int dim, int x, int y, int z) {
        return f.x == x && f.y == y && f.z == z && (f.code >> 3) == dim + 1;
    }
    int face(int dim, int x, int y, int z) const {
        Guard lock;
        for (const MachineFront *f = heads[hash(x,y,z)]; f; f = f->next)
            if (matches(*f, dim, x, y, z)) return f->code & 7;
        return 2;
    }
    static void unlink(MachineFront **link) {
        MachineFront *f = *link;
        *link = f->next;
        f->next = nullptr;
        f->linked = false;
    }
    void removeLocked(MachineFront &f) {
        if (!f.linked) return;
        MachineFront **link = &heads[hash(f.x,f.y,f.z)];
        while (*link && *link != &f) link = &(*link)->next;
        if (*link) unlink(link);
    }
    void remove(MachineFront &f) {
        Guard lock;
        removeLocked(f);
    }
    void publish(MachineFront &f, int code, int x, int y, int z) {
        if (!valid(code) || unsigned(y) >= 256) return;
        Guard lock;
        removeLocked(f);
        // Server and client block entities can unload independently. Keep
        // matching owners, retire all old directions on a new placement.
        MachineFront *&head = heads[hash(x,y,z)];
        for (MachineFront **link = &head; *link;) {
            MachineFront &old = **link;
            if (old.code != code && matches(old, (code >> 3) - 1, x, y, z))
                unlink(link);
            else
                link = &old.next;
        }
        f = {nullptr, x, y, z, uint8_t(code), false};
        if ((code & 7) == 2) return; // north needs no entry
        f.next = head;
        head = &f;
        f.linked = true;
    }
    void clear() {
        Guard lock;
        for (auto &head : heads) while (head) unlink(&head);
    }
};

// Only real tanks need a membership record. A readout visits this short
// list on the server when a menu is open or a controller is used, never
// blocks in the level. Save clones cannot appear as extra capacity.
struct TankLink {
    TankLink *next;
    Upgrades *owner;
    const NetEnergy *controller;
    GasDemand requests;
    uint32_t seen, directUntil;
    bool gas, direct;

    bool attached(uint32_t now) const {
        return direct && directUntil - now > 0 && directUntil - now <= 2 * IO_DELAY;
    }
};
struct TankIndex {
    TankLink *head;
    TankLink *ensure(Upgrades &u) {
        if (u.tankLink) return u.tankLink;
        TankLink *entry = static_cast<TankLink *>(gameNew(sizeof(TankLink)));
        if (!entry) return nullptr;
        *entry = {};
        entry->owner = &u;
        {
            Guard lock;
            entry->next = head;
            head = entry;
            u.tankLink = entry;
        }
        return entry;
    }
    void remove(Upgrades &u) {
        if (!u.tankLink) return;
        TankLink *old = u.tankLink;
        {
            Guard lock;
            TankLink **p = &head;
            while (*p && *p != old) p = &(*p)->next;
            if (*p) *p = old->next;
            u.tankLink = nullptr;
        }
        dispose(old);
    }
    void disconnect(const NetEnergy *net) {
        Guard lock;
        for (TankLink *p = head; p; p = p->next)
            if (!net || p->controller == net) p->controller = nullptr;
    }
    void update(Upgrades &u, bool gas, const NetEnergy *net, uint32_t now) {
        TankLink *p = ensure(u);
        if (!p) return;
        Guard lock;
        p->gas = gas;
        p->controller = net;
        p->seen = now;
    }
    WorkshopResources totals(const NetEnergy *net, uint32_t now) const {
        WorkshopResources r = {};
        r.gasCapacity = r.waterCapacity = GAS_CAPACITY;
        if (!net) return r;
        r.energyFE = net->energy * 2 / 5;
        r.hydrogen = net->hydrogen;
        r.oxygen = net->oxygen;
        r.ethylene = net->ethylene;
        r.water = net->water;
        Guard lock;
        for (const TankLink *p = head; p; p = p->next) {
            if (p->controller != net || now-p->seen > IO_DELAY) continue;
            const Reserve &stored = p->owner->reserve;
            if (p->gas) {
                r.hydrogen += stored.hydrogen;
                r.oxygen += stored.oxygen;
                r.ethylene += stored.ethylene;
                r.gasCapacity += RESERVE_CAP;
                ++r.gasTanks;
            } else {
                r.water += stored.water;
                r.waterCapacity += RESERVE_CAP;
                ++r.fluidTanks;
            }
        }
        return r;
    }
};

struct Records { Index<Upgrades> machines; Index<World> worlds; FrontIndex fronts; TankIndex tanks; };
static Records *records;
static World *active;
