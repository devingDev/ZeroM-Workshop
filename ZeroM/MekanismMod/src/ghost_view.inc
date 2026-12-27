// Draws the ghosts. The slot renderer asks 0x8101BF24 for the stack of a slot, nobody else calls it. An empty
// answer for a machine's slot is replaced, and the icon function draws exactly those stacks faintly.
namespace ghosts {
static const uint32_t SLOT_STACK = 0x8101BF24, SLOT_ICON = 0x8163CB5E, SLOT_MENU_INDEX = 0x14;
static void *stackRef, *iconRef;
struct Kept { Item item; SharedPtr stack; };
static Kept kept[40];
static int keptCount, keptNext;

static const SharedPtr *stackOf(const Item &want)
{
    for (int i = 0; i < keptCount; ++i)
        if (kept[i].item.id == want.id && kept[i].item.aux == want.aux && kept[i].item.count == want.count) return &kept[i].stack;
    void *item = anyItem(want.id);
    if (!item) return nullptr;
    SharedPtr made = sharedStack(item,want.count,want.aux);
    if (!made.ptr) return nullptr;
    Kept *k = &kept[keptNext];
    if (keptCount < int(sizeof kept / sizeof *kept)) ++keptCount;
    else release(k->stack);
    keptNext = (keptNext + 1) % int(sizeof kept / sizeof *kept);
    *k = {want,made};
    return &k->stack;
}
static bool isGhost(const void *stack)
{
    for (int i = 0; stack && i < keptCount; ++i) if (kept[i].stack.ptr == stack) return true;
    return false;
}
static Slot inMenu(int index)
{
    void *slot = index < menuSlotCount(clientMenu) ? menuSlot(clientMenu,index) : nullptr;
    return slot ? readSlot(field<void *>(slot,SLOT_CONTAINER),field<int>(slot,SLOT_INDEX)) : Slot{};
}
static void slotStack(SharedPtr *out, void *menu, int pad, int index)
{
    ZEROM_NEXT(slotStack,stackRef,out,menu,pad,index);
    const int type = openType;
    if (type < 0 || type >= NUM_MACHINES || !ownScreen || openRecovery || menu != clientMenu) return;
    if (index > SLOT_OUT && index < MENU_EXTRA_FIRST) return;            // the player's own slots
    if (inMenu(index).item) return;
    const int lane = index - MENU_EXTRA_FIRST - LANE_OUT;
    Slot in = isFactory(type) && lane >= 0 ? inMenu(MENU_EXTRA_FIRST + LANE_IN + lane) : inMenu(SLOT_IN);
    Item want = hint(type,index,in,inMenu(SLOT_SECOND),unsigned(sceKernelGetProcessTimeWide() / BEAT_US),
                     type == M_OVEN ? openOven : BAKE_COAL);
    const SharedPtr *ghost = want.id ? stackOf(want) : nullptr;
    if (!ghost) return;
    if (out->ctrl) release(*out);
    out->ptr = ghost->ptr;
    out->ctrl = ghost->ctrl;
    if (out->ctrl) __atomic_add_fetch(&field<int>(out->ctrl,4),1,__ATOMIC_RELAXED);
}
static void slotIcon(void *scene, void *box, void *game, SharedPtr *stack, float alpha, int foil, int decorations, int extra)
{
    if (stack && isGhost(stack->ptr)) alpha = 0.3f;
    ZEROM_NEXT(slotIcon,iconRef,scene,box,game,stack,alpha,foil,decorations,extra);
}
static void install()
{
    if (!stackRef) stackRef = zm->hookGameFunction(SLOT_STACK,reinterpret_cast<const void *>(slotStack));
    if (!iconRef) iconRef = zm->hookGameFunction(SLOT_ICON,reinterpret_cast<const void *>(slotIcon));
    LOG("ghost items in machine slots %s",stackRef && iconRef ? "on" : "FAILED");
}
}
