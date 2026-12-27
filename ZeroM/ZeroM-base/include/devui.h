#pragma once
#include <stdint.h>
#include <string.h>

// The renderer is the only producer. The HUD and input hooks need just
// "gameplay visible and no native menus". Keep that answer in 12 words.
// Only dev commands need names, stack lengths and diagnostic vector words.
namespace devui {
enum { MAX_LAYERS = 12, MAX_SCENES = 6, RAW_WORDS = 12 };
enum { OTHER = 0, HUD = 1, MENU = 2, PAUSE = 3, FLAGS = 3 };   // PAUSE is a MENU too
enum { HUD_US = 150000, CHOOSER_US = 350000, REPORT_US = 1000000 };

struct Stack {
    void *const *items;
    int count;
};
struct Snapshot {
    const void *layer;  // display its address only. Never dereference this.
    int nScenes, nComps;
    const char *scenes[MAX_SCENES], *comps[MAX_SCENES];
    uint32_t raw[RAW_WORDS];
};

// The bottom two timer bits hold the visibility flags. A concurrent
// publisher may have sampled the clock just after the reader started.
static inline unsigned elapsed(unsigned now, unsigned stamp)
{
    unsigned age = (now & ~FLAGS) - (stamp & ~FLAGS);
    return age > UINT32_MAX - HUD_US ? 0 : age;
}

struct Layer {
    Snapshot value;
    const void *types[2*MAX_SCENES];
    unsigned flags, lock;

    // UI objects can be reused at the same address. Compare vtables, not
    // scene pointers. Class names live in the game for the entire process.
    template<class Type>
    bool matches(Stack list, int first, Type type) const
    {
        for (int i = 0; i < list.count; ++i)
            if (types[first+i] != type(list.items[i])) return false;
        return true;
    }

    template<class Type, class Name>
    void refresh(const void *layer, Stack scenes, Stack comps, Type type, Name name)
    {
        value.layer = layer;
        value.nScenes = scenes.count;
        value.nComps = comps.count;
        memcpy(value.raw,layer,sizeof value.raw);
        flags = scenes.count ? MENU : OTHER;
        for (int i = 0; i < scenes.count; ++i) {
            types[i] = type(scenes.items[i]);
            value.scenes[i] = name(types[i]);
            if (i == scenes.count-1 && !strcmp(value.scenes[i],"UIScene_PauseMenu")) flags = PAUSE;
        }
        for (int i = 0; i < comps.count; ++i) {
            types[MAX_SCENES+i] = type(comps.items[i]);
            value.comps[i] = name(types[MAX_SCENES+i]);
            if (!scenes.count && strstr(value.comps[i],"UIScene_HUD")) flags = HUD;
        }
    }

    // No lock or name lookups on ordinary frames. When the menu changes
    // during a diagnostic copy, the renderer skips the change for one
    // frame. Deny crafting until a complete snapshot is available again.
    template<class Type, class Name>
    void publish(unsigned &stamp, unsigned now, const void *layer, Stack scenes, Stack comps,
                 Type type, Name name)
    {
        unsigned time = now & ~FLAGS;
        if (value.layer == layer && value.nScenes == scenes.count && value.nComps == comps.count &&
            !memcmp(value.raw,layer,sizeof value.raw) &&
            matches(scenes,0,type) && matches(comps,MAX_SCENES,type)) {
            __atomic_store_n(&stamp,time | flags,__ATOMIC_RELAXED);
            return;
        }
        __atomic_store_n(&stamp,time | MENU,__ATOMIC_RELAXED);
        if (__atomic_exchange_n(&lock,1u,__ATOMIC_ACQUIRE)) return;
        refresh(layer,scenes,comps,type,name);
        __atomic_store_n(&stamp,time | flags,__ATOMIC_RELAXED);
        __atomic_store_n(&lock,0u,__ATOMIC_RELEASE);
    }
};

struct Layers {
    unsigned stamps[MAX_LAYERS], overflow;
    Layer slots[MAX_LAYERS];

