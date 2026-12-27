#pragma once
// What the loader's buttons and picture need from the hand features of the Extras mod. Service HAND_VIEW.
#include <stdint.h>
#define HAND_VIEW "extras.hand.v1"
enum HandNote { NOTE_NONE, NOTE_TOOL, NOTE_BOOTS, NOTE_LEGGINGS, NOTE_CHESTPLATE, NOTE_HELMET, NOTE_NOT_HUNGRY, NOTE_NO_FOOD };
typedef struct HandView {
    void (*pick)(int slot);         // take hotbar slot 0 to 8 into the hand
    void (*eat)(void);              // the best food in the bag
    void (*stow)(int chest);        // 1: into the open chest, 0: into the storage nearby
    const void *wheel;              // one byte, the switch of the item wheel
    uint32_t note;                  // counter << 24 | HandNote << 16 | hotbar slot << 12 | uses left
} HandView;
