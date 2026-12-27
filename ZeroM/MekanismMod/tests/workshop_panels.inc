// Render the real loader views with representative module-owned labels.
struct Menu { Tab *tabs; int tab_count, current_shown_tab; };
#define MAX_NAME_LENGTH 128
#define MAX_ENTRIES_PER_TAB 100
#define sceClibStrcmp strcmp
#define sceClibStrncmp strncmp
#include "../../ZeroM-base/src/menu_view.inc"

#include "../../KitchenMod/src/register.h"
#include "../../BeyondMod/src/things.h"
#include "../../PipezMod/src/pipe_sides.h"
static const uint8_t *testRecipeIcon(int, int);
static bool previewAtlas(const char *, int);
static void doNothing(void *) {}

static void testPanelFrame(PanelView &view, int width, int height, const char *dir, const char *name)
{
    constexpr uint32_t untouched = 0xff403931;
    int pitch = width + 24;
    std::vector<uint32_t> frame(pitch * (height + 2), untouched);
    uint32_t *base = frame.data() + pitch;
    int margin = width == 720 ? 12 : 16;
    assert(panelRender(&view, base, pitch, width, height));
    assert(base[margin * pitch + margin + 8] == bookColors[WB_TEAL]);
    assert(!bookCache && bookHudValue == -1);
    for (int y = 0; y < height + 2; ++y) {
        int start = y <= margin || y > height - margin ? 0 : width - margin;
        for (int x = start; x < pitch; ++x) assert(frame[y * pitch + x] == untouched);
    }
    if (dir && name) {
        char path[1024];
        snprintf(path, sizeof path, "%s/workshop-preview-%s-%dx%d.rgba", dir, name, width, height);
        FILE *out = fopen(path, "wb");
        assert(out);
        for (int y = 0; y < height; ++y)
            assert(fwrite(base + pitch * y, 4, width, out) == (unsigned)width);
        fclose(out);
    }
}

static void testCraftButtons(const char *dir)
{
    constexpr uint32_t untouched = 0xff403931;
    const char *names[] = {"quick", "journal", "vanilla", "items", "resume", "ready"};
    for (int w : {720,960}) {
        int h = w == 720 ? 408 : 544;
        int left = w/6, top = w == 720 ? 90 : 120;
        for (int i=0; i<6; ++i) for (bool circle : {false,true}) {
            int pitch = w + 23;
            std::vector<uint32_t> frame(pitch*h,untouched);
            const char *name = i >= 4 ? "Garden Cloche" : nullptr;
            const int free = i == 3, at = i >= 3 ? 0 : i;
            assert(renderCraftChoice(craftChoiceAt(at,free),free,circle,i == 5,name,frame.data(),pitch,w,h));
            for (int k=0; k<3; ++k)
                assert(bookPixels[25][6+78*k] == (k == at ? WB_GOLD : WB_LINE));
            assert(!bookCache && bookHudValue == -1);
            for (int y=0; y<h; ++y) for (int x=0; x<pitch; ++x) {
                bool outside = x < left || x >= w-left || y < top || y >= h-top;
                assert((frame[pitch*y+x] == untouched) == outside);
            }
            if (dir && !circle) {
                char path[1024];
                snprintf(path,sizeof path,"%s/workshop-preview-craft-%s-%dx%d.rgba",dir,names[i],w,h);
                FILE *out = fopen(path,"wb");
                assert(out);
                for (int y=0; y<h; ++y) assert(fwrite(frame.data()+y*pitch,4,w,out) == (unsigned)w);
                assert(!fclose(out));
            }
        }
    }
    // The two beside the pause menu: in the middle of the height, off the game's buttons.
    for (int w : {720,960}) {
        const int h = w == 720 ? 408 : 544, pitch = w+23, menu = w == 720 ? 226 : 301;
        std::vector<uint32_t> frame(pitch*h,untouched);
        for (int right : {0,1}) assert(renderPauseSide(right,frame.data(),pitch,w,h));
        int top = h, bottom = -1, drawn[2] = {};
        for (int y=0; y<h; ++y) for (int x=0; x<pitch; ++x) if (frame[pitch*y+x] != untouched) {
            assert(x < menu || (x >= w-menu && x < w));
            ++drawn[x > w/2];
            if (y < top) top = y;
            bottom = y;
        }
        assert(drawn[0] == drawn[1] && drawn[0] > 15000 && top == h-1-bottom);
        if (dir) {
            char path[1024];
            snprintf(path,sizeof path,"%s/workshop-preview-pause-%dx%d.rgba",dir,w,h);
            FILE *out = fopen(path,"wb");
            assert(out);
            for (int y=0; y<h; ++y) assert(fwrite(frame.data()+y*pitch,4,w,out) == (unsigned)w);
            assert(!fclose(out));
        }
    }
    uint32_t sentinel = untouched;
    assert(!renderPauseSide(0,&sentinel,640,640,368) && sentinel == untouched);
    assert(!renderCraftChoice(CRAFT_VANILLA,0,0,0,nullptr,&sentinel,719,720,408) && sentinel == untouched);
    assert(!renderCraftChoice(CRAFT_QUICK,0,1,0,nullptr,&sentinel,720,720,220) && sentinel == untouched);
    puts("PASS  Crafting chooser, both highlights, resume label, button layouts and padded 720/960 frames");
}

