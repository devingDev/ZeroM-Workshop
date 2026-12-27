#include "workshop_pages.h"

// The save, recipe and inventory hooks run on the server. The menu never
// reads a game object. Discoveries and page numbers are independent.
static_assert(workshopCount <= WORKSHOP_NOTICE_PAGES, "notice index");
static uint32_t workshopNotices;
static bool workshopStarted;

static void resetWorkshop()
{
    workshopStarted = false;
    workshopPublish(&workshopBook, 0);
    __atomic_store_n(&workshopNotices, WORKSHOP_RESET, __ATOMIC_RELEASE);
}

static void publishWorkshop(WorkshopMarks before, WorkshopMarks marks)
{
    if (!workshopStarted || marks != before || workshopRead(&workshopBook) != marks)
        workshopPublish(&workshopBook, marks);
    uint32_t notice = 0;
    if (!workshopStarted) {
        workshopStarted = true;
        if (!marks) notice = WORKSHOP_WELCOME;
    }
    if (marks != before) {
        for (int i = workshopCount - 1; i >= 0; --i) {
            WorkshopMarks required = workshopPages[i].marks;
            if ((before & required) != required && (marks & required) == required) {
                // A flight and a wireless recharge can land on the same tick.
                if (!notice || required == Q_FLIGHT) notice = uint32_t(i + 1);
                if (required == Q_FLIGHT || !(marks & ~before & Q_FLIGHT)) break;
            }
        }
    }
    if (notice) __atomic_store_n(&workshopNotices, notice, __ATOMIC_RELEASE);
}

static void creditWorkshop(WorkshopMarks marks)
{
    auto *world = persistence::active;
    if (world && (marks & ~world->milestones)) {
        WorkshopMarks before = world->milestones;
        world->milestones |= marks;
        publishWorkshop(before,world->milestones);
    }
}

// A placed pipe may leave the hotbar before the next discovery pulse. The
// network sends placement, open and successful crafting events in that world.
static void storageDiscovery(void *level, int event)
{
    if (!persistence::ready || !zm->Server || isClient(level)) return;
    WorkshopMarks marks;
    switch (event) {
    case WORKSHOP_GRID_OPENED: marks = Q_CONTROLLER | Q_GRID; break;
    case WORKSHOP_GRID_CRAFTED: marks = Q_CONTROLLER | Q_GRID | Q_STORAGE_CRAFT; break;
    case WORKSHOP_REMOTE_OPENED: marks = Q_CONTROLLER | Q_REMOTE; break;
    case WORKSHOP_LOADED_DRIVE: marks = Q_DRIVE | Q_DISK; break;
    default: marks = workshopPipeMark(event); break;
    }
    if (!marks) return;
    useWorld(level);
    creditWorkshop(marks);
}

// Called only after a successful conversion, including individual factory
// lanes. Record progress here so an automatic export cannot hide the result.
static void recordWorkshopOutput(int type, void *item, int, int count)
{
    WorkshopMarks marks = isFactory(type) ? Q_FACTORY : 0u;
    switch (baseOf(type)) {
    case M_ENRICH:
        marks |= Q_ENRICH;
        if (count == 2 && (item == ourItem(IRON_DUST) || item == ourItem(GOLD_DUST) || item == ourItem(OSMIUM_DUST)))
            marks |= Q_DOUBLE;
        break;
    case M_INFUSE:
        if (item == ourItem(BASIC_CIRCUIT)) marks |= Q_INFUSER | Q_CIRCUIT;
        if (item == ourItem(STEEL_DUST)) marks |= Q_INFUSER | Q_POWER_STEEL;
        break;
    case M_CRUSH:
        if (item == ourItem(BIO_FUEL)) marks |= Q_BIO;
        break;
    case M_SMELT:
        marks |= Q_SMELTER;
        if (item == ourItem(STEEL_INGOT)) marks |= Q_STEEL;
        break;
    }
    if (marks) creditWorkshop(marks);
}

