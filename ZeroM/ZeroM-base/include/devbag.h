#pragma once

// Compact enough for before/after snapshots in one dev script. Only the
// native server thread reads the inventory. Do not include NBT contents.
namespace devbag {
struct Item { int id, count, aux; bool tagged; };

template<class Read>
static bool format(char *out, int cap, int size, Read read)
{
    if (!out || cap < 1) return false;
    *out = 0;
    if (size < 36) return false;
    int used = sceClibSnprintf(out, cap, "bag:");
    if (used <= 0 || used >= cap) return false;
    for (int slot=0; slot<size && slot<40; ++slot) {
        Item item = read(slot);
        if (item.count <= 0) continue;
        int n = sceClibSnprintf(out+used, cap-used, " %d=%dx%d:%d%s",
                                slot,item.id,item.count,item.aux,item.tagged ? "*" : "");
        if (n <= 0 || n >= cap-used) {
            *out = 0; // never present partial counts as a complete inventory
            return false;
        }
        used += n;
    }
    return true;
}
}