namespace extrasSettings {
#include "../../ExtrasMod/src/settings.h"
}

// Every picture on the board and every side of a pipe can be reached with the D-pad, and a move never leaves the page.
static void testPanelMoves()
{
    Entry rows[BOARD_COUNT] = {};
    for (auto &e : rows) e = {"Auto jump: ON",doNothing,nullptr};
    Tab board = {"Extras",rows,BOARD_COUNT,0};
    assert(boardPage(&board));
    int seen[BOARD_COUNT] = {};
    for (auto &line : boardCells) for (int row : line) if (row >= 0) { assert(row < BOARD_COUNT); ++seen[row]; }
    for (int n : seen) assert(n == 1);
    auto reach = [](const Tab &tab, int actions) {
        unsigned found = 1u << 2, before = 0;
        while (found != before) {
            before = found;
            for (int i = 0; i < actions; ++i) if (before >> i & 1) for (int k = 0; k < 4; ++k) {
                int to = panelStep(&tab,i,actions,k == 0 ? -1 : k == 1,k == 2 ? -1 : k == 3);
                assert(to >= 0 && to < actions);
                found |= 1u << to;
            }
        }
        return found;
    };
    assert(reach(board,BOARD_COUNT) == (1u << BOARD_COUNT) - 1);
    assert(boardStep(2,-1,0) == 2 && boardStep(2,1,0) == 3 && boardStep(8,1,0) == 21 && boardStep(21,1,0) == 4 && boardStep(2,0,1) == 6 && boardStep(24,0,1) == 26 && boardStep(26,0,1) == 1);
    static const char *const words[] = {"Below\t-\tAir","Above\t-\tAir","Front\t-\tAir","Behind\t-\tAir","Right\t-\tAir","Left\t-\tAir"};
    Entry sides[8] = {};
    for (int i = 0; i < 6; ++i) sides[i] = {words[i],doNothing,nullptr};
    Tab plan = {"Item connections",sides,8,2};
    assert(planPage(&plan) && reach(plan,6) == 63);
    assert(planStep(&plan,2,0,1) == 3 && planStep(&plan,5,1,0) == 4 && planStep(&plan,2,1,0) == 1 && planStep(&plan,5,0,1) == 0 && planStep(&plan,1,0,1) == 4);
    // Walk one block the way each word says and compare with the game's own directions: down, up, north, south, west, east.
    static const int dx[] = {0,0,0,0,-1,1}, dz[] = {0,0,-1,1,0,0}, lookX[] = {0,-1,0,1}, lookZ[] = {1,0,-1,0};   // facing south, west, north, east
    for (int facing = 0; facing < 4; ++facing) for (int d = 0; d < 6; ++d) {
        const char *word = sideWord(d,facing);
        int fx = lookX[facing], fz = lookZ[facing], x = 0, z = 0;
        if (!strcmp(word,"Front")) x = fx, z = fz;
        else if (!strcmp(word,"Behind")) x = -fx, z = -fz;
        else if (!strcmp(word,"Right")) x = -fz, z = fx;
        else if (!strcmp(word,"Left")) x = fz, z = -fx;
        else assert(!strcmp(word,d ? "Above" : "Below") && d < 2);
        assert(x == dx[d] && z == dz[d]);
    }
    int aux;
    assert(pictureItem(281<<4|15,true,&aux) == 1049 && aux == 15 && pictureItem(283<<4|3,true,&aux) == 1051 && aux == 1);
    assert(pictureItem(283<<4|6,true,&aux) == 1051 && aux == 6 && pictureItem(254<<4|5,false,&aux) == 254 && aux == 5);
    assert(pictureItem(54<<4|2,true,&aux) == 54 && aux == 0 && pictureItem(62<<4|4,true,&aux) == 61 && pictureItem(146<<4,true,&aux) == 54 && pictureItem(1<<4,false,&aux) == 1 && pictureItem(2<<4,false,&aux) == 3);
    puts("PASS  Extras board and pipe plan, every picture within reach of the D-pad");
}

// The volume bars: the D-pad stays on the nine rows, every step of a bar shows, silence is written out.
static void testLevels(const char *dir)
{
    static const char *const names[LEVEL_ROWS] = {"Villagers","Animals","Monsters","You","Footsteps","Blocks","Machines","Weather","Nature"};
    char text[LEVEL_ROWS][24];
    Entry rows[3 * LEVEL_ROWS];
    int bars[LEVEL_ROWS] = {10,7,4,10,2,10,6,0,9};
    auto write = [&] {
        for (int i = 0; i < 3 * LEVEL_ROWS; ++i) {
            char mark[8];
            pagePicture(mark,PICTURE_SOUNDS + i % LEVEL_ROWS,0,!bars[i % LEVEL_ROWS]);
            if (i < LEVEL_ROWS) snprintf(text[i],sizeof text[i],"%s%s\t%d",mark,names[i],bars[i]);
            rows[i] = {text[i % LEVEL_ROWS],doNothing,nullptr};
        }
    };
    write();
    Tab tab = {"Sound volumes",rows,3 * LEVEL_ROWS,0};
    assert(levelsPage(&tab) && !boardPage(&tab) && !planPage(&tab) && !radarPage(&tab));
    assert(panelStep(&tab,0,27,0,-1) == 0 && panelStep(&tab,0,27,0,1) == 1 && panelStep(&tab,8,27,0,1) == 8 && panelStep(&tab,20,27,0,1) == 0);
    Menu menu = {&tab,1,0};
    PanelView view = {&menu,&workshopBook,"Sound volumes",PANEL_MOD,ZEROM_BUILD_NUMBER,7,false,false,false,0};
    for (int i = 0; i < LEVEL_ROWS; ++i) for (int bar = 0; bar <= 10; ++bar) {
        tab.current_selected_entry = i;
        const int keep = bars[i];
        bars[i] = bar;
        write();
        const bool shot = i == 6 && bar == 6;
        testPanelFrame(view,720,408,dir,shot ? "volumes" : nullptr);
        const int y = LEVEL_TOP + i * LEVEL_STEP + 8;
        for (int k = 0; k < 10; ++k) assert(bookPixels[y][LEVEL_X + k * LEVEL_BLOCK + 3] == (k < bar ? WB_GOLD : WB_LINE));
        bars[i] = keep;
    }
    write();
    testPanelFrame(view,960,544,dir,"volumes");
    puts("PASS  Volume page, every step of nine bars");
}

