// Exercise dispatch, Home, the journal and Quick Craft as a single input path.
// The host supplies controller samples and the same service replies the overlay
// reads. Nothing in this fixture can address a live inventory.
namespace controller {
using GameMod = Menu;
struct SceCtrlData { uint32_t buttons; uint8_t lx,ly,rx,ry; };
static MenuInput input;
static SceCtrlData current_pad;
static uint32_t btnConfirm, btnAbort;
static bool activeMenu, hud;
static int devstate_hud() { return hud; }
static bool paused;
static int devstate_paused() { return paused; }
static bool hitch, slowHud;   // silent vs. an ongoing run of slow frames
static unsigned frameStamp = 1;
static unsigned devstate_browsing() { return hud || slowHud ? frameStamp : 0; }
static int devstate_left() { return !hud && !hitch && !slowHud; }
static int container, sorts[2];
static int devstate_container() { return container; }
static void sortRequest(int chest) { ++sorts[chest]; }
static void toggleRGBMode() {}
static Entry mockEntry = {"Workshop",nullptr,nullptr,false,false};
static Tab tab = {"Journal",&mockEntry,1,0};
static int crafts, groups, previews;
static void bench_taken();
static void request(int, BenchAction);
static uint32_t loaded;
static int loads;
static void loadPressed(uint32_t offer) { loaded = offer; ++loads; }
static int gifts, gaveItem, gaveCount;
static void give(int item, int count) { ++gifts; gaveItem = item; gaveCount = count; bench_taken(); }
static WorkshopBench bench = {request,0,0,0,0,loadPressed,0,nullptr,0,give,nullptr,0};
static auto data = workshop_recipes::catalogue(testRecipeIcon,&bench);

static void request(int index, BenchAction action)
{
    if (action == BENCH_CLEAR) bench.reply = 0;
    else if (action == BENCH_INACTIVE) bench.reply = benchResult(index,BENCH_MENU);
    else if (action == BENCH_LIST) {
        ++groups;
        bench.reply = benchResult(index,BENCH_LISTED) | (BenchWord(3)<<BENCH_SUPPLY);
    } else {
        if (action == BENCH_CRAFT) ++crafts;
        else ++previews;
        bench.reply = benchResult(index,action == BENCH_CRAFT ? BENCH_MADE : BENCH_MISSING);
    }
}

static void bench_taken() { bench.taken = 1 | 1 << 8 | 1 << 16; }

static int spawnFlips;
static int flipSpawns() { return ++spawnFlips & 1; }
// The volume bars as Extras registers them: nine rows, then a step down and a step up for each.
static int bars[LEVEL_ROWS], presses;
static bool barsLoaded;
static Entry barEntries[3 * LEVEL_ROWS];
static Tab barPage = {"Sound volumes",barEntries,3 * LEVEL_ROWS,0};
static void barStep(void *arg)
{
    const int k = int(intptr_t(arg)), i = k % LEVEL_ROWS;
    ++presses;
    if (k < LEVEL_ROWS) bars[i] = bars[i] ? 0 : 10;
    else if (k < 2 * LEVEL_ROWS) { if (bars[i]) --bars[i]; }
    else if (bars[i] < 10) ++bars[i];
}
static int wheelPicks, lastPick, meals, stowed[2];
static uint8_t wheelOn = 1;
static HandView handView = {[](int slot) { ++wheelPicks; lastPick = slot; },[] { ++meals; },[](int chest) { ++stowed[chest]; },&wheelOn,0};
static Wheel wheel = {0,0,-1,false,0};
static const char *hudAnswer;
static uint64_t hudAnswerUntil;
static void *getService(const char *name)
{
    if (!strcmp(name,"extras.volumePage.v1")) return barsLoaded ? &barPage : nullptr;
    if (!strcmp(name,HAND_VIEW)) return &handView;
    if (!strcmp(name,"extras.spawns.v1")) return reinterpret_cast<void *>(flipSpawns);
    if (!strcmp(name,WORKSHOP_BOOK_SERVICE)) return &workshopBook;
    if (!strcmp(name,WORKSHOP_RECIPES_SERVICE)) return &data;
    if (!strcmp(name,"workshop.journal.v1")) return &tab;
    if (!strcmp(name,"extras.sort.v1")) return reinterpret_cast<void *>(sortRequest);
    return nullptr;
}
void change_current_tab(int);
void menu_go_back();
#include "../../ZeroM-base/src/craft_bookmark.h"
static int saves;
static CraftBookmark savedMark;
static void saveCraftPreference(const CraftBookmark *mark) { ++saves; savedMark = *mark; }
#include "../../ZeroM-base/src/menu_controller.inc"
#include "../../ZeroM-base/src/menu_dispatch.inc"

static uint64_t now;
static void start(bool circle, WorkshopMarks marks, int first)
{
    input = {};
    btnConfirm = circle ? SCE_CTRL_CIRCLE : SCE_CTRL_CROSS;
    btnAbort = circle ? SCE_CTRL_CROSS : SCE_CTRL_CIRCLE;
    activeMenu = false;
    hud = true;
    currentMenu = nullptr;
    menu = {loaderTabs,3,PANEL_HOME};
    refreshHome();
    workshopPublish(&workshopBook,marks);
    workshopLastMarks = UINT64_MAX;
    workshopCursor = BOOK_AUTO;
    workshopTrail = {};
    workshopFrameFits = true;
    lastRecipe = first;
    craftSelection = 0;
    quickSession = leaving = previewPending = hitch = slowHud = false;
    journalPlace = {BOOK_AUTO,{{0}}};
    bench.job = bench.jobReply = 0;
    jobRestored = false;
    craftBookmark = {bookmarkVersion(&data),CRAFT_QUICK,0,{{0}}};
    saves = 0;
    crafts = groups = previews = 0;
    bench.reply = 0;
    now = 1000000;
}

static void poll(uint32_t raw, int delay = 33000, int count = 1)
{
    assert(count >= 1 && count <= 4);
    SceCtrlData pads[4];
    for (int i = 0; i < count; ++i) pads[i] = {raw,23,49,146,207};
    bool opened = activeMenu;
    applyInput(pads,count,now += delay);
    for (int i = 0; i < count; ++i) {
        const auto &pad = pads[i];
        assert(!pad.buttons);
        if (opened || activeMenu)
            assert(pad.lx == 127 && pad.ly == 127 && pad.rx == 127 && pad.ry == 127);
        else assert(pad.lx == 23 && pad.ly == 49 && pad.rx == 146 && pad.ry == 207);
    }
}

static void press(uint32_t key)
{
    for (int i = 0; i < 5; ++i) poll(i < 3 ? key : 0);
}

// Line protocol for the live test driver's host run. The production
// workshopReport text is checked after every press, including Back.
static int run(const char *layout, const char *progress, const char *first, bool craft)
{
    start(atoi(layout) != 0,strtoull(progress,nullptr,16),atoi(first));
    if (craft) data.bench = starter::start(workshopRead(&workshopBook),lastRecipe);
    static const struct { const char *name; uint32_t buttons; } keys[] = {
        {"select+r",SCE_CTRL_SELECT|SCE_CTRL_RTRIGGER}, {"select+l",SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER},
        {"select+triangle",SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE}, {"r",SCE_CTRL_RTRIGGER}, {"l",SCE_CTRL_LTRIGGER},
        {"up",SCE_CTRL_UP}, {"down",SCE_CTRL_DOWN}, {"left",SCE_CTRL_LEFT}, {"right",SCE_CTRL_RIGHT},
        {"cross",SCE_CTRL_CROSS}, {"circle",SCE_CTRL_CIRCLE}, {"triangle",SCE_CTRL_TRIANGLE},
        {"square",SCE_CTRL_SQUARE}, {"start",SCE_CTRL_START}, {"-",0}
    };
    char key[48], line[192], extended[192];
    while (scanf("%47s",key) == 1) {
        bool found = false;
        for (auto k : keys) if (!strcmp(k.name,key)) {
            press(k.buttons);
            found = true;
            break;
        }
        if (!found) return 1;
        if (craft) starter::serverTick();
        workshopReport(line,sizeof line,0);
        workshopReport(extended,sizeof extended,1);
        assert(!strncmp(extended,line,strlen(line)));
        if (strstr(line," closed ")) assert(!strcmp(line,extended));
        else {
            unsigned version = 0, upper = 0, lower = 0, high = 0, reply = 0, direct = 0;
            assert(sscanf(extended+strlen(line),"\nframe %u %8x%8x %8x%8x %u",&version,&upper,&lower,&high,&reply,&direct)==6);
            const BookCursor cursor = BookCursor(upper) << 32 | lower;
            assert(version == ZEROM_BUILD_NUMBER && cursor == workshopCursor && direct == directPanel());
            int index = recipeIndex(cursor);
            assert((BenchWord(high) << 32 | reply) == (index >= 0 && index < data.recipeCount ? data.bench->reply : 0));
        }
        if (craft) {
            printf("%s\n",line);
            starter::printInventory();
        } else {
            printf("%s\n%d %d %d %d %d %d\n",line,activeMenu,groups,previews,crafts,
                   bench.reply != 0,directPanel());
        }
        fflush(stdout);
    }
    if (craft) starter::finish();
    return 0;
}

// Creative: Square takes the selected line, once per press and only in the world.
// Survival keeps the old Square. The groups at the left are reached with Left.
static void testCreative()
{
    const WorkshopMarks old = workshopRead(&workshopBook);
    for (bool circle : {false,true}) {
        start(circle,0,0);
        gifts = 0;
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
        const BookCursor list = workshopCursor;
        assert(recipeBrowsing(list) && !recipeGrouping(list));
        press(SCE_CTRL_LEFT); assert(recipeGrouping(workshopCursor) && groups == 1);
        press(SCE_CTRL_DOWN); assert(recipeGrouping(workshopCursor) && groups == 2 && data.recipes[recipeIndex(workshopCursor)].category == 1);
        for (int i = 0; i < 40; ++i) poll(SCE_CTRL_LEFT);              // held, it stays there
        poll(0); assert(recipeGrouping(workshopCursor) && groups == 2);
        press(SCE_CTRL_UP); press(btnConfirm); assert(workshopCursor == list && !crafts && !gifts);
        press(SCE_CTRL_SQUARE); assert(!gifts);                         // Survival: the next craft that is ready
        press(SCE_CTRL_UP); bench.creative = 1;
        const int item = data.recipes[recipeIndex(workshopCursor)].output, amount = data.recipes[recipeIndex(workshopCursor)].amount;
        const BookCursor at = workshopCursor;
        press(SCE_CTRL_SQUARE); assert(gifts == 1 && gaveItem == item && gaveCount == amount && workshopCursor == at && bench.taken);
        press(SCE_CTRL_LEFT); assert(!bench.taken);                     // the message goes with the next button
        press(SCE_CTRL_SQUARE); assert(gifts == 1);
        press(SCE_CTRL_RIGHT);
        for (int i = 0; i < 40; ++i) poll(SCE_CTRL_DOWN | SCE_CTRL_SQUARE);   // held with a direction it scrolls and takes nothing more
        poll(0); assert(gifts <= 2);
        const int before = gifts;
        press(SCE_CTRL_START); assert(recipeFinding(workshopCursor));
        press(SCE_CTRL_SQUARE); assert(gifts == before + 1 && gaveItem == finderItem(workshopCursor) && recipeFinding(workshopCursor));
        hud = false; press(SCE_CTRL_SQUARE); hud = true; assert(gifts == before + 1);
        press(btnAbort); press(btnConfirm);                             // a card is crafted as always
        press(SCE_CTRL_SQUARE); assert(crafts == 1 && gifts == before + 1);
        bench.creative = 0;
        press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);
        assert(!activeMenu);
    }
    workshopPublish(&workshopBook,old);
    puts("PASS  Left leads to the groups, and in Creative Square takes one thing per press");
}

