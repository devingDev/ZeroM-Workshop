// Pure controller dispatch. The Vita poll hook and host tests both call
// this once per sample group. Keep timing, system calls and injection outside.
static void doNavigation(uint32_t pressed)
{
    if (!pressed || navigateWorkshop(pressed, false)) return;
    if (pressed & btnAbort) {
        if (directPanel()) {
            menu_go_back();
            activeMenu = false;
        } else if (GetActiveMenu() != GetMenuPointer()) {
            menu_go_back();
        } else activeMenu = false;
    } else if (pressed & SCE_CTRL_LTRIGGER) change_current_tab(-1);
    else if (pressed & SCE_CTRL_RTRIGGER) change_current_tab(1);
    else if (pressed & SCE_CTRL_UP) change_current_entry(-1);
    else if (pressed & SCE_CTRL_DOWN) change_current_entry(1);
    else if (pressed & SCE_CTRL_LEFT) change_current_column(-1);
    else if (pressed & SCE_CTRL_RIGHT) change_current_column(1);
    else if (pressed & btnConfirm) execute_entry();
}

// R is free on the bag and chest screens. In the world it stays "mine".
static void sortOpenScreen(void)
{
    if (devstate_hud()) return;
    int screen = devstate_container();
    void (*sort)(int) = screen ? (void (*)(int))getService("extras.sort.v1") : NULL;
    if (sort) sort(screen == 2);
}

// L is free there as well: put away.
static void stowOpenScreen(void)
{
    if (devstate_hud()) return;
    int screen = devstate_container();
    const HandView *hand = screen ? (const HandView *)getService(HAND_VIEW) : NULL;
    if (hand) hand->stow(screen == 2);
}

// Marks where monsters can appear. Only in the world, it means nothing on a screen.
static void toggleSpawnCheck(uint64_t now)
{
    int (*flip)(void) = devstate_hud() ? (int (*)(void))getService("extras.spawns.v1") : NULL;
    if (!flip) return;
    hudAnswer = flip() ? "Spawn check on" : "Spawn check off";
    hudAnswerUntil = now + 2000000;
}

// A tap on Back acts at once. Keep holding and the whole menu closes.
static bool heldBack(uint32_t raw, uint32_t pressed, uint64_t now)
{
    static uint64_t since;
    if (pressed & btnAbort) since = now;
    else if (raw != btnAbort) since = 0;
    else if (since && now - since >= 400000) {
        since = 0;
        return true;
    }
    return false;
}

// The pause menu has our two at its sides: D-pad left and right. The game
// itself uses only up and down there. The menu opens over the pause and comes
// back to it. The journal needs a running world for its crafts, so the game
// gets a Back first and the journal opens as soon as the HUD is there.
static void openFromPause(uint32_t key, uint64_t now)
{
    input.swallow |= key;
    if (key == SCE_CTRL_RIGHT) activeMenu = true;
    else if (key == SCE_CTRL_LEFT && getService("workshop.journal.v1")) {
        input.journalUntil = now + 1500000;
        input.backUntil = now + 100000;
    }
}

static void applyInput(SceCtrlData *pads, int count, uint64_t now)
{
    uint32_t raw = pads[count - 1].buttons;
    bool wasOpen = activeMenu;
    pollWorkshop();
    MenuSample sample = menuSample(&input, raw, now, wasOpen);
    if (sample.shortcut == MENU_MODS) {
        if (wasOpen) menuHidePanel();
        activeMenu = !wasOpen;
    } else if (sample.shortcut == MENU_RECIPES) {
        browseWorkshop();
    } else if (sample.shortcut == MENU_QUESTS) {
        openJournal();
    } else if (sample.shortcut == MENU_SPAWNS) {
        toggleSpawnCheck(now);
    } else if (sample.shortcut == MENU_EAT) {
        const HandView *hand = devstate_hud() ? (const HandView *)getService(HAND_VIEW) : NULL;
        if (hand) hand->eat();
    } else if (wasOpen && heldBack(raw, sample.pressed, now)) {
        menuLeave();
    } else if (wasOpen) {
        if (craftChoiceActive()) {
            if (navigateCraftChoice(sample.pressed, now)) input.vanillaUntil = now + 100000;
        } else if (sample.scroll) navigateWorkshop(raw, true);
        else doNavigation(sample.pressed);
    } else if ((sample.pressed & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT)) && !input.journalUntil && devstate_paused()) {
        const uint32_t key = sample.pressed & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT);
        sample.hidden |= key;
        openFromPause(key, now);
    } else if ((sample.pressed & SCE_CTRL_SQUARE) && !sample.replay && !input.vanillaUntil) {
        // At a machine that waits for this craft, Square does the next step.
        if (devstate_hud() && menuLoad()) {
            input.swallow |= SCE_CTRL_SQUARE;
            sample.hidden |= SCE_CTRL_SQUARE;
        } else openCraftChoice();
    } else if (sample.pressed == SCE_CTRL_RTRIGGER && raw == SCE_CTRL_RTRIGGER) {
        sortOpenScreen();
    } else if (sample.pressed == SCE_CTRL_LTRIGGER && raw == SCE_CTRL_LTRIGGER) {
        stowOpenScreen();
    }

    // The wheel takes the right stick and the D-pad. Walking goes on.
    const HandView *hand = !wasOpen && !activeMenu && (wheel.open || (raw & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT)))
                           ? (const HandView *)getService(HAND_VIEW) : NULL;
    int slot = wheelStep(&wheel, raw, sample.pressed, pads[count - 1].rx, pads[count - 1].ry, now,
                         hand && *(const uint8_t *)hand->wheel, devstate_hud());
    if (slot >= 0) hand->pick(slot);
    if (wheel.open) {
        input.swallow |= SCE_CTRL_LEFT | SCE_CTRL_RIGHT;
        sample.hidden |= SCE_CTRL_LEFT | SCE_CTRL_RIGHT;
    }

    // Let Minecraft open its own crafting screen. The short Square pulse
    // bypasses our edge detector and stops on the first non-HUD sample.
    bool vanilla = false;
    if (input.vanillaUntil) {
        if (activeMenu || now >= input.vanillaUntil || !devstate_hud()) input.vanillaUntil = 0;
        else vanilla = true;
    }

    bool waiting = false, back = false;
    if (input.journalUntil) {
        if (!activeMenu && devstate_hud()) openJournal();
        if (activeMenu || now >= input.journalUntil) input.journalUntil = 0;
        else {
            waiting = true;
            back = now < input.backUntil && devstate_paused();
        }
    }

    // Keep a closing Circle from dropping an item, or a closing Cross from
    // counting as a jump. Silence every sample of a multi-sample poll.
    if (wasOpen && !activeMenu) input.swallow |= raw;
    for (int i = 0; i < count; ++i) {
        SceCtrlData *pad = &pads[i];
        if (wasOpen || activeMenu || vanilla || waiting) {
            pad->buttons = vanilla ? SCE_CTRL_SQUARE : back ? btnAbort : 0;
            pad->lx = pad->ly = pad->rx = pad->ry = 127;
        } else {
            pad->buttons &= ~sample.hidden;
            if (wheel.open) pad->rx = pad->ry = 127;
            if (sample.replay) pad->buttons |= SCE_CTRL_SELECT;
        }
    }
    current_pad = pads[count - 1];
}