// A station at work: the bar follows the number, the slot shows what is ready, and the cursor finds all three places.
static void testWork(const char *dir)
{
    char slot[32], info[96];
    Entry rows[5] = {{slot,doNothing,nullptr},{"Stop",doNothing,nullptr},{"Back",doNothing,nullptr},{info,nullptr,nullptr},{"Steel Pickaxe Head",nullptr,nullptr}};
    Tab tab = {"Smeltery",rows,5,0};
    Menu menu = {&tab,1,0};
    PanelView view = {&menu,&workshopBook,"Smeltery",PANEL_MOD,ZEROM_BUILD_NUMBER,7,true,true,false,0};
    auto write = [&](int inputs, int percent, int ready) {
        sprintf(pagePicture(slot,1104,0,!ready),"%.0d",ready);
        char *to = info;
        *to++ = PAGE_WORK;
        for (int i = 0; i < inputs; ++i) { to = pagePicture(to,i ? 264 + i : 1104,0,0); to += sprintf(to,"%d",i + 1); }
        sprintf(to,"\t%d\t24 s\t1 / 8",percent);
    };
    write(1,0,0);
    assert(workPage(&tab) && !levelsPage(&tab) && !boardPage(&tab) && !planPage(&tab) && !radarPage(&tab) && actionCount(&tab) == 3);
    assert(panelStep(&tab,0,3,0,1) == 1 && panelStep(&tab,1,3,0,1) == 2 && panelStep(&tab,2,3,0,1) == 2 && panelStep(&tab,2,3,1,0) == 0 && panelStep(&tab,0,3,-1,0) == 1);
    for (int percent = 0; percent <= 100; percent += 10) for (int inputs = 1; inputs <= 5; ++inputs) {
        tab.current_selected_entry = inputs % 3;
        write(inputs,percent,percent / 10);
        testPanelFrame(view,720,408,dir,percent == 40 && inputs == 3 ? "work" : nullptr);
        const int y = WORK_SLOTS + 11, wide = (WORK_BAR - 4) * percent / 100;
        for (int x = 0; x < WORK_BAR - 4; ++x) assert(bookPixels[y][WORK_BAR_X + 2 + x] == (x >= wide ? WB_INK : percent == 100 ? WB_GREEN : WB_GOLD));
        assert(bookPixels[WORK_SLOTS - 7][WORK_OUT_X + 2] == (percent >= 10 ? WB_EMERALD : WB_INK));
        assert(bookPixels[WORK_SLOTS - 9][WORK_OUT_X + 9] == (inputs % 3 == 0 ? WB_GOLD : percent >= 10 ? WB_TEAL : WB_LINE));
    }
    tab.current_selected_entry = 0; write(4,100,24);
    testPanelFrame(view,960,544,dir,"work-ready");
    rows[4].name = "Take what is ready first."; write(1,0,0); tab.current_selected_entry = 1;
    testPanelFrame(view,960,544,dir,"work-empty");
    puts("PASS  Station page: bar, output slot and cursor");
}