// Home and a mod's own page both open the bars, and Back leads to where they came from.
static void testVolumes()
{
    for (int i = 0; i < 3 * LEVEL_ROWS; ++i) barEntries[i] = {"\001",barStep,reinterpret_cast<void *>(intptr_t(i)),false,false};
    openVolumes();
    assert(!currentMenu && !activeMenu);                    // no Extras, no page
    for (bool circle : {false,true}) {
        barsLoaded = true;
        for (int &b : bars) b = 5;
        barPage.current_selected_entry = 0;
        start(circle,0,0);
        openVolumes();
        assert(!currentMenu);                               // the menu is closed
        Tab &home = loaderTabs[PANEL_HOME];
        int row = 0;
        while (strcmp(home.entries[row].name,"Sound volumes")) assert(++row < home.entry_count);
        press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);
        for (int i = 0; i < row; ++i) press(SCE_CTRL_DOWN);
        press(btnConfirm);
        assert(activeMenu && currentMenu == &volumeBars && !directPanel());
        press(SCE_CTRL_LEFT); press(SCE_CTRL_LEFT); press(SCE_CTRL_DOWN); press(SCE_CTRL_RIGHT);
        assert(bars[0] == 3 && bars[1] == 6);
        press(btnConfirm); assert(bars[1] == 0);
        press(btnConfirm); assert(bars[1] == 10);
        for (int i = 0; i < 20; ++i) press(SCE_CTRL_DOWN);
        press(SCE_CTRL_LEFT);
        assert(barPage.current_selected_entry == LEVEL_ROWS - 1 && bars[LEVEL_ROWS - 1] == 4);
        // Held for ten seconds a bar may run to its end, but not past it, and no other bar moves.
        for (int i = 0; i < 300; ++i) poll(SCE_CTRL_RIGHT);
        poll(0);
        assert(bars[LEVEL_ROWS - 1] >= 5 && bars[LEVEL_ROWS - 1] <= 10 && bars[0] == 3 && bars[2] == 5);
        press(btnAbort);
        assert(activeMenu && !currentMenu && menu.current_shown_tab == PANEL_HOME);
        // From a mod's page and back to it.
        static Entry one = {"Sound volumes",showVolumes,nullptr,false,false};
        static Tab mine = {"Extras",&one,1,0};
        static GameMod mod;
        mod.tabs = &mine; mod.tab_count = 1;
        changeMenu(&mod);
        press(btnConfirm);
        assert(currentMenu == &volumeBars && volumesFrom == &mod);
        openVolumes();
        assert(volumesFrom == &mod);                        // asking twice does not lose the way back
        press(btnAbort);
        assert(activeMenu && currentMenu == &mod);
        press(btnConfirm);
        for (int i = 0; i < 20; ++i) poll(btnAbort);        // held Back closes everything
        poll(0);
        assert(!activeMenu && !currentMenu && !volumesFrom);
        barsLoaded = false;
    }
    puts("PASS  Volume bars open from Home and from a mod's page, move with the D-pad and lead back");
}

