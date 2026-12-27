// Additional progress bars and labels belong to the FUI movie. Bind once per
// scene. No extra UIControl allocations, item slots or visits to the server.
namespace gauges {
static const uint32_t NODE_X = 0x81522BE2, NODE_Y = 0x81522BE8;
static const uint32_t AS_LABEL = 0x814D81EC, SET_PROGRESS = 0x814E425A, SET_VISIBLE = 0x81522A4C;
static const int NODE_COMPONENT = 0xE0;
struct Row {
    void *bar, *value;
    float x, y;
    char kind;
    Reading shown;
    int fill;
};
static Row rows[3];
struct Lane { void *bar; int shown; };
static Lane lanes[MAX_LANES];
static int laneCount;
static int count, first, machine;
static void *owner, *panel, *powerRate;
static int shownRate;

static Row *row(int section)
{
    unsigned n = (unsigned)(section - first);
    return n < (unsigned)count ? rows + n : nullptr;
}
static void clear()
{
    count = laneCount = 0;
    owner = panel = powerRate = nullptr;
    shownRate = -1;
}
static void *node(void *parent, const char *name)
{
    return vslot<void *(*)(void *, const char *)>(parent, 7)(parent, name);
}
static void *label(void *parent, const char *name)
{
    void *child = node(parent, name);
    return child ? gameFn<void *(*)(void *)>(AS_LABEL)(field<void *>(child, NODE_COMPONENT)) : nullptr;
}
static bool readyBar(void *bar)
{
    // Older external movies can override built-ins. The native component
    // needs a mask and a filler before setProgress can be called safely.
    return bar && vslot<void *>(bar,18) == gameText(SET_PROGRESS + 1) &&
        field<void *>(bar,0x130) && field<void *>(bar,0x134);
}
static void bindLanes(int type)
{
    // The shared movie parks FurnaceArrow off stage. The game's own
    // tick restores its visibility. An old override keeps its own arrow.
    int n = lanesOf(type);
    void *nodes[MAX_LANES];
    bool ready = true;
    for (int i = 0; i < MAX_LANES; ++i) {
        char name[] = "Lane0";
        name[4] += i;
        nodes[i] = node(panel,name);
        if (i >= n) continue;
        void *bar = nodes[i] ? field<void *>(nodes[i],NODE_COMPONENT) : nullptr;
        lanes[i] = {bar,-1};
        if (!readyBar(bar)) ready = false;
    }
    auto visible = gameFn<void (*)(void *, bool)>(SET_VISIBLE);
    for (int i = 0; i < MAX_LANES; ++i)
        if (nodes[i]) visible(nodes[i],ready && i < n);
    if (ready) laneCount = n;
    else LOG("lane arrows unavailable on screen %d",type);
}
static void text(void *target, const char *s)
{
    char16_t wide[32];
    appendAscii(wide, 0, 32, s);
    GameString str(wide);
    vslot<void (*)(void *, GameWString *)>(target, 15)(target, &str.s);
}
static void *mainPanel(void *scene)
{
    return field<void *>(scene, SCENE_MAIN_PANEL + CTRL_RENDER_NODE);
}
static void caption(void *panel, const char *name, const char *role)
{
    if (role)
        if (void *target = label(panel,name))
            text(target,role);
}
static void recoveryCaptions(void *scene)
{
    if (void *p = mainPanel(scene)) {
        caption(p,"FuelRole","Left");
        caption(p,"IngredientRole","Centre");
        caption(p,"ResultRole","Right");
    }
}
static int bind(void *scene, int type, int start)
{
    clear();
    if ((unsigned)type >= NUM_MACHINES) return start;
    panel = mainPanel(scene);
    if (!panel) return start;
    owner = scene;
    machine = type;
    if (isFactory(type)) bindLanes(type);
    feedback::Captions roles = feedback::captions(type);
    // The ghost items show what goes in and what comes out. Words only where the slot's job is not plain.
    const bool word = type == M_INFUSE || chemical(type) || type == M_PRC || type == M_ENRICH || type == M_CRUSH || type == M_SMELT;
    caption(panel,"IngredientRole"," ");
    caption(panel,"FuelRole",roles.second && word ? roles.second : " ");
    caption(panel,"ResultRole"," ");
    caption(panel,"FilterRole",type == M_FARM ? "Aim" : " ");      // every screen with a filter has this label
    if (type == M_GENERATOR || type == M_BIO)
        powerRate = label(panel,"PowerRate");
    const char *ids = BUILT_IN_SCREENS[type].gauges;
    first = start;
    for (int i = 0; i < 3 && ids[i]; ++i) {
        char barName[] = "Gauge0", nameLabel[] = "Material0", valueLabel[] = "Volume0";
        barName[5] = nameLabel[8] = valueLabel[6] = '0' + i;
        void *n = node(panel, barName);
        void *bar = n ? field<void *>(n, NODE_COMPONENT) : nullptr;
        void *title = label(panel, nameLabel);
        void *volume = label(panel, valueLabel);
        if (!title || !volume || !readyBar(bar)) {
            LOG("gauge %c unavailable on screen %d (bar %d, labels %d/%d, type %d)",
                ids[i], type, !!bar, !!title, !!volume, bar && vslot<void *>(bar, 18) == gameText(SET_PROGRESS + 1));
            clear();
            return start;
        }
        rows[i] = {bar, volume, gameFn<float (*)(void *)>(NODE_X)(n) - 63,
                   gameFn<float (*)(void *)>(NODE_Y)(n) - 2, ids[i], {-1, 0, OFFLINE}, -1};
        text(title, name(ids[i]));
        ++count;
    }
    return start + count;
}
static bool update(void *scene, int type)
{
    if (owner != scene || type != machine || panel != mainPanel(scene)) return false;
    for (int i = 0; i < laneCount; ++i) {
        int pixels = openLaneFill[i];
        if (pixels == lanes[i].shown) continue;
        lanes[i].shown = pixels;
        gameFn<void (*)(void *, float)>(SET_PROGRESS)(lanes[i].bar,pixels * 0.05f);
    }
    if (powerRate && shownRate != openRate) {
        char buf[24];
        shownRate = openRate;
        sceClibSnprintf(buf,sizeof buf,"+%d FE/t",shownRate);
        text(powerRate,buf);
    }
    if (!count) return false;
    const Levels levels = {openRoutes, openWater, openPipeWater, openH2, openO2, openEthylene,
                           openWork, storedH2, storedO2, storedEthylene,
                           {0, openReserves[INF_CARBON], openReserves[INF_REDSTONE], openReserves[INF_DIAMOND]},
                           openDirect,openWaterCapacity,openGasCapacity};
    for (int i = 0; i < count; ++i) {
        Row &r = rows[i];
        Reading next = levels.read(type, r.kind);
        if (next == r.shown) continue;
        r.shown = next;
        int pixels = next.pixels();
        if (r.fill != pixels) {
            r.fill = pixels;
            gameFn<void (*)(void *, float)>(SET_PROGRESS)(r.bar, pixels * 0.01f);
        }
        if (next.supply == SOURCE) text(r.value, "Source");
        else if (next.supply == OFFLINE) text(r.value, "No link");
        else {
            char buf[24], n[16];
            fmtThousands(n, next.amount);
            sceClibSnprintf(buf, sizeof buf, "%s %s", n, next.unit());
            text(r.value, buf);
        }
    }
    return true;
}
static void hover(void *vec, const Row &r)
{
    char buf[64], capacity[16];
    static const char *const where[] = {"no link", "source", "bucket", "network", "tank", "reserve", "cube", "direct"};
    const Reading &v = r.shown;
    sceClibSnprintf(buf, sizeof buf, "%s (%s)", name(r.kind), where[v.supply]);
    addHoverLine(vec, buf);
    if (v.supply == SOURCE) {
        addHoverLine(vec, "Renewable water supply");
    } else if (v.supply == OFFLINE) {
        addHoverLine(vec, r.kind == 'W' ? "Fluid Pipe to Sink or tank." : "Gas Pipe to Chemical Tank");
        if (r.kind != 'W') addHoverLine(vec, "or Storage Controller.");
    } else {
        fmtThousands(capacity, v.capacity);
        sceClibSnprintf(buf, sizeof buf, "Capacity %s %s", capacity, v.supply == INFUSION ? "points" : v.unit());
        addHoverLine(vec, buf);
        if (v.supply == NETWORK || v.supply == DIRECT) {
            int tanks = v.capacity / RESERVE_CAP;
            if (!tanks) addHoverLine(vec,"Stored in the controller.");
            else {
                sceClibSnprintf(buf,sizeof buf,v.supply == DIRECT ? "%d tank%s on this line" :
                                "Controller + %d tank%s",tanks,tanks==1 ? "" : "s");
                addHoverLine(vec,buf);
            }
        }
    }
    if (const char *tip = usage(machine, r.kind)) addHoverLine(vec, tip);
}
}