// The Big Smeltery: every fill of the tank, any number of layers, and the D-pad reaches everything from everywhere.
static void testTank(const char *dir)
{
    char text[TANK_COUNT][96];
    Entry rows[TANK_COUNT];
    Tab tab = {"Big Smeltery",rows,TANK_COUNT,0};
    Menu menu = {&tab,1,0};
    PanelView view = {&menu,&workshopBook,"Big Smeltery",PANEL_MOD,ZEROM_BUILD_NUMBER,7,true,true,false,0};
    static const struct { int item; const char *name; const char *color; char kind; } things[] = {{1100,"Osmium","9fd6e6",'m'},{1104,"Steel","b4b8c4",'m'},{1284,"Rose Gold","f59a86",'m'},
        {382,"Glistering Melon","e86a50",'-'},{1285,"Slime Steel","52cf9a",'m'}};
    auto write = [&](const int *units, int layers, int percent, int ready, const char *left, const char *say) {
        int total = 0;
        for (int i = 0; i < TANK_COUNT; ++i) { text[i][0] = 0; rows[i] = {text[i],nullptr,nullptr}; }
        sprintf(pagePicture(text[0],1306,0,!ready),"%.0d",ready);
        strcpy(text[1],"Put metal in"); strcpy(text[2],"Stop casting");
        for (int i = 0; i < 3 + layers; ++i) rows[i].func = doNothing;
        for (int i = 0; i < layers; ++i) { sprintf(pagePicture(text[3 + i],things[i].item,0,0),"%s\t%d",things[i].name,units[i]); total += units[i]; }
        char *to = text[TANK_DATA] + sprintf(text[TANK_DATA],"%c%d\t32\t%d\t%s\t",PAGE_TANK,total,percent,left);
        for (int i = 0; i < layers; ++i) to += sprintf(to,"%02d%s%c",units[i],things[i].color,things[i].kind);
        assert(to - text[TANK_DATA] < 96);
        strcpy(text[9],say);
    };
    int frames = 0;
    for (int layers = 0; layers <= 5; ++layers) for (int each = 1; each * layers <= 32 && each < 33; each += layers ? 3 : 40) {
        int units[5] = {each,each,each,each,each};
        write(units,layers,each * 3,each / 2,"3 left","Pick a metal to cast it.");
        assert(tankPage(&tab) && !workPage(&tab) && !levelsPage(&tab) && !boardPage(&tab) && !planPage(&tab) && !radarPage(&tab) && actionCount(&tab) == 3 + layers);
        for (int from = 0; from < 3 + layers; ++from) {         // everything within reach
            bool seen[8] = {};
            seen[from] = true;
            for (int again = 0; again < 8; ++again) for (int at = 0; at < 3 + layers; ++at) if (seen[at])
                for (int d = 0; d < 4; ++d) {
                    int to = panelStep(&tab,at,3 + layers,d == 0 ? 1 : d == 1 ? -1 : 0,d == 2 ? 1 : d == 3 ? -1 : 0);
                    assert(to >= 0 && to < 3 + layers);
                    seen[to] = true;
                }
            for (int at = 0; at < 3 + layers; ++at) assert(seen[at]);
            tab.current_selected_entry = from;
            testPanelFrame(view,720,408,dir,nullptr);
            for (int unit = 0; unit < 32; ++unit)               // the height tells how full it is
                assert((bookPixels[TANK_TOP + 1 + 96 - unit * TANK_UNIT - 2][TANK_X + 5] == WB_INK) == (unit >= each * layers));
            ++frames;
        }
    }
    const int full[5] = {9,6,8,2,7};
    char say[96], *to = pagePicture(say,265,0,1);
    to += sprintf(to,"1 more: ");
    strcpy(pagePicture(to,1284,0,0),"Rose Gold");
    write(full,5,50,2,"3 left",say);
    for (int at : {0,1,5,6}) { tab.current_selected_entry = at; char name[24]; sprintf(name,"tank-%d",at); testPanelFrame(view,at == 1 ? 960 : 720,at == 1 ? 544 : 408,dir,name); }
    write(full,0,0,0,"","Empty. Put metal in.");
    tab.current_selected_entry = 1;
    testPanelFrame(view,720,408,dir,"tank-empty");
    printf("PASS  Tank page: %d fills and cursors, every row within reach\n",frames);
}

// A mod's page is kept between frames. Whatever changes in between, the screen must equal a page drawn from nothing.
static void testPanelCache(int w, int h)
{
    const int pitch = w == 720 ? 768 : 1024;
    char mark[8], first[72], second[72];
    pagePicture(mark,PICTURE_PLACES,0,0);
    snprintf(first,sizeof first,"%sWaystone 2\t412 m  NW\t-290 -292",mark);
    snprintf(second,sizeof second,"%sWaystone 3\t38 m  E\t38 2",mark);
    Entry rows[] = {{first,doNothing,nullptr},{second,doNothing,nullptr},{"Rename to\tHome",doNothing,nullptr}};
    Tab tab = {"Waystone   /   Home",rows,3,0};
    Menu menu = {&tab,1,0};
    PanelView view = {&menu,&workshopBook,"Waystone   /   Home",PANEL_MOD,ZEROM_BUILD_NUMBER,7,false,true,false,0};
    std::vector<uint32_t> frame(pitch * h), fresh(pitch * h), last;
    int kept = 0;
    // `same`: the page has to come from the last frame. Otherwise it has to be drawn again.
    auto check = [&](bool same) {
        uint32_t before = bookPanelKey;
        std::fill(frame.begin(),frame.end(),0x00bada55);
        assert(panelRender(&view,frame.data(),pitch,w,h) && bookPanelKey && (before == bookPanelKey) == same);
        kept += same;
        bookPanelKey = 0;
        std::fill(fresh.begin(),fresh.end(),0x00bada55);
        assert(panelRender(&view,fresh.data(),pitch,w,h) && frame == fresh);
        // The same page with every row worked out in full.
        const uint32_t key = bookPanelKey;
        std::vector<uint32_t> whole(pitch * h,0x00bada55);
        const int pw = view.kind == PANEL_PIPES ? 324 : 336, large = w == 960, at = large ? 16 : 12;
        int ph = 0;
        while (at + (ph + 1) * 2 <= h && fresh[(at + ph * 2) * pitch + at] != 0x00bada55) ++ph;
        if (large) ph = ph * 3 / 4;
        bookPanelKey = 0;
        bookBlit(whole.data() + at * pitch + at,pitch,pw,ph,large);
        bookPanelKey = key;
        assert(ph > 90 && whole == fresh);
    };
    bookPanelKey = 0;
    check(false); check(true);
    view.beat = 5; check(true);                                             // nothing moves on this page
    strcpy(strchr(first,'\t'),"\t411 m  NW\t-290 -291"); check(false); check(true);      // the same text buffer, new words
    tab.current_selected_entry = 1; check(false);
    rows[2].func = nullptr; tab.current_selected_entry = 2; check(false); rows[2].func = doNothing; tab.current_selected_entry = 1; check(false);
    view.circle = true; check(false);
    view.title = "Waystone   /   Mine"; check(false);
    tab.entry_count = 2; check(false); check(true);
    ++workshopAtlasVersion; check(false);                                   // another texture pack
    // Whatever draws into the shared page in between makes the panel start over.
    std::vector<uint32_t> other(pitch * h);
    bookHudValue = -1; bookFlightMeter(other.data(),pitch,w,h,300); check(false);
    assert(renderCraftChoice(CRAFT_QUICK,0,1,0,nullptr,other.data(),pitch,w,h)); check(false);
    assert(bookRender(&workshopBook,nullptr,0,0,other.data(),pitch,w,h)); check(false);
    WorkshopMarks marks = workshopRead(&workshopBook);
    if (!marks && bookPaintNotice(&workshopBook,WORKSHOP_WELCOME)) check(false);
    // The dots of a pipe move with the beat, and stand still between two beats.
    Entry sides[8] = {};
    static const char *const words[] = {"Below\t-\tAir","Above\t-\tAir","Front\tPULL\tChest","Behind\t-\tAir","Right\tPUSH\tFurnace","Left\t-\tAir"};
    for (int i = 0; i < 6; ++i) sides[i] = {words[i],doNothing,nullptr};
    sides[6].name = mark; sides[7].name = "";
    Tab plan = {"Item connections",sides,8,2};
    menu.tabs = &plan; view.kind = PANEL_PIPES;
    check(false); check(true); last = frame;
    ++view.beat; check(false); assert(frame != last); check(true);
    if (w == 720) printf("PASS  Mod pages are kept between frames and never stale, %d kept\n",kept);
}