static void testHolds()
{
    WorkshopMarks old = workshopRead(&workshopBook);
    const RecipeRange group = recipeRange(&data,0);
    const int first = group.first, count = group.last-group.first+1;
    assert(count == 12 && data.items[data.recipes[group.last].output].id == 1018);
    int tests = 0;
    for (bool circle : {false,true}) {
        for (uint32_t direction : {SCE_CTRL_UP,SCE_CTRL_DOWN}) {
            for (int period : {83333,50000,33333,16667,8333}) {
                for (int samples = 1; samples <= 4; ++samples) {
                    start(circle,0,first);
                    press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
                    assert(recipeBrowsing(workshopCursor) && recipeIndex(workshopCursor) == first);
                    for (int elapsed = 0; elapsed <= 1000000; elapsed += period)
                        poll(direction,period,samples);
                    int offset = recipeIndex(workshopCursor)-first;
                    int moved = direction == SCE_CTRL_DOWN ? offset : count-offset;
                    assert(moved >= 5 && moved <= 6 && groups == 1 && previews == 0 && crafts == 0);
                    poll(0);
                    press(btnConfirm);
                    assert(previews == 1 && !recipeBrowsing(workshopCursor));
                    // Ingredient selection moves once. No repeated spending or opening.
                    poll(direction,period,samples);
                    const BookCursor selected = workshopCursor;
                    for (int t = 0; t < 120; ++t) poll(direction,period,samples);
                    assert(workshopCursor == selected);
                    poll(0);
                    press(direction);
                    if (recipeList(&data.recipes[recipeIndex(selected)]).size > 1)
                        assert(workshopCursor != selected);
                    for (int t = 0; t < 120; ++t) poll(SCE_CTRL_SQUARE,period,samples);
                    assert(crafts == 1 && previews == 1);
                    poll(0);
                    hud = false;
                    press(SCE_CTRL_SQUARE);
                    assert(crafts == 1 && benchStatus(bench.reply,recipeIndex(workshopCursor)) == BENCH_MENU);
                    press(btnAbort);
                    press(btnAbort);
                    assert(!activeMenu && !bench.reply);
                    ++tests;
                }
            }
        }
        start(circle,0,first);
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
        poll(SCE_CTRL_DOWN);
        poll(SCE_CTRL_DOWN,359999);
        assert(recipeIndex(workshopCursor) == first+1);
        poll(SCE_CTRL_DOWN,1);
        assert(recipeIndex(workshopCursor) == first+2);
        poll(SCE_CTRL_DOWN,2000000);
        poll(SCE_CTRL_DOWN,139999);
        assert(recipeIndex(workshopCursor) == first+3);
        poll(SCE_CTRL_DOWN,1);
        assert(recipeIndex(workshopCursor) == first+4);
        poll(0);
        press(btnAbort);
        press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);
        for (int i = 0; i < 60; ++i) poll(SCE_CTRL_DOWN);
        assert(loaderTabs[PANEL_HOME].current_selected_entry == 1);
        poll(0);
        press(btnAbort);
        assert(!activeMenu);
    }
    for (bool circle : {false,true}) {
        start(circle,0,0);
        press(SCE_CTRL_SELECT|SCE_CTRL_RTRIGGER);
        press(SCE_CTRL_RIGHT);
        BookCursor saved = workshopCursor;
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
        BookCursor list = workshopCursor;
        press(SCE_CTRL_START);
        assert(recipeFinding(workshopCursor) && !bench.reply);
        for (int j=0; j<160; ++j) poll(SCE_CTRL_DOWN,33000,2);
        poll(0);
        assert(groups == 1 && !previews && !crafts && !bench.reply);
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
        assert(workshopCursor == list && groups == 2);
        press(SCE_CTRL_START);
        press(SCE_CTRL_RIGHT);
        press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);
        assert(!activeMenu && !bench.reply);
        press(SCE_CTRL_SELECT|SCE_CTRL_RTRIGGER);
        assert(activeMenu && workshopCursor == saved);
        press(btnAbort);
        assert(!activeMenu && !crafts);
    }
    // R sorts once per press on the bag or a chest, never in the world, in
    // the overlay, together with another button or as part of Select + R.
    start(false,0,0);
    auto tap = [](uint32_t keys) {
        SceCtrlData pad = {keys,127,127,127,127};
        for (int i = 0; i < 6; ++i) { pad.buttons = i < 4 ? keys : 0; applyInput(&pad,1,now += 33000); }
    };
    auto sorted = [&](int bag, int chest) { bool ok = sorts[0] == bag && sorts[1] == chest; sorts[0] = sorts[1] = 0; return ok; };
    sorts[0] = sorts[1] = 0;
    tap(SCE_CTRL_RTRIGGER); assert(sorted(0,0));
    hud = false;
    container = 1; tap(SCE_CTRL_RTRIGGER); assert(sorted(1,0));
    container = 2; tap(SCE_CTRL_RTRIGGER); assert(sorted(0,1));
    tap(SCE_CTRL_RTRIGGER|SCE_CTRL_CROSS); tap(SCE_CTRL_LTRIGGER); assert(sorted(0,0));
    container = 0; tap(SCE_CTRL_RTRIGGER); assert(sorted(0,0));
    container = 1; tap(SCE_CTRL_SELECT|SCE_CTRL_RTRIGGER); assert(sorted(0,0));
    container = 0;
    start(false,0,0);
    // Select + Down marks spawn places, once per chord and only in the world.
    // Down alone still sneaks, and Select must not reach the host options.
    auto chord = [&](uint32_t with) {
        SceCtrlData pad = {SCE_CTRL_SELECT,127,127,127,127};
        applyInput(&pad,1,now += 33000);
        for (int i = 0; i < 40; ++i) {
            pad.buttons = SCE_CTRL_SELECT | with;
            applyInput(&pad,1,now += 33000);
            assert(!pad.buttons);
        }
        for (uint32_t left : {with,0u,0u}) {
            pad.buttons = left;
            applyInput(&pad,1,now += 33000);
            assert(!pad.buttons);
        }
    };
    hud = true;
    chord(SCE_CTRL_DOWN); assert(spawnFlips == 1 && !activeMenu && !strcmp(hudAnswer,"Spawn check on") && hudAnswerUntil > now);
    chord(SCE_CTRL_DOWN); assert(spawnFlips == 2 && !strcmp(hudAnswer,"Spawn check off"));
    hud = false; chord(SCE_CTRL_DOWN); assert(spawnFlips == 2);
    hud = true;
    SceCtrlData alone = {SCE_CTRL_DOWN,127,127,127,127};
    applyInput(&alone,1,now += 33000); assert(alone.buttons == SCE_CTRL_DOWN && spawnFlips == 2);
    alone.buttons = 0; applyInput(&alone,1,now += 33000);
    chord(SCE_CTRL_LTRIGGER); assert(activeMenu);
    alone.buttons = SCE_CTRL_SELECT; applyInput(&alone,1,now += 33000);
    alone.buttons = SCE_CTRL_SELECT | SCE_CTRL_DOWN; applyInput(&alone,1,now += 33000); assert(spawnFlips == 2 && activeMenu);
    start(false,0,0);
    // Select + Up eats, only in the world.
    chord(SCE_CTRL_UP); assert(meals == 1 && !activeMenu && spawnFlips == 2);
    hud = false; chord(SCE_CTRL_UP); assert(meals == 1); hud = true;
    // L on the bag and on a chest puts away once per press. In the world it stays "use".
    auto tapL = [&](bool world, int screen) {
        hud = world; container = screen;
        for (uint32_t b : {uint32_t(SCE_CTRL_LTRIGGER),uint32_t(SCE_CTRL_LTRIGGER),0u}) { SceCtrlData pad = {b,127,127,127,127}; applyInput(&pad,1,now += 33000); assert(pad.buttons == b); }
        hud = true; container = 0;
    };
    stowed[0] = stowed[1] = 0;
    tapL(true,0); assert(!stowed[0] && !stowed[1]); tapL(false,1); assert(stowed[0] == 1 && !stowed[1]);
    tapL(false,2); assert(stowed[0] == 1 && stowed[1] == 1); tapL(false,0); assert(stowed[0] + stowed[1] == 2);
    // The wheel: a tap still steps, a held key opens it, the stick points and letting go takes the slot.
    auto feed = [&](uint32_t b, int rx, int ry, uint64_t step = 33000) { SceCtrlData pad = {b,10,20,(uint8_t)rx,(uint8_t)ry}; applyInput(&pad,1,now += step); return pad; };
    for (uint32_t key : {SCE_CTRL_LEFT,SCE_CTRL_RIGHT}) {
        assert(feed(key,127,127).buttons == key && feed(key,127,127).buttons == key && !wheel.open);
        feed(0,127,127); assert(!wheelPicks);
        for (int slot = 0; slot < WHEEL_SLOTS; ++slot) {
            feed(key,127,127);
            const SceCtrlData held = feed(key,127,127,WHEEL_HOLD); assert(wheel.open && !held.buttons);
            const SceCtrlData aimed = feed(key,127 + wheelSpot[slot][0],127 + wheelSpot[slot][1]);
            assert(!aimed.buttons && aimed.rx == 127 && aimed.ry == 127 && aimed.lx == 10 && aimed.ly == 20 && wheel.slot == slot);
            feed(key,127,127); assert(wheel.slot == slot);          // the stick may come back first
            assert(!feed(0,127,127).buttons && !wheel.open && lastPick == slot);
        }
        assert(wheelPicks == 9); wheelPicks = 0;
        // Opened and never pointed: nothing changes. The same with the switch off, a second button, or a screen.
        feed(key,127,127); feed(key,127,127,WHEEL_HOLD); assert(wheel.open); feed(0,127,127); assert(!wheelPicks);
        feed(key,127,127); feed(key,127,127,WHEEL_HOLD); hud = false; feed(key,255,127); assert(wheel.open && wheel.slot == 2); feed(key,127,127,WHEEL_GRACE); assert(!wheel.open); feed(0,127,127); hud = true; assert(!wheelPicks);
        // One long frame while waiting or pointing changes nothing. A press on a screen never starts it.
        feed(key,127,127); hud = false; feed(key,127,127,250000); hud = true; feed(key,127,127); assert(wheel.open);
        hud = false; feed(key,255,127,250000); hud = true; feed(0,127,127); assert(wheelPicks == 1 && lastPick == 2); wheelPicks = 0;
        hud = false; feed(0,127,127,WHEEL_GRACE); feed(key,127,127); feed(key,127,127,WHEEL_HOLD); assert(!wheel.open); feed(0,127,127); hud = true;
        wheelOn = 0; feed(key,127,127); assert(feed(key,255,127,WHEEL_HOLD).rx == 255 && !wheel.open); feed(0,127,127); wheelOn = 1;
        feed(key | SCE_CTRL_CROSS,127,127); feed(key | SCE_CTRL_CROSS,127,127,WHEEL_HOLD); assert(!wheel.open); feed(0,127,127);
    }
    testCreative();
    for (int y = 0; y < 256; ++y) for (int x = 0; x < 256; ++x) { const int at = wheelPoint(x,y), r = (x-127)*(x-127) + (y-127)*(y-127); assert((at < 0) == (r < WHEEL_REST * WHEEL_REST) && at < WHEEL_SLOTS); }
    puts("PASS  Item wheel picks all nine slots, Select + Up eats, L puts away, a tap on the D-pad still steps");
    puts("PASS  Select + Down flips the spawn check in the world and nothing else");
    puts("PASS  R sorts the open bag or chest once per press and nothing else");
    puts("PASS  Holding the finder D-pad made no inventory requests, both shortcuts restored the original quest");
    workshopPublish(&workshopBook,old);
    printf("PASS  %d held D-pad tests, 12-120 Hz, 1-4 samples, one group read, one batch per press, no crafts outside HUD\n",tests);
}
#include "workshop_choice.inc"
#include "workshop_job.inc"
} // namespace controller
