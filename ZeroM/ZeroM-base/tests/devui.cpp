// Replay the common HUD, menu and diagnostic read patterns on the host.
// Class tags represent the game's immutable UI vtables.
#include "../include/devui.h"
#include <cassert>
#include <cstdio>
#include <atomic>
#include <thread>

using namespace devui;
using Words = uint32_t[RAW_WORDS];
static const char hud[]="UIScene_HUD", menu[]="UIScene_FurnaceMenu", tip[]="UIComponent_Tooltips";
static const char dialog[]="UIScene_MessageBox", title[]="UIScene_MainMenu";
struct Object { const char *type; };
static int lookups;
static const void *typeOf(void *obj) { return obj ? static_cast<Object *>(obj)->type : nullptr; }
static const char *nameOf(const void *type) { ++lookups; return type ? static_cast<const char *>(type) : "null"; }
static void put(Layers &view, unsigned t, const void *raw, Stack scenes, Stack components)
{
    view.observe(t,raw,scenes,components,typeOf,nameOf);
}

static void gameplay()
{
    Layers view = {};
    Words cells[MAX_LAYERS+1] = {};
    Object hudScene{hud}, tooltip{tip}, native{menu}, question{dialog};
    void *components[] = {&tooltip,&hudScene}, *scenes[] = {&native,&question};
    unsigned t=UINT32_MAX-100000;
    assert(!view.hud(t));
    lookups=0;
    for (int frame=0; frame<100000; ++frame,t+=33000) {
        put(view,t,cells[0],{}, {components,2});
        put(view,t,cells[1],{}, {components,1});
        put(view,t,cells[2],{}, {components,1});
        put(view,t,cells[3],{}, {components,1});
        assert(view.hud(t) && view.hud(t+HUD_US) && !view.hud(t+HUD_US+4) && !view.menu(t) && !view.menu(t+HUD_US+4));
    }
    assert(lookups==5);
    unsigned reported = 0, later = 0;
    assert(!view.hud(t+200000) && view.hud(t+200000,CHOOSER_US,&reported) && reported);
    assert(view.hud(t+210000,CHOOSER_US,&later) && later == reported);
    put(view,t-4000,cells[0],{}, {components,2});
    assert(view.hud(t+220000,CHOOSER_US,&later) && later && later != reported);
    assert(!view.hud(t+CHOOSER_US,CHOOSER_US));
    printf("PASS  100000 stable HUD frames, 500000 -> %d UI class name lookups, timer wrap and expiry\n",lookups);
    put(view,t,cells[4],{scenes,1},{});
    assert(!view.hud(t) && view.menu(t) && view.menu(t+HUD_US) && !view.menu(t+HUD_US+4));
    assert(!view.hud(t+200000,CHOOSER_US));
    puts("PASS  slow frame can show the Square chooser, never over a native menu");
    put(view,t,cells[4],{scenes,2},{});
    assert(!view.hud(t));
    Snapshot snapshot;
    unsigned stamp;
    assert(view.read(4,snapshot,stamp) && snapshot.nScenes==2 && snapshot.scenes[1]==dialog);
    put(view,t,cells[4],{},{});
    assert(view.hud(t));
    hudScene.type=tip; // same object, different vtable, vector and counts unchanged
    put(view,t,cells[0],{}, {components,2});
    assert(!view.hud(t));
    hudScene.type=hud;
    put(view,t,cells[0],{}, {components,2});
    assert(view.hud(t));
    cells[0][9]=0x1234;
    put(view,t,cells[0],{}, {components,2});
    assert(view.read(0,snapshot,stamp) && snapshot.raw[9]==0x1234);
    for (int i=5; i<MAX_LAYERS; ++i) put(view,t,cells[i],{},{});
    put(view,t,cells[MAX_LAYERS],{scenes,1},{});
    assert(!view.hud(t) && view.menu(t));
    t += REPORT_US+4;
    put(view,t,cells[0],{}, {components,2});
    assert(view.hud(t));
    put(view,t,cells[MAX_LAYERS],{scenes,2},{});
    assert(!view.hud(t));
    int index=view.select(cells[MAX_LAYERS],t);
    assert(index>0 && view.read(index,snapshot,stamp) && snapshot.layer==cells[MAX_LAYERS]);
    put(view,t,cells[MAX_LAYERS],{},{});
    assert(view.hud(t));
    view.slots[0].lock=1; // a dev command is copying the HUD when the menu opens
    put(view,t,cells[0],{scenes,1},{});
    assert(!view.hud(t) && !view.read(0,snapshot,stamp));
    view.slots[0].lock=0;
    put(view,t,cells[0],{scenes,1},{});
    assert(!view.hud(t) && view.read(0,snapshot,stamp) && snapshot.scenes[0]==menu);
    put(view,t,cells[0],{}, {components,2});
    assert(view.hud(t));
    puts("PASS  Menus, dialog, vtable replacement, raw words, recreated layers, overlap with dev reads");
}

