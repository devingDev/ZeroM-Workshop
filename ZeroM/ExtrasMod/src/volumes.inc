// Volume bars for every kind of sound. The game asks one place how loud each playing sound is, for every frame:
// SoundEngine::UpdateSound (engine, info, bool *is3D, state, float *x, *y, *z, *volume). info: event at +0x14, null for music.
// Its answer is made smaller by the bar the sound's event belongs to, so a moved bar is heard at once.
#include "sound_groups.h"
#include "../../common/include/panel_pictures.h"
#include "../../common/include/page_pictures.h"
namespace volumes {
static const uint32_t UPDATE_SOUND = 0x814CEECC, PLAY_UI = 0x814CEBC0;
static void *updateRef;
static SoundLevels *shared() { return &levels; }

// event object -> group, filled once from the game's own pointers
enum { SLOTS = 2048 };
static struct { void *event; uint8_t group; } known[SLOTS];
static uint8_t ready;       // 0 empty, 1 being filled, 2 done
static unsigned slotOf(void *event) { return (unsigned(uintptr_t(event)) * 2654435761u) >> 21; }
static void learn()
{
    int found = 0;
    for (int i = 0; i < SOUND_EVENTS; ++i) {
        void *event = *static_cast<void **>(gameAt(SOUND_EVENT_FIRST + 4 * i));
        if (!event) continue;
        unsigned at = slotOf(event);
        while (known[at].event && known[at].event != event) at = (at + 1) % SLOTS;
        if (known[at].event) continue;
        known[at].event = event;
        known[at].group = SOUND_EVENT_GROUP[i >> 1] >> (i & 1 ? 4 : 0) & 15;
        ++found;
    }
    LOG("volumes: %d of %d sounds known",found,int(SOUND_EVENTS));
}
static int groupOf(void *event)
{
    if (__atomic_load_n(&ready,__ATOMIC_ACQUIRE) != 2) {
        uint8_t none = 0;
        if (!*static_cast<void **>(gameAt(SOUND_EVENT_FIRST)) || !__atomic_compare_exchange_n(&ready,&none,1,false,__ATOMIC_ACQ_REL,__ATOMIC_RELAXED))
            return SOUND_OTHER;
        learn();
        __atomic_store_n(&ready,2,__ATOMIC_RELEASE);
    }
    for (unsigned at = slotOf(event); known[at].event; at = (at + 1) % SLOTS) if (known[at].event == event) return known[at].group;
    return SOUND_OTHER;
}
static void update(void *engine, void *info, bool *is3D, int state, float *x, float *y, float *z, float *volume)
{
    ZEROM_NEXT(update,updateRef,engine,info,is3D,state,x,y,z,volume);
    if (levels.engine != engine) __atomic_store_n(&levels.engine,engine,__ATOMIC_RELEASE);
    void *event = info ? *reinterpret_cast<void **>(static_cast<char *>(info) + 0x14) : nullptr;
    if (!event) return;
    const int group = groupOf(event);
    if (group >= SOUND_GROUPS) return;
    const int bar = __atomic_load_n(&levels.bar[group],__ATOMIC_RELAXED);
    const float before = *volume;
    *volume *= soundStrength(bar);
    static int16_t said[SOUND_GROUPS];          // bar + 1: one line in the log for each new position of a bar
    if (said[group] != bar + 1) {
        said[group] = int16_t(bar + 1);
        LOG("volumes: sound group %d at bar %d, %d -> %d per mille",group,bar,int(before * 1000),int(*volume * 1000));
    }
}

// ---- the page: nine rows to look at, then for each row one entry that turns it down and one that turns it up ----
static const char *const NAMES[SOUND_GROUPS] = {"Villagers","Animals","Monsters","You","Footsteps","Blocks","Machines","Weather","Nature"};
static char rows[SOUND_GROUPS][24];
static Entry entries[3 * SOUND_GROUPS];
static Tab page;
static uint8_t before[SOUND_GROUPS];        // what Cross brings back

static void label(int i)
{
    char mark[8];
    pagePicture(mark,PICTURE_SOUNDS + i,0,levels.bar[i] == 0);
    sceClibSnprintf(rows[i],sizeof rows[i],"%s%s\t%d",mark,NAMES[i],levels.bar[i]);
}
static void set(int i, int bar)
{
    if (bar < 0 || bar > SOUND_FULL || bar == levels.bar[i]) return;
    __atomic_store_n(&levels.bar[i],uint8_t(bar),__ATOMIC_RELAXED);
    label(i);
    saveSettings();
    if (!bar) return;
    if (i == SOUND_MACHINES) { __atomic_add_fetch(&levels.sample,1,__ATOMIC_RELEASE); return; }
    // One sound of its kind, through the bar that was just moved.
    void *event = SOUND_SAMPLE[i] ? *static_cast<void **>(gameAt(SOUND_SAMPLE[i])) : nullptr;
    if (levels.engine && event)
        reinterpret_cast<void (*)(void *, void *, float, float)>(zm->gameTextBase + (PLAY_UI - 0x81000000u) + 1)(levels.engine,event,1.0f,1.0f);
}
static void act(void *arg)      // 0 to 8 off and on, then down, then up
{
    const int k = int(intptr_t(arg)), i = k % SOUND_GROUPS, bar = levels.bar[i];
    if (k >= 2 * SOUND_GROUPS) set(i,bar + 1);
    else if (k >= SOUND_GROUPS) set(i,bar - 1);
    else if (bar) { before[i] = uint8_t(bar); set(i,0); }
    else set(i,before[i] ? before[i] : int(SOUND_FULL));
}
static void press(void *arg) { if (zm) zm->runOnMainThread(act,arg); }
static void open(void *)
{
    if (void (*show)() = zm && zm->getService ? reinterpret_cast<void (*)()>(zm->getService("zerom.volumes.v1")) : nullptr) show();
}
static void fillPage()
{
    for (int k = 0; k < 3 * SOUND_GROUPS; ++k) {
        if (k < SOUND_GROUPS) label(k);
        entries[k].name = rows[k % SOUND_GROUPS];
        entries[k].func = press;
        entries[k].funcArg = reinterpret_cast<void *>(intptr_t(k));
    }
    page.name = (char *)"Sound volumes";
    page.entries = entries;
    page.entry_count = 3 * SOUND_GROUPS;
    page.current_selected_entry = 0;
}
static bool install()
{
    updateRef = zm->hookGameFunction(UPDATE_SOUND,reinterpret_cast<const void *>(update));
    return updateRef && zm->apiVersion >= 9 && zm->registerService && zm->registerService(SOUND_LEVELS,shared()) == 0 &&
           zm->registerService("extras.volumePage.v1",&page) == 0;
}
} // namespace volumes
