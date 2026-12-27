#pragma once
// Saved in the preferences, so the numbers stay.
enum CraftChoice { CRAFT_CLOSED, CRAFT_VANILLA, CRAFT_QUICK, CRAFT_JOURNAL, CRAFT_ITEMS };
// Three at a time, from left to right. Our crafting comes first, and in
// Creative the list of everything takes the place of the vanilla menu.
static inline int craftChoiceAt(int place, int free)
{
    static const unsigned char order[2][3] = {{CRAFT_QUICK,CRAFT_JOURNAL,CRAFT_VANILLA},{CRAFT_ITEMS,CRAFT_QUICK,CRAFT_JOURNAL}};
    return order[free != 0][place < 0 ? 0 : place > 2 ? 2 : place];
}
// Another tile, or with step 0 the nearest one that is there.
static inline int craftChoiceStep(int choice, int step, int free)
{
    int place = 0;
    for (int i = 0; i < 3; ++i) if (craftChoiceAt(i,free) == choice) place = i;
    return craftChoiceAt(place+step,free);
}