static void testPanels(const char *dir)
{
    testPanelMoves();
    testLevels(dir);
    testWork(dir);
    testTank(dir);
    testPanelCache(720,408);
    testPanelCache(960,544);
    Entry actions[] = {{"Workshop Journal", doNothing, nullptr}, {"Quick Craft", doNothing, nullptr},
                       {"Extras", doNothing, nullptr},
                       {"Sound volumes", doNothing, nullptr}, {"Cookbook", doNothing, nullptr},
                       {"Installed mods", doNothing, nullptr}};
    Entry mods[] = {{"Game Mode Switcher", doNothing, nullptr}, {"Super Funny Mod", doNothing, nullptr},
                    {"Custom Items", doNothing, nullptr}, {"Netherite", doNothing, nullptr},
                    {"Extras", doNothing, nullptr}, {"Pipez", doNothing, nullptr}, {"Mekanism", doNothing, nullptr}};
    Entry extras[] = {{"Skip PSN notice: ON", doNothing, nullptr}, {"Skip autosave notice: OFF", doNothing, nullptr},
                      {"Set day  (noon)", doNothing, nullptr}, {"Set night  (midnight)", doNothing, nullptr},
                      {"Auto sprint: ON", doNothing, nullptr}, {"Auto jump: OFF", doNothing, nullptr},
                      {"Tree felling: ON", doNothing, nullptr}, {"Keep Inventory: ON", doNothing, nullptr},
                      {"Always Day: OFF", doNothing, nullptr},
                      {"Sort with R: ON", doNothing, nullptr}, {"Vein mining: ON", doNothing, nullptr},
                      {"Item magnet: OFF", doNothing, nullptr}, {"Food info: ON", doNothing, nullptr}, {"Minimap: OFF", doNothing, nullptr},
                      {"Skip hidden land: ON", doNothing, nullptr}, {"Suit night vision: ON", doNothing, nullptr},
                      {"Suit speed and step: ON", doNothing, nullptr}, {"Harvest crops: ON", doNothing, nullptr},
                      {"Refill hand: ON", doNothing, nullptr}, {"Map info line: ON", doNothing, nullptr},
                      {"Spawn check: OFF", doNothing, nullptr}, {"Strange dreams: ON", doNothing, nullptr},
                      {"Torch from pickaxe: ON", doNothing, nullptr}, {"Item wheel: ON", doNothing, nullptr}, {"Put away with L: ON", doNothing, nullptr},
                      {"Quick eat: ON", doNothing, nullptr}, {"Steadier aim: OFF", doNothing, nullptr}, {"Tool warning: ON", doNothing, nullptr}, {"Sound volumes", doNothing, nullptr}};
    // Pipe rows as Pipez writes them: side, flow, picture and name.
    char own[8], portText[6][72];
    pagePicture(own,254,5,0);
    struct { const char *side, *flow, *name; int item, aux; } ports[6] = {
        {"Below","-","Air",0,0}, {"Above","-","Cobblestone",4,0}, {"Front","PULL","Chest",54,0},
        {"Behind","PUSH","Electrolytic Separator",1049,15}, {"Right","LINK","Universal Pipe",254,5}, {"Left","PUSH","Furnace",61,0}};
    Entry connections[8] = {};
    for (int i = 0; i < 6; ++i) {
        char mark[8] = "";
        if (ports[i].item) pagePicture(mark,ports[i].item,ports[i].aux,0);
        snprintf(portText[i],72,"%s\t%s\t%s%s",ports[i].side,ports[i].flow,mark,ports[i].name);
        connections[i] = {portText[i],doNothing,nullptr};
    }
    connections[6] = {own,nullptr,nullptr};
    connections[7] = {"",nullptr,nullptr};
    Tab tabs[] = {{"Home", actions, 6, 0}, {"Mods", mods, 7, 4}, {"Controls", actions, 1, 0}};
    Menu root = {tabs, 3, 0};
    // After a cold start Home is the first page of all. Its cookbook picture once took the place of the page's own colours.
    {
        const std::vector<uint32_t> own(bookColors,bookColors + WB_PALETTE);
        std::vector<uint32_t> out(720 * 408);
        bookColorCount = 0;
        std::memset(bookColorIndex,0,sizeof bookColorIndex);
        bookPanelKey = 0;
        PanelView first = {&root, &workshopBook, "ZeroM", PANEL_HOME, ZEROM_BUILD_NUMBER, 7, false, false, false};
        assert(panelRender(&first,out.data(),720,720,408) && bookColorCount > WB_PALETTE);
        assert(std::equal(own.begin(),own.end(),bookColors));
    }
    const int options = sizeof extras / sizeof extras[0];
    static_assert(options == sizeof extrasHints / sizeof extrasHints[0], "Every Extras action has one hint");
    static_assert(options == extrasSettings::NUM_FEATURES + 3, "The page lost its hints when Extras grew and this list did not");
    for (int i = 0; i < extrasSettings::NUM_FEATURES; ++i) {
        const char *name = extrasSettings::FEATURES[i].name;
        assert(!strncmp(extras[i < 2 ? i : i + 2].name, name, strlen(name)));
    }
    Tab mod = {"Extras", extras, options, 2};
    Menu child = {&mod, 1, 0};
    Tab pipe = {"Item connections", connections, 8, 2};
    Menu routing = {&pipe, 1, 0};
    assert(actionCount(&pipe) == 6);
    if (dir && previewAtlas(getenv("WORKSHOP_ATLAS"),1)) assert(previewAtlas(getenv("WORKSHOP_ATLAS"),0));
    workshopPublish(&workshopBook, 0x20000fu);
    for (int w : {720, 960}) {
        int h = w == 720 ? 408 : 544;
        PanelView view = {&root, &workshopBook, "ZeroM", PANEL_HOME, ZEROM_BUILD_NUMBER, 7, false, false, false};
        const char *labels[] = {"home", "mods", "controls"};
        for (int i = 0; i < 3; ++i) {
            root.current_shown_tab = i;
            view.kind = (PanelKind)i;
            testPanelFrame(view, w, h, dir, labels[i]);
        }
        root.current_shown_tab = 0;
        for (int i = 0; i < tabs[0].entry_count; ++i) {
            tabs[0].current_selected_entry = i;
            view.kind = PANEL_HOME;
            view.book = nullptr;
            testPanelFrame(view, w, h, dir, i == 1 ? "home-craft" : nullptr);
            if (i == 1) assert(bookPixels[43 + 18 + 7][18] == WB_GOLD);
        }
        tabs[0].current_selected_entry = 0;
        view = {&child, &workshopBook, "Extras", PANEL_MOD, ZEROM_BUILD_NUMBER, 7, false, false, false};
        for (int i = 0; i < mod.entry_count; ++i) {
            assert(bookWidth(extrasHints[i]) <= 262);
            mod.current_selected_entry = i;
            testPanelFrame(view, w, h, dir, i == 6 ? "extras" : i == 5 ? "extras-off" : nullptr);
            // Every switch shows its own state, wherever the selection is.
            for (int cell = 0; cell < BOARD_LINES * BOARD_ROW; ++cell) {
                int row = boardCells[cell / BOARD_ROW][cell % BOARD_ROW];
                if (row < 0 || row == i) continue;
                const char *name = extras[row].name;
                assert(bookPixels[BOARD_TOP + cell / BOARD_ROW * BOARD_LINE + 13][boardX(cell / BOARD_ROW,cell % BOARD_ROW) + 2] ==
                       (strstr(name,": ON") ? WB_EMERALD : strchr(name,':') ? WB_INK : WB_PAPER));
            }
        }
        mod.entry_count = 4;  // older version without the three gameplay switches
        mod.current_selected_entry = 2;
        testPanelFrame(view, w, h, nullptr, nullptr);
        mod.entry_count = 7;
        testPanelFrame(view, w, h, nullptr, nullptr);
        mod.entry_count = options;
        view = {&routing, &workshopBook, "Pipez   /   Item connections", PANEL_PIPES, ZEROM_BUILD_NUMBER, 7, false, true, false};
        for (int i = 0; i < 6; ++i) {
            pipe.current_selected_entry = i;
            static const char *const files[] = {nullptr,"routing-block","routing","routing-push","routing-link",nullptr};
            for (view.beat = 0; view.beat < 6; ++view.beat) testPanelFrame(view, w, h, view.beat ? nullptr : dir, files[i]);
            view.beat = 0;
        }
        connections[7].name = "Saved pipe limit reached";
        testPanelFrame(view, w, h, nullptr, nullptr);
        connections[7].name = "";
        connections[3].name = "South     PUSH    Chest";           // an older Pipez: a plain list again
        assert(!planPage(&pipe));
        testPanelFrame(view, w, h, nullptr, nullptr);
        connections[3].name = portText[3];

        // The Waystone list: distance and direction line up on the right.
        static char stoneText[11][72];
        struct { int name; const char *label, *place; int x, z; bool here; } spots[] = {
            {1,"Home","412 m  NW",-300,-282,true}, {2,"Mine","1208 m  E",1208,12,true}, {3,"Farm 2","90 m  SW",-60,66,true},
            {13,"Forest","0 m",0,0,true}, {16,"Mountain","29999999 m  S",0,29999999,true}, {22,"Harbor","640 m  N",40,-640,true},
            {10,"Outpost","Nether",0,0,false}};
        Entry stones[10] = {};
        int stoneCount = 0;
        for (auto &s : spots) {
            char *at = pagePicture(stoneText[stoneCount],PICTURE_PLACES + s.name,0,0);
            if (s.here) snprintf(at,64,"%s\t%s\t%d %d",s.label,s.place,s.x,s.z);
            else snprintf(at,64,"%s\t%s",s.label,s.place);
            stones[stoneCount] = {stoneText[stoneCount],doNothing,nullptr}; ++stoneCount;
        }
        for (int k = 0; k < 2; ++k) {
            snprintf(pagePicture(stoneText[stoneCount] + sprintf(stoneText[stoneCount],"Rename to\t"),PICTURE_PLACES + (k ? 3 : 5),0,0),32,k ? "Farm" : "Storage");
            stones[stoneCount] = {stoneText[stoneCount],doNothing,nullptr}; ++stoneCount;
        }
        Tab stoneTab = {"Waystone   /   Village", stones, stoneCount, 0};
        Menu stoneMenu = {&stoneTab, 1, 0};
        view = {&stoneMenu, &workshopBook, stoneTab.name, PANEL_MOD, ZEROM_BUILD_NUMBER, 7, false, true, false};
        assert(radarPage(&stoneTab));
        for (int i = 0; i < stoneCount; ++i) {
            stoneTab.current_selected_entry = i;
            testPanelFrame(view, w, h, dir, i == 1 ? "waystone" : i == 6 ? "waystone-nether" : i == 7 ? "waystone-name" : nullptr);
        }
        Entry alone[] = {stones[7],stones[8],{"Place one more to travel.",nullptr,nullptr}};
        stoneTab = {"Waystone   /   Waystone 32", alone, 3, 0};
        testPanelFrame(view, w, h, dir, "waystone-alone");

        // Rows with pictures: a kitchen list, a dish, the metals and the forge.
        addPagePictures(crops::pictureOfItem);
        addPagePictures(crops::pictureOfItem);
        addPagePictures(beyond::pictureOf);
        addPagePictures(testRecipeIcon);
        assert(pagePictureCount == 3);
        dish::Pantry stock = {};
        stock.fill();
        for (int i = 0; i < stock.size; ++i) for (int item : {265,266,296,297,1104,377,1200,1202,1203,1242,1243,1244,392})
            if (stock.stock[i].key.id == item) stock.stock[i].bag = 6;
        static char lines[24][96];
        const int stations[] = {dish::STOVE,dish::SMELTERY,dish::POT};
        for (int page = 0; page < 3; ++page) {
            Entry rows[24] = {};
            int sorted[dish::COUNT], found = dish::order(stock,stations[page],sorted), n = 0;
            if (page == 1) for (int m = 0; m < tinker::METAL_COUNT; ++m) { dish::metalText(m,stock.have(tinker::METALS[m].ingot),lines[n],96,snprintf); rows[n] = {lines[n],doNothing,nullptr}; ++n; }
            for (int i = 0; i < found && n < 13; ++i) { dish::rowText(stock,sorted[i],lines[n],96,snprintf); rows[n] = {lines[n],doNothing,nullptr}; ++n; }
            dish::effectRow(sorted[0],lines[n],96,snprintf); rows[n] = {lines[n],nullptr,nullptr}; ++n;
            Tab shown = {dish::stationName(stations[page]),rows,n,0};
            Menu only = {&shown,1,0};
            view = {&only,&workshopBook,shown.name,PANEL_MOD,ZEROM_BUILD_NUMBER,7,false,true,false};
            const char *file[] = {"pictures-stove","pictures-smeltery","pictures-pot"};
            for (int i = 0; i < n - 1; ++i) {
                shown.current_selected_entry = i;
                testPanelFrame(view,w,h,dir,i == 1 ? file[page] : nullptr);
                assert(bookColorCount < 256);
            }
        }

        // An oversized menu, missing book service, long third-party labels,
        // empty tabs and regional confirm / cancel assignments.
        Entry rows[MAX_ENTRIES_PER_TAB] = {};
        for (auto &e : rows) e = {"An entry with a long name that exceeds the width of a regular panel on the Vita", doNothing, nullptr};
        Tab many[] = {{"First", rows, 100, 50}, {"Second", rows, 1, 0}, {"Third", rows, 0, 0},
                      {"A very long last tab", rows, 100, 99}};
        Menu generic = {many, 4, 0};
        view = {&generic, nullptr, "Another mod", PANEL_MOD, ZEROM_BUILD_NUMBER, 7, true, false, false};
        for (int i = 0; i < 4; ++i) {
            generic.current_shown_tab = i;
            testPanelFrame(view, w, h, nullptr, nullptr);
        }
        view.kind = PANEL_LEGACY;
        testPanelFrame(view, w, h, nullptr, nullptr);
    }
}

