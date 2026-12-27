// Offer a copy through the native hopper rules. Callers retain the original
// and account for only the accepted portion. An allocation failure moves zero.
// A furnace takes ingredients from above and fuel from the side. For Mekanism's machines that only means a pipe that
// does nothing and does not say why, so there the slot that takes the item decides.
static int machineFace(void *dst, SharedPtr &stack, int face)
{
    if (!nameHas(rttiName(dst),"Furnace")) return face;
    void *be = static_cast<char *>(dst) + (*static_cast<int **>(dst))[-2];
    void *level = field<void *>(be,BE_LEVEL);
    const int id = level ? blockIdAt(level,field<int>(be,BE_POS),field<int>(be,BE_POS + 4),field<int>(be,BE_POS + 8)) : -1;
    if (id < 281 || id > 283) return face;
    auto takes = gameFn<bool (*)(void *, int, SharedPtr *)>(FN_FURNACE_CAN_PLACE);       // through Mekanism's hook
    enum { ABOVE = 1, BESIDE = 2 };
    if (face == ABOVE) return !takes(be,0,&stack) && takes(be,1,&stack) ? BESIDE : face;
    return !takes(be,1,&stack) && takes(be,0,&stack) ? ABOVE : face;
}
static int offerStack(void *src, void *dst, void *sample, int count, int face)
{
    SharedPtr part = {}, rest = {};
    gameFn<void (*)(SharedPtr *, void *)>(FN_ITEMINSTANCE_COPY)(&part, sample);
    int accepted = 0;
    if (part.ptr) {
        field<int>(part.ptr, II_COUNT) = count;
        face = machineFace(dst,part,face);
        gameFn<void (*)(SharedPtr *, void *, void *, SharedPtr *, void *)>(FN_HOPPER_ADD_ITEM)(
            &rest, src, dst, &part, direction(face));
        int remaining = isEmptyStack(rest) ? 0 : field<int>(rest.ptr, II_COUNT);
        if (remaining < count)
            accepted = count - remaining;
    }
    release(rest);
    release(part);
    return accepted;
}

struct Samples {
    void *item[9];
    int aux[9];
    int count;
    bool matches(void *stack) const {
        for (int i = 0; i < count; ++i)
            if (field<void *>(stack, II_ITEM) == item[i] && field<int>(stack, 0x1C) == aux[i])
                return true;
        return false;
    }
};

// What a target could still take, read once per call: nothing moves until an offer is accepted. The native
// insert needs an empty slot or an unfinished stack of the item, and costs about 370 us for a full chest.
struct TargetRoom {
    static const int KINDS = 6;
    bool read, none, any;       // none: no container here. any: a free slot, or more kinds than we list
    uint8_t n;
    void *partial[KINDS];

    void look(void *c)
    {
        read = true;
        const int size = (int)vslot<unsigned (*)(void *)>(c, C_GET_SIZE)(c);
        for (int i = 0; i < size && !any; ++i) {
            SharedPtr it = {nullptr, nullptr, {0, 0}};
            vslot<void (*)(SharedPtr *, void *, unsigned)>(c, C_GET_ITEM)(&it, c, (unsigned)i);
            if (isEmptyStack(it)) {
                any = true;
            } else if (field<int>(it.ptr, II_COUNT) < 64) {
                void *item = field<void *>(it.ptr, II_ITEM);
                int k = 0;
                while (k < n && partial[k] != item) ++k;
                if (k == n && n == KINDS) any = true;
                else if (k == n) partial[n++] = item;
            }
            release(it);
        }
    }
    bool fits(void *item) const
    {
        for (int k = 0; k < n && !any; ++k) if (partial[k] == item) return true;
        return any;
    }
};
static TargetRoom targetRooms[MAX_DESTS];   // server thread only

static bool moveOne(void *level, void *src, int firstSlot, int lastSlot, int &next, const Samples *filter)
{
    sceClibMemset(targetRooms, 0, sizeof targetRooms);
    for (int slot = firstSlot; slot <= lastSlot; slot++) {
        SharedPtr item = {nullptr, nullptr, {0, 0}};
        vslot<void (*)(SharedPtr *, void *, unsigned)>(src, C_GET_ITEM)(&item, src, (unsigned)slot);
        if (isEmptyStack(item) || (filter && !filter->matches(item.ptr))) {
            release(item);
            continue;
        }
        for (int t = 0; t < net.nDests; t++) {
            const int at = (next + t) % net.nDests;
            Dest &d = net.dests[at];
            TargetRoom &room = targetRooms[at];
            if (room.none || (room.read && !room.fits(field<void *>(item.ptr, II_ITEM))))
                continue;
            SharedPtr dst = containerAt(level, d.x, d.y, d.z);
            if (!dst.ptr || dst.ptr == src) {
                room.none = true;
                release(dst);
                continue;
            }
            if (!room.read) {
                room.look(dst.ptr);
                if (!room.fits(field<void *>(item.ptr, II_ITEM))) {
                    release(dst);
                    continue;
                }
            }
            if (offerStack(src, dst.ptr, item.ptr, 1, d.face)) {
                SharedPtr removed = {nullptr, nullptr, {0, 0}};
                vslot<void (*)(SharedPtr *, void *, unsigned, int)>(src, C_REMOVE_ITEM)(&removed, src, (unsigned)slot, 1);
                release(removed);
                vslot<void (*)(void *)>(src, C_SET_CHANGED)(src);
                next = (next + t + 1) % net.nDests;
                release(dst);
                release(item);
                return true;
            }
            release(dst);
        }
        release(item);
    }
    return false;
}