// Standalone cubes and tanks can power or supply a job without discovering
// a controller. Check chemical output before the next exchange exports it.
static void recordWorkshopWork(int type, const Upgrades &u, void *c, bool controller = true, bool directCharge = false)
{
    if (!persistence::active || persistence::active->milestones == WORKSHOP_ALL) return;
    WorkshopMarks marks = controller ? Q_CONTROLLER : 0u;
    // On a direct line the generator's exchange credits the receiving
    // cube. Its own tick can run later with no controller connected.
    if (directCharge || (isCube(type) && u.status == CHARGING)) marks |= Q_CHARGE;
    if (u.rate > 0) {
        if (type == M_GAS) marks |= Q_GAS_POWER;
        if (type == M_GENERATOR) marks |= Q_HEAT;
        if (type == M_BIO) marks |= Q_BIO_GEN;
        if (type == M_SEPARATOR) marks |= Q_SEPARATOR;
    }
    if (u.status == RUNNING) {
        switch (type) {
        case M_PRC: marks |= Q_REACTION | Q_SUBSTRATE; break;
        case M_CLOCHE: marks |= Q_CLOCHE; break;
        case M_DISSOLVE: marks |= Q_DISSOLVE; break;
        case M_WASH: marks |= Q_WASHER; break;
        case M_BUILDER: marks |= Q_BUILDER | Q_DIG; break;
        case M_REACTOR: marks |= Q_REACTOR | (u.work % REACTOR_WASTE == 0 ? Q_BURN : 0u); break;
        case M_BARREL: if (!u.work) marks |= Q_CORE; break;
        case M_OVEN:
            marks |= Q_OVEN;
            if (!u.work && !(persistence::active->milestones & Q_STEEL) &&
                readSlot(c,SLOT_OUT).item == ourItem(STEEL_INGOT)) marks |= Q_STEEL;
            break;
        case M_PURIFY: case M_INJECT: case M_CRYSTAL: {
            uint32_t flag = type == M_PURIFY ? Q_CLUMP : type == M_INJECT ? Q_SHARD : Q_CRYSTAL;
            int id = type == M_PURIFY ? OSMIUM_CLUMP : type == M_INJECT ? OSMIUM_SHARD : OSMIUM_CRYSTAL;
            if (!(persistence::active->milestones & flag) &&
                readSlot(c,SLOT_OUT).item == ourItem(id)) marks |= flag;
            break;
        }
        }
    }
    creditWorkshop(marks);
}

static WorkshopMarks workshopMachine(int machine)
{
    switch (machine) {
    case M_OVEN: return Q_OVEN;
    case M_CLOCHE: return Q_CLOCHE;
    case M_GENERATOR: return Q_HEAT;
    case M_INFUSE: return Q_INFUSER;
    case M_ENRICH: return Q_ENRICH;
    case M_SMELT: return Q_SMELTER;
    case M_BIO: return Q_BIO_GEN;
    case M_PRC: return Q_REACTION;
    case M_DISSOLVE: return Q_DISSOLVE;
    case M_WASH: return Q_WASHER;
    case M_FLUID_TANK: return Q_WATER_TANK;
    case M_CHEM_TANK: return Q_GAS_TANK;
    case M_SEPARATOR: return Q_SEPARATOR;
    case M_BUILDER: return Q_BUILDER;
    case M_REACTOR: return Q_REACTOR;
    default: return 0;
    }
}

// At most five live lookups per inventory scan. Never scan a registry for
// every slot, and stop looking up disks once any tier has been discovered.
struct WorkshopItems {
    void *pipe;
    void *disk[4];

    explicit WorkshopItems(WorkshopMarks marks) : pipe(nullptr), disk{} {
        constexpr WorkshopMarks network = Q_PIPE | Q_EXTRACT | Q_RF_PIPE | Q_FLUID_PIPE | Q_GAS_PIPE |
            Q_UNIVERSAL | Q_FILTER | Q_SINK | Q_CONTROLLER | Q_CABLE | Q_GRID | Q_IMPORTER | Q_EXPORTER | Q_DRIVE;
        if (network & ~marks) pipe = itemById(ZM_BLOCK_PIPEZ);
        if (!(marks & Q_DISK))
            for (int i = 0; i < 4; ++i) disk[i] = itemById(1020 + i);
    }
};

