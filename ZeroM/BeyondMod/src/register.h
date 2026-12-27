#pragma once
// Names and pictures for the loader. No game calls, so the PC checks run it as it is.
#include "things.h"
namespace beyond {
static inline void wideText(char16_t *out, int room, const char *a, const char *b = "")
{
    int n = 0;
    const char *parts[2] = {a,b};
    for (int k = 0; k < 2; ++k) for (const char *t = parts[k]; *t && n < room - 1; ++t) out[n++] = char16_t((unsigned char)*t);
    out[n] = 0;
}
template<class Loader, class Icon> static void registerAll(Loader *z, Icon icon)
{
    char16_t text[160];
    auto name = [&](uint32_t id, const char *a) { wideText(text,160,a); z->registerString(id,reinterpret_cast<const uint16_t *>(text)); };
    for (int i = 0; i < KINDS; ++i) { name(blockNameId(i),KIND_NAMES[i]); name(blockNameId(i) + 1,KIND_TEXTS[i]); }
    for (int i = 0; i < TALL_KINDS; ++i) { name(blockNameId(16 + i),i < ROCKET_FOOT ? "Red Door" : i < GIFT ? "Rocket" : i == GIFT ? "Gift" : i == CRATE ? "Supply Crate" : i == VAULT ? "Star Vault" : i == ALTAR ? "Warden Altar" : "Big Torch"); name(blockNameId(16 + i) + 1,i == TORCH ? "No monsters appear within 4 chunks of it. Bright, too" : "From far away"); }
    for (int id = CHEESE_SLICE; id < ITEM_END; ++id) { name(itemNameId(id),ITEMS[id - CHEESE_SLICE].name); name(itemNameId(id) + 1,ITEMS[id - CHEESE_SLICE].text); }
    name(WARDEN_NAME,"Mars Warden");
    for (int i = 0; i < P_FLIGHT_HOME; ++i) {
        wideText(text,160,"zerom_b_",PICTURE_NAMES[i]);
        icon(reinterpret_cast<const uint16_t *>(text),ART[i],i < BLOCK_PICTURES ? 0 : 1);
    }
}
} // namespace beyond
