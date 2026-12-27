#pragma once
#include "flight.h"
#include "machines.h"

namespace flight {

// A linked Ultimate Cube has one balance in the world's LevelData. A
// disconnected cube stores it in its block entity as usual. Neither the
// pilot nor the level owns a pointer into a remote or unloaded chunk.
struct Wireless {
    enum { LIMIT = 160 << 6, RATE = 4, SAVE_WIDTH = 6, VERSION = 1 };
    bool paired;
    int dim;
    BlockPos pos;
    int stored;   // whole kFE, same units as a normal cube

    bool at(int d, const BlockPos &p) const {
        return paired && dim == d && p.x == pos.x && p.y == pos.y && p.z == pos.z;
    }

    bool pair(int d, const BlockPos &p, int &local) {
        if (paired || d < -1 || d > 1 || unsigned(p.y) >= 256 || unsigned(local) > LIMIT)
            return false;
        *this = {true, d, p, local};
        local = 0;
        return true;
    }

    bool unpair(int d, const BlockPos &p, int &local) {
        if (!at(d,p)) return false;
        local = stored;
        *this = {};
        return true;
    }

    // Quote only. The caller must validate the actual held item and
    // commit both sides on the server thread before raising a change event.
    int available(int unit) const {
        if (!paired || !valid(unit) || stored <= 0 || stored > LIMIT) return 0;
        int amount = CAPACITY - unit;
        if (amount > RATE) amount = RATE;
        return amount < stored ? amount : stored;
    }

    // Settle the transfer and this tick's flight cost together. The
    // native slot may have changed since it was read. A mismatch moves
    // nothing in either direction.
    static bool settle(int &slot, int quoted, Wireless *source, int incoming, bool debit) {
        if (slot != quoted || !valid(quoted) || incoming < 0 ||
            (incoming && (!source || incoming != source->available(quoted)))) return false;
        int after = quoted + incoming - int(debit);
        if (!valid(after)) return false;
        if (incoming) source->stored -= incoming;
        slot = after;
        return true;
    }

    // Reserve -1 means no link, zero means an empty but connected cube.
    int reserve() const { return paired ? stored : -1; }

    void save(int (&payload)[SAVE_WIDTH]) const {
        payload[0] = VERSION;
        payload[1] = dim;
        payload[2] = pos.x;
        payload[3] = pos.y;
        payload[4] = pos.z;
        payload[5] = stored;
    }
    void load(const int *payload, unsigned count) {
        *this = {};
        if (!payload || count != SAVE_WIDTH || payload[0] != VERSION) return;
        int energy = payload[5];
        pair(payload[1], {payload[2],payload[3],payload[4]}, energy);
    }
};

} // namespace flight
