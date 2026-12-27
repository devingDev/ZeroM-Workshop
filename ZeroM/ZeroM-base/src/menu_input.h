// Resolve Select once per chord. Holding a shoulder across the release of
// Select must not turn a page or use the held item. A plain tap still reaches
// the game's host-options menu. All timing uses the monotonic clock in us.
#pragma once
#include <stdint.h>
#include <stdbool.h>

enum MenuShortcut { MENU_NONE, MENU_MODS, MENU_QUESTS, MENU_RECIPES, MENU_SPAWNS, MENU_EAT };
typedef struct MenuInput {
    uint64_t replayUntil, scrollAt, vanillaUntil, journalUntil, backUntil;
    uint32_t previous, swallow;
    bool usedCombo, startedInMenu;
} MenuInput;

typedef struct MenuSample {
    uint32_t pressed, hidden;
    enum MenuShortcut shortcut;
    bool replay, scroll;
} MenuSample;

static MenuSample menuSample(MenuInput *state, uint32_t raw, uint64_t now, bool active)
{
    MenuSample sample = {0, 0, MENU_NONE, false, false};
    // A poll can also contain older samples from before the release.
    sample.hidden = state->swallow;
    state->swallow &= raw;
    if (raw & SCE_CTRL_SELECT) {
        if (!(state->previous & SCE_CTRL_SELECT)) {
            state->usedCombo = false;
            state->startedInMenu = active;
            state->replayUntil = 0;
        }
        uint32_t keys = raw & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_TRIANGLE);
        if (!active) keys |= raw & (SCE_CTRL_DOWN | SCE_CTRL_UP);
        if (!state->usedCombo && keys) {
            state->usedCombo = true;
            if (keys & SCE_CTRL_LTRIGGER) sample.shortcut = MENU_MODS;
            else if (keys & SCE_CTRL_TRIANGLE) sample.shortcut = MENU_RECIPES;
            else if (keys & SCE_CTRL_RTRIGGER) sample.shortcut = active ? MENU_NONE : MENU_QUESTS;
            else sample.shortcut = keys & SCE_CTRL_UP ? MENU_EAT : MENU_SPAWNS;
        }
        state->swallow |= keys;
        sample.hidden |= SCE_CTRL_SELECT | SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | SCE_CTRL_TRIANGLE | SCE_CTRL_DOWN | SCE_CTRL_UP;
    } else {
        if ((state->previous & SCE_CTRL_SELECT) && !state->usedCombo && !state->startedInMenu && !active)
            state->replayUntil = now + 100000;
        sample.pressed = raw & ~state->previous & ~state->swallow;
        sample.replay = now < state->replayUntil;
    }
    // Only a fresh, unmodified vertical press can start scrolling. Time
    // from the observed poll so a hitch never causes a burst of moves.
    // Keep repeats separate from button edges, especially craft/confirm.
    if (active && (raw == SCE_CTRL_UP || raw == SCE_CTRL_DOWN)) {
        if (sample.pressed == raw) state->scrollAt = now + 360000;
        else if (state->scrollAt && now >= state->scrollAt) {
            state->scrollAt = now + 140000;
            sample.scroll = true;
        }
    } else if (state->scrollAt) state->scrollAt = 0;
    state->previous = raw;
    sample.hidden |= state->swallow;
    return sample;
}