static void testRowGroups(int w, int h, int pitch)
{
    static_assert(WB_GROUPS == 30 && WB_GROUP_WIDTH == 12, "Update the scanline fixture");
    const uint32_t all = 0x3fffffffu;
    uint32_t expected[WB_H] = {all};
    memset(bookPixels, WB_NAVY, sizeof bookPixels);
    // An isolated change and restoration in every group, including
    // the first and last pixels of the row and both sides of a boundary.
    for (int g = 0; g < 30; ++g) {
        int y = 2 + 2 * g;
        bookPixels[y][12 * g + (g == 29 ? 11 : g % 12)] = WB_ICE;
        expected[y] = expected[y + 1] = 1u << g;
    }
    bookPixels[62][11] = bookPixels[62][12] = bookPixels[62][359] = WB_AMBER;
    expected[62] = expected[63] = 3u | (1u << 29);
    memset(bookPixels[WB_H - 1], WB_WHITE, WB_W);
    expected[WB_H - 1] = all;
    bookIndexRows();
    assert(std::equal(expected, expected + WB_H, bookChanged));

    std::vector<uint32_t> full(pitch * h, 0x00bada55);
    bookCache = nullptr;
    bookBlit(full.data(), pitch, WB_W, WB_H, w == 960);
    bookCache = &workshopBook;
    std::fill(bookRow, bookRow + 960, 0xdeadbeef);
    for (int i = 0; i < 2; ++i) {
        // The second pass starts with the last row of the previous frame.
        std::vector<uint32_t> frame(pitch * h, 0x00bada55);
        bookBlit(frame.data(), pitch, WB_W, WB_H, w == 960);
        assert(frame == full);
    }
    bookCache = nullptr;
}