// On the Vita the HUD layer stops rendering while the furnace owns the
// inventory. More empty UILayers can still arrive each frame. A long menu
// visit must never let those empty callbacks permanently displace the HUD.
static void closeNativeScreen()
{
    Layers view = {};
    Words cells[MAX_LAYERS+5] = {};
    Object hudScene{hud}, tooltip{tip}, native{menu};
    void *components[] = {&tooltip,&hudScene}, *scenes[] = {&native};
    unsigned now = 800;
    for (int i=0; i<MAX_LAYERS; ++i)
        put(view,now,cells[i],{},i == 5 ? Stack{components+1,1} : Stack{});
    assert(view.hud(now));
    for (int cycle=0; cycle<100; ++cycle) {
        for (int frame=0; frame<100; ++frame) {
            now += 33000;
            for (int i=0; i<MAX_LAYERS+5; ++i) {
                if (i == 5) continue;
                put(view,now,cells[i],i == 6 ? Stack{scenes,1} : Stack{}, {});
            }
            assert(!view.hud(now));
        }
        now += 33000;
        put(view,now,cells[6],{},{});
        put(view,now,cells[5],{},{components+1,1});
        assert(view.hud(now));
    }
    puts("PASS  100 long furnace visits, 17 UI layers, gameplay visible on every return");
}

static void retirement()
{
    Layers view = {};
    Object scene{title};
    void *stack[] = {&scene};
    auto *memory = new uint32_t[RAW_WORDS];
    for (int i=0; i<RAW_WORDS; ++i) memory[i]=123+i;
    put(view,100,memory,{stack,1},{});
    delete[] memory;
    Snapshot copy;
    unsigned stamp;
    assert(view.read(0,copy,stamp) && copy.nScenes==1 && copy.scenes[0]==title);
    for (int i=0; i<RAW_WORDS; ++i) assert(copy.raw[i]==unsigned(123+i));
    puts("PASS  All 12 diagnostic words available after the original UI layer was freed");
}

static void stress()
{
    Layers view = {};
    Words cells = {};
    Object a{hud}, b{menu}, c{dialog};
    void *components[] = {&a}, *scenes[] = {&b,&c};
    put(view,0,cells,{}, {components,1});
    std::atomic<bool> go{false};
    constexpr int rounds = 200000;
    std::thread reader([&] {
        Snapshot copy;
        unsigned stamp;
        go=true;
        for (int i=0; i<rounds; ++i) {
            while (!view.read(0,copy,stamp)) std::this_thread::yield();
            assert(copy.layer==cells);
            for (unsigned word : copy.raw) assert(word==copy.raw[0]);
            if (copy.raw[0]&1)
                assert(copy.nScenes==2 && copy.scenes[0]==menu && copy.scenes[1]==dialog && !copy.nComps);
            else
                assert(copy.nScenes==0 && copy.nComps==1 && copy.comps[0]==hud);
            (void)view.hud(stamp);
        }
    });
    while (!go) std::this_thread::yield();
    for (int i=1; i<=rounds; ++i) {
        for (auto &word : cells) word=i;
        if (i&1) put(view,i*33000u,cells,{scenes,2},{});
        else put(view,i*33000u,cells,{}, {components,1});
        if (i&1) assert(!view.hud(i*33000u));
    }
    reader.join();
    puts("PASS  200000 concurrent UI reads and menu changes, coherent names, counts and diagnostics");
}

static void containers()
{
    static Layers view;
    static unsigned words[2][RAW_WORDS];
    const char *top = "UIScene_InventoryMenu", *second = nullptr;
    unsigned t = 4000;
    auto type = [](void *p) { return static_cast<const void *>(p); };
    auto name = [](const void *p) { return static_cast<const char *>(p); };
    auto show = [&](const char *a, const char *b) {
        memset(static_cast<void *>(&view),0,sizeof view);
        void *first[] = {const_cast<char *>("UIScene_PauseMenu"),const_cast<char *>(a)}, *other[] = {const_cast<char *>(b)};
        view.observe(t,words[0],{first,2},{nullptr,0},type,name);
        if (b) view.observe(t,words[1],{other,1},{nullptr,0},type,name);
        return view.container(t);
    };
    assert(show(top,second) == 1);
    assert(show("UIScene_ContainerMenu",nullptr) == 2 && show("UIScene_ContainerMenuLarge",nullptr) == 2);
    assert(!show("UIScene_HorseInventoryMenu",nullptr) && !show("UIScene_CreativeMenu",nullptr));
    assert(!show("UIScene_FurnaceMenu",nullptr) && !show(top,"UIScene_MessageBox"));
    assert(show(top,nullptr) == 1 && !view.container(t+HUD_US+8));
    view.slots[0].lock = 1;
    assert(!view.container(t));
    puts("PASS  bag and chest screens, dialogs on top, other menus, stale and busy layers");
}

// Our two buttons belong to the bare pause menu only.
static void pauseMenu()
{
    Layers view = {};
    Words cells[3] = {};
    Object hudScene{hud}, pause{"UIScene_PauseMenu"}, options{"UIScene_HelpAndOptionsMenu"}, question{dialog};
    void *components[] = {&hudScene}, *stack[] = {&pause,&options}, *over[] = {&question};
    unsigned t = 5000000;
    put(view,t,cells[0],{}, {components,1});
    assert(view.hud(t) && !view.paused(t));
    put(view,t,cells[1],{stack,1},{});
    assert(view.paused(t) && view.menu(t) && !view.hud(t) && view.paused(t+HUD_US) && !view.paused(t+HUD_US+4));
    put(view,t,cells[1],{stack,2},{});
    assert(!view.paused(t) && view.menu(t));
    put(view,t,cells[1],{stack,1},{});
    put(view,t,cells[2],{over,1},{});
    assert(!view.paused(t) && view.menu(t));
    put(view,t,cells[2],{},{});
    assert(view.paused(t) && !view.container(t));
    put(view,t,cells[1],{},{});
    assert(!view.paused(t) && view.hud(t));
    puts("PASS  Pause menu alone, under its options, under a question, closed");
}

int main()
{
    containers();
    gameplay();
    pauseMenu();
    closeNativeScreen();
    retirement();
    stress();
}
