// Items a view refuses go back to the player on the next server tick.
//
// Never do it inside the click. The quick move at 0x8101B2F4 sets the moved
// stack to 0, writes our slot and calls us. ChestMenu::quickMoveStack then
// clears the source slot because the old stack is empty (0x810FE2D8), and
// deletes anything we already put back there.
static const uint32_t FN_INVENTORY_RETURN = 0x8121B7E4;   // (Inventory*, Level*, stack*): add, else drop at the player
static const int MAX_RETURNS = 64;                        // more than the 54 slots of the largest view
struct HeldReturn { SharedPtr it; void *player; };
static HeldReturn heldReturns[MAX_RETURNS];
static int nHeldReturns;
static bool returnTaskQueued;

static void resyncView(void *player);   // the client still shows its own guess from the click

static void deliverReturn(void *player, SharedPtr &it)
{
    gameFn<void (*)(void *, void *, SharedPtr *)>(FN_INVENTORY_RETURN)(
        field<void *>(player, 0x60C), field<void *>(player, 0xFC), &it);
    release(it);
}

// Only with the live player: from their own tick or their closing menu.
static void flushReturns(void *player)
{
    int kept = 0, given = 0;
    for (int i = 0; i < nHeldReturns; ++i) {
        HeldReturn h = heldReturns[i];
        if (h.player == player) {
            deliverReturn(player, h.it);
            ++given;
        } else {
            heldReturns[kept++] = h;
        }
    }
    nHeldReturns = kept;
    if (given)
        resyncView(player);
}

static void returnTask(void *)
{
    returnTaskQueued = false;
    if (zm->Server)
        flushReturns(zm->Server);
    if (nHeldReturns)   // another player's: wait for their tick
        returnTaskQueued = zm->runOnServerTick(returnTask, nullptr) == 0;
}

// Takes over the caller's reference.
static void returnLater(void *player, SharedPtr &it)
{
    if (isEmptyStack(it)) {
        release(it);
        return;
    }
    if (nHeldReturns == MAX_RETURNS) {
        deliverReturn(player, it);
        return;
    }
    heldReturns[nHeldReturns++] = {it, player};
    it = {};
    if (!returnTaskQueued)   // if the queue is full, the open Grid or the closing menu delivers them
        returnTaskQueued = zm->runOnServerTick(returnTask, nullptr) == 0;
}