static WorkshopMarks workshopItemMark(const Slot &s, const WorkshopItems &items)
{
    if (!s.item || s.count <= 0) return 0;
    if (s.item == machineItem && unsigned(s.aux) < 16) return workshopMachine(s.aux);
    if (s.item == gasItem && unsigned(s.aux) < 16) return workshopMachine(M_GAS + s.aux);
    if (s.item == workshopItem && s.aux == V_OVEN) return Q_OVEN;
    if (s.item == workshopItem && s.aux == V_CLOCHE) return Q_CLOCHE;
    if (s.item == oreItem) {
        if (s.aux == V_CASING) return Q_REACTOR_SHELL;
        if (s.aux == V_OSMIUM_BLOCK) return Q_OSMIUM_BLOCK;
        return 0;
    }
    if (s.item == items.pipe) return workshopPipeMark(s.aux);
    if (s.item == ourItem(GRAVITY_UNIT)) return Q_GRAVITY;
    for (int id = MEKA_HELM; id <= MEKA_BLADE; ++id)
        if (s.item == ourItem(id)) return 1u << (15 + id - MEKA_HELM);
    if (s.aux) return 0;
    for (void *disk : items.disk)
        if (s.item == disk) return Q_DISK;
    static const struct { int id; WorkshopMarks mark; } products[] = {
        {STEEL_INGOT,Q_STEEL}, {STEEL_CASING,Q_STEEL_CASING}, {BASIC_CIRCUIT,Q_CIRCUIT}, {BIO_FUEL,Q_BIO},
        {ADVANCED_CIRCUIT,Q_ADV_CIRCUIT}, {CONFIGURATOR,Q_WRENCH},
        {SPEED_UPGRADE,Q_SPEED}, {ENERGY_UPGRADE,Q_ENERGY},
        {SUBSTRATE,Q_SUBSTRATE}, {OSMIUM_CLUMP,Q_CLUMP}, {OSMIUM_SHARD,Q_SHARD},
        {OSMIUM_CRYSTAL,Q_CRYSTAL}, {DECAY_CORE,Q_CORE}
    };
    for (const auto &p : products)
        if (s.item == ourItem(p.id)) return p.mark;
    return 0;
}

static void checkWorkshop(void *level, int machine)
{
    void *inv = zm->Server ? field<void *>(zm->Server,0x60C) : nullptr;
    if (!inv || !level || !persistence::ready) return;
    useWorld(level);
    if (!persistence::active) return;
    WorkshopMarks &marks = persistence::active->milestones;
    WorkshopMarks before = marks;
    marks |= workshopMachine(machine);
    // Do not repeatedly read inventory when the world has all discoveries.
    const WorkshopMarks events = Q_FACTORY | Q_GAS_POWER | Q_CHARGE | Q_DOUBLE | Q_BURN | Q_DIG |
                                  Q_FLIGHT | Q_WIRELESS | Q_STORAGE_CRAFT | Q_REMOTE | Q_POWER_STEEL;
    if ((marks | events) != WORKSHOP_ALL) {
        const WorkshopItems items(marks);
        int size = vslot<int (*)(void *)>(inv,C_GET_SIZE)(inv);
        for (int i = 0; i < size && i < 40; ++i)
            marks |= workshopItemMark(readSlot(inv,i),items);
    }
    publishWorkshop(before,marks);
}

static void discover(void *)
{
    int x,y,z;
    checkWorkshop(playerLevel(x,y,z),-1);
}

// Preserve the original tab entry order for older loaders and modcall.
static void explainOldQuest(void *arg)
{
    if (!zm->Server || !arg) return;
    const auto &page = *static_cast<const WorkshopQuest *>(arg);
    tell(zm->Server,page.summary);
}
static void selectOldQuest(void *arg) { zm->runOnServerTick(explainOldQuest,arg); }
static void setupQuests(Tab &tab)
{
    static Entry rows[17];
    for (const auto &q : workshopPages) {
        int old = q.marks == Q_SUIT ? 15 : q.marks == Q_TOOLS ? 16 : -1;
        if (old == -1)
            for (int bit = 0; bit < 15; ++bit)
                if (q.marks == (1u << bit)) old = bit;
        if (old < 0) continue;
        rows[old].name = const_cast<char *>(q.title);
        rows[old].func = selectOldQuest;
        rows[old].funcArg = const_cast<WorkshopQuest *>(&q);
    }
    tab = {(char *)"Workshop",rows,17,0};
}
