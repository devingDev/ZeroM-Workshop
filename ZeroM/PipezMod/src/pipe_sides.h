#pragma once
// What the page of a pipe shows for each side. No game calls, so the PC test runs all of it.
#include "../../common/include/reactor_shell.h"
// The picture of a block next to the pipe. A chest stands for every container without its own.
static int pictureItem(int code, bool container, int *aux)
{
    int id = code >> 4;
    *aux = code & 15;
    if (coke::part(code) || coke::facing(code)) { *aux = 1; return ZM_BLOCK_WORKSHOP + 0x300; }       // its picture, see workshopLocalIcon
    if (foundry::part(code)) { *aux = foundry::HEART & 15; return ZM_BLOCK_WORKSHOP + 0x300; }
    if (fission::part(code)) { *aux = fission::CORE & 15; return ZM_BLOCK_INDUSTRY + 0x300; }
    if (id > 255 || id == ZM_BLOCK_PIPEZ) {
        return id == ZM_BLOCK_PIPEZ ? id : id + 0x300;
    }
    *aux = 0;
    if (id == 2) return 3;                                            // grass: its dirt, the green is a tint
    return id == 62 ? 61 : id == 23 ? 158 : id == 61 || id == 158 || id == 154 ? id : container ? 54 : id;
}
// The word the loader places the side by, seen from the player: Front is the way they look.
static const char *sideWord(int d, int facing)
{
    static const signed char turn[] = {0,0,2,0,1,3};      // north, south, west, east as the numbers of `facing`
    static const char *const words[] = {"Front","Right","Behind","Left"};
    return d == 0 ? "Below" : d == 1 ? "Above" : words[(turn[d]-facing)&3];
}