    // More render layers than slots can be visited even in solo play.
    // Remember an empty layer only while there are unused slots. Otherwise
    // a long inventory visit can evict the dormant HUD for an empty layer
    // which keeps rendering and never gives its slot back.
    int select(const void *layer, unsigned now, bool active = true) const
    {
        for (int i=0; i<MAX_LAYERS; ++i)
            if (!slots[i].value.layer || slots[i].value.layer == layer) return i;
        if (!active) return -1;
        int oldest = -1, empty = -1;
        unsigned age = REPORT_US;
        for (int i=0; i<MAX_LAYERS; ++i) {
            unsigned gap = elapsed(now,__atomic_load_n(&stamps[i],__ATOMIC_RELAXED));
            if (gap > age) { oldest = i; age = gap; }
            const Snapshot &s = slots[i].value;
            if (!s.nScenes && !s.nComps) empty = i;
        }
        return oldest >= 0 ? oldest : empty;
    }

    template<class Type, class Name>
    void observe(unsigned now, const void *layer, Stack scenes, Stack comps, Type type, Name name)
    {
        if (!layer) return;
        int index = select(layer,now,scenes.count || comps.count);
        if (index >= 0) slots[index].publish(stamps[index],now,layer,scenes,comps,type,name);
        else if (scenes.count) __atomic_store_n(&overflow,(now & ~FLAGS) | MENU,__ATOMIC_RELAXED);
    }

    bool hud(unsigned now, unsigned lifetime = HUD_US, unsigned *frame = nullptr) const
    {
        unsigned extra = __atomic_load_n(&overflow,__ATOMIC_RELAXED);
        if (extra && elapsed(now,extra) <= lifetime) return false;
        unsigned latest = 0;
        for (int i=0; i<MAX_LAYERS; ++i) {
            unsigned stamp = __atomic_load_n(&stamps[i],__ATOMIC_RELAXED);
            if (!(stamp & FLAGS) || elapsed(now,stamp) > lifetime) continue;
            if (stamp & MENU) return false;
            if (!latest || elapsed(now,stamp) < elapsed(now,latest)) latest = stamp;
        }
        if (frame) *frame = latest;
        return latest != 0;
    }

    // A native menu reported just now. A silent HUD alone is no proof: every
    // layer falls silent while the game loads or saves.
    bool menu(unsigned now) const
    {
        unsigned extra = __atomic_load_n(&overflow,__ATOMIC_RELAXED);
        if (extra && elapsed(now,extra) <= HUD_US) return true;
        for (int i=0; i<MAX_LAYERS; ++i) {
            unsigned stamp = __atomic_load_n(&stamps[i],__ATOMIC_RELAXED);
            if ((stamp & MENU) && elapsed(now,stamp) <= HUD_US) return true;
        }
        return false;
    }

    // The pause menu itself, without a question or its options on top.
    bool paused(unsigned now) const
    {
        unsigned extra = __atomic_load_n(&overflow,__ATOMIC_RELAXED);
        if (extra && elapsed(now,extra) <= HUD_US) return false;
        bool found = false;
        for (int i=0; i<MAX_LAYERS; ++i) {
            unsigned stamp = __atomic_load_n(&stamps[i],__ATOMIC_RELAXED);
            if (!(stamp & MENU) || elapsed(now,stamp) > HUD_US) continue;
            if (found || (stamp & FLAGS) != PAUSE) return false;
            found = true;
        }
        return found;
    }

    // A button press on a native screen. Never wait for the renderer. If a
    // layer is being updated or a second menu is open, report nothing.
    int container(unsigned now)
    {
        int found = 0;
        for (int i=0; i<MAX_LAYERS; ++i) {
            unsigned stamp = __atomic_load_n(&stamps[i],__ATOMIC_RELAXED);
            if (!(stamp & MENU) || elapsed(now,stamp) > HUD_US) continue;
            Snapshot s;
            if (found || !read(i,s,stamp) || s.nScenes < 1) return 0;
            const char *top = s.scenes[s.nScenes-1];
            if (!strcmp(top,"UIScene_InventoryMenu")) found = 1;
            else if (!strncmp(top,"UIScene_ContainerMenu",21)) found = 2;
            else return 0;
        }
        return found;
    }

    // Dev thread only. Release the layer before formatting or comparing text.
    bool read(int i, Snapshot &copy, unsigned &stamp)
    {
        Layer &slot = slots[i];
        if (__atomic_exchange_n(&slot.lock,1u,__ATOMIC_ACQUIRE)) return false;
        copy = slot.value;
        stamp = __atomic_load_n(&stamps[i],__ATOMIC_RELAXED);
        __atomic_store_n(&slot.lock,0u,__ATOMIC_RELEASE);
        return true;
    }
};
} // namespace devui
