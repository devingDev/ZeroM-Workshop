// Player::getItemSlot (EU 1.84, 0x8133D6C8) returns a shared reference
// to Inventory's selected hotbar stack. Keep it alive through readback.
static const char *fillFromSink(void *inv, SharedPtr &held)
{
    const char *failed = "Could not fill that bucket. Try again.";
    void *water = itemById(WATER_BUCKET_ID);
    int slot = field<int>(inv, 0x80);
    int count = field<int>(held.ptr, II_COUNT);
    if (!water || slot < 0 || slot >= 9 || vslot<int (*)(void *)>(inv, C_GET_SIZE)(inv) < 36)
        return failed;
    if (auxOfStack(held.ptr) || field<void *>(held.ptr, II_TAG) || count > 16)
        return "Use a plain empty bucket.";

    auto stillHeld = [&]() {
        SharedPtr current = {};
        vslot<void (*)(SharedPtr *, void *, unsigned)>(inv, C_GET_ITEM)(&current, inv, slot);
        bool same = current.ptr == held.ptr && current.ctrl == held.ctrl &&
                    field<int>(inv, 0x80) == slot && field<int>(held.ptr, II_COUNT) == count;
        release(current);
        return same;
    };
    if (!stillHeld()) return failed;

    // Replace a single bucket in place. A stack requires an empty slot in
    // the hotbar or bag. Never put the output in equipment or the offhand.
    int dest = slot;
    void *item;
    int aux, n;
    if (count > 1) {
        for (dest = 0; dest < 36; ++dest) {
            readSlot(inv, dest, item, aux, n);
            if (!item) break;
        }
        if (dest == 36) return "Free one inventory slot for the water bucket.";
    }

    // setSlot may fail to allocate or the container may reject the write.
    // Consume an empty bucket only after the new bucket can be read back.
    if (!setSlot(inv, dest, water, 0, 1)) return failed;
    bool tagged = readSlot(inv, dest, item, aux, n);
    bool filled = item == water && !aux && n == 1 && !tagged && (count == 1 || stillHeld());
    if (!filled) {
        if (count > 1)
            clearSlot(inv, dest);
        else
            vslot<void (*)(void *, unsigned, SharedPtr *)>(inv, C_SET_ITEM)(inv, slot, &held);
    } else if (count > 1) {
        --field<int>(held.ptr, II_COUNT);
    }
    // Publish the final state once, including a rollback after failed readback.
    vslot<void (*)(void *)>(inv, C_SET_CHANGED)(inv);
    return filled ? nullptr : failed;
}

static bool useSink(void *level, void *player, int hand)
{
    if (hand != 0) return false;
    void *inv = field<void *>(player, 0x60C);
    if (!inv) return false;
    SharedPtr held = {};
    vslot<void (*)(SharedPtr *, void *, int)>(player, P_GET_ITEM_IN_HAND)(&held, player, hand);
    void *item = isEmptyStack(held) ? nullptr : field<void *>(held.ptr, II_ITEM);
    bool bucket = item && item == itemById(BUCKET_ID);
    // Handle a full bucket too, so holding Use after a refill cannot spill it.
    // Leave every placeable item to the normal block interaction.
    bool handled = bucket || !item || item == itemById(WATER_BUCKET_ID) || item == itemById(340) || item == itemById(1140);
    if (handled && !field<bool>(level, LEVEL_IS_CLIENT) && levelOfPlayer(player) == level) {
        const char *message = bucket ? fillFromSink(inv, held) :
            "Use an empty bucket. Place machines next to the Sink or connect Fluid or Universal Pipes.";
        if (message) tell(player, message);
        storageLesson(level, V_SINK);
    }
    release(held);
    return handled;
}