static void testCacheTransitions(int w, int h, const WorkshopRecipes *recipes = nullptr)
{
    int pitch = w == 720 ? 768 : 1024;
    if (!recipes) testRowGroups(w, h, pitch);
    int expanded = 0, wholeRows = 0;
    Entry row = {"Workshop Journal", doNothing, nullptr};
    Tab tabs[] = {{"Home", &row, 1, 0}, {"Mods", &row, 1, 0}, {"Controls", &row, 1, 0}};
    Menu root = {tabs, 3, 0};
    PanelView home = {&root, &workshopBook, "ZeroM", PANEL_HOME, ZEROM_BUILD_NUMBER, 7, false, false, false};
    auto clean = [=]() { return std::vector<uint32_t>(pitch * h, 0x00bada55); };
    auto frame = clean();
    auto homeFrame = clean(), meterFrame = clean();
    assert(panelRender(&home, homeFrame.data(), pitch, w, h));
    bookFlightMeter(meterFrame.data(), pitch, w, h, 1024 + 60);
    for (page = 0; page < workshopCount; ++page) {
        BookCursor cursor = page | (page % 2 ? BOOK_DETAIL : 0);
        if (recipes) cursor = recipeCursor(cursor, recipeSuggestion(recipes, workshopPages[page].marks, 0), 0, 0, -1);
        auto expected = clean();
        assert(bookRender(&workshopBook, recipes, cursor, 0, expected.data(), pitch, w, h));
        assert(bookChanged[0] == 0x3fffffffu);
        expanded += WB_W;
        wholeRows += WB_W;
        int matches = 0;
        for (int y = 1; y < WB_H; ++y) {
            uint32_t mask = 0;
            for (int x = 0; x < WB_W; ++x)
                if (bookPixels[y][x] != bookPixels[y - 1][x]) mask |= 1u << (x / 12);
            assert(bookChanged[y] == mask);
            matches += !mask;
            expanded += __builtin_popcount(mask) * 12;
            if (mask) wholeRows += WB_W;
        }
        assert(matches > 0);
        // Compare every pixel and pitch padding against full expansion.
        bookCache = nullptr;
        frame = clean();
        bookBlit(frame.data(), pitch, WB_W, WB_H, w == 960);
        assert(frame == expected);
        for (int pass = 0; pass < 2; ++pass) {
            frame = clean();
            assert(panelRender(&home, frame.data(), pitch, w, h));
            assert(frame == homeFrame);
            frame = clean();
            assert(bookRender(&workshopBook, recipes, cursor, 0, frame.data(), pitch, w, h));
            assert(frame == expected);
            frame = clean();
            bookFlightMeter(frame.data(), pitch, w, h, 1024 + 60);
            assert(frame == meterFrame);
            frame = clean();
            assert(bookRender(&workshopBook, recipes, cursor, 0, frame.data(), pitch, w, h));
            assert(frame == expected);
        }
    }
    assert(expanded < wholeRows);
    if (w == 720) printf("PASS  %s expanded %d / %d indexed pixels vs whole changed rows\n",
                         recipes ? "Recipes" : "Journal", expanded, wholeRows);
    page = 0;
}
