static Entry entries[NUM_FEATURES + 3];      // the last one opens the volume bars
static Tab tabs[1];

static void updateLabel(int i)
{
    sceClibSnprintf(FEATURES[i].label,sizeof FEATURES[i].label,"%s: %s",
                    FEATURES[i].name,featureEnabled(i) ? "ON" : "OFF");
}

static void publishFeature(int i)
{
    updateLabel(i);
    saveSettings();
    LOG("%s",FEATURES[i].label);
}

#include "always_day.inc"

static void toggleOnMain(void *arg)
{
    int i = (int)(intptr_t)arg;
    setFeature(i,!featureEnabled(i));
    publishFeature(i);
}

static void toggle(void *arg)
{
    // Both the controller and modcall may invoke an entry. Serialize their
    // file writes with the server's Set night notification.
    if (!zm || zm->runOnMainThread(toggleOnMain,arg) != 0)
        LOG("Could not queue Extras toggle");
}

static void fillMenu()
{
    tabs[0].name = (char *)"Extras";
    tabs[0].entries = entries;
    tabs[0].entry_count = NUM_FEATURES + 3;
    tabs[0].current_selected_entry = F_SPRINT;      // Set day, the first picture on the board
    // Preserve modcall 0/1 notices, 2/3 day/night, 4/5 sprint/jump and 6 trees.
    for (int i=0; i<NUM_FEATURES; ++i) {
        updateLabel(i);
        Entry &entry = entries[i < F_SPRINT ? i : i + 2];
        entry.name = FEATURES[i].label;
        entry.func = toggle;
        entry.funcArg = (void *)(intptr_t)i;
    }
    entries[NUM_FEATURES + 2].name = (char *)"Sound volumes";
    entries[NUM_FEATURES + 2].func = volumes::open;
    volumes::fillPage();
    for (int i=0; i<2; ++i) {
        Entry &entry = entries[F_SPRINT + i];
        entry.name = (char *)(i ? "Set night  (midnight)" : "Set day  (noon)");
        entry.func = alwaysDay::requestTime;
        entry.funcArg = (void *)(intptr_t)i;
    }
}
