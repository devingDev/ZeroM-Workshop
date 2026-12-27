// ---- Mob Cards in the bag, and the game's own drop lists for the Mob Farm ----
namespace mobCards {
static const uint32_t PLAYER_KILLED = 0x8133C35C;     // Player::killed(this, shared_ptr<LivingEntity> *)
static const int ENTITY_GET_TYPE = 0x30 / 4, ENTITY_LEVEL = 0xFC;
static const int HOVER = 31;                          // Item::appendHoverText
static void *killedRef;

static int dataAt(void *bag, int i)
{
    Slot s = readSlot(bag,i);
    return s.item && s.item == ourItem(MOB_CARD) && s.count == 1 && !s.tagged ? s.aux : -1;
}
static void count(void *player, void *victim)
{
    void *level = field<void *>(player,ENTITY_LEVEL);
    if (!level || isClient(level) || !ourItem(MOB_CARD)) return;
    const uint64_t type = vslot<uint64_t (*)(void *)>(victim,ENTITY_GET_TYPE)(victim);
    const int mob = type >> 32 ? -1 : mobs::find((uint32_t)type);
    void *bag = mob < 0 ? nullptr : field<void *>(player,flight::INVENTORY);
    if (!bag) return;
    const int at = mobs::taker(vslot<int (*)(void *)>(bag,C_GET_SIZE)(bag),mob,[&](int i) { return dataAt(bag,i); });
    if (at < 0) return;
    mobs::Card card = mobs::card(dataAt(bag,at));
    const int before = card.rank();
    const bool fresh = card.mob < 0;
    card.mob = mob;
    ++card.kills;
    SharedPtr stack = {};
    vslot<void (*)(SharedPtr *, void *, unsigned)>(bag,C_GET_ITEM)(&stack,bag,(unsigned)at);
    if (stack.ptr) field<int>(stack.ptr,II_AUX) = card.data();   // the menu sends the change
    release(stack);
    static const char *const news[mobs::RANKS] = {
        "", "Put it in a Mob Farm.", "You can aim for one drop.", "The Mob Farm works faster.", "Two kills at a time."
    };
    char line[96];
    const char *name = mobs::MOBS[mob].name;
    if (fresh) sceClibSnprintf(line,sizeof line,"Mob Card: %s. %d more kills for Bronze.",name,mobs::NEED[mobs::BRONZE]-1);
    else if (card.rank() != before) sceClibSnprintf(line,sizeof line,"%s card: %s! %s",name,mobs::RANK_NAMES[card.rank()],news[card.rank()]);
    else return;
    tell(player,line);
}
static void killed(void *player, void **victim)
{
    if (player && victim && *victim) count(player,*victim);
    ZEROM_NEXT(killed, killedRef, player, victim);
}

static void hover(void *self, void **iiRef, void *player, void *lines, bool advanced)
{
    reinterpret_cast<void (*)(void *, void **, void *, void *, bool)>(zitems::itemVtable()[HOVER])(self,iiRef,player,lines,advanced);
    if (!lines || !iiRef || !*iiRef) return;
    const mobs::Card card = mobs::card(field<int>(*iiRef,II_AUX));
    if (card.mob < 0) return addHoverLine(lines,"Blank. Keep it in your bag and kill a mob.");
    char line[64];
    sceClibSnprintf(line,sizeof line,"%s - %s",mobs::MOBS[card.mob].name,mobs::RANK_NAMES[card.rank()]);
    addHoverLine(lines,line);
    if (card.next()) sceClibSnprintf(line,sizeof line,"%d kills, %s at %d",card.kills,mobs::RANK_NAMES[card.rank()+1],card.next());
    else sceClibSnprintf(line,sizeof line,"%d kills, the best rank",card.kills);
    addHoverLine(lines,line);
}
static void **cardVtable;
static void unload(void *)
{
    if (cardVtable) cardVtable[HOVER] = zitems::itemVtable()[HOVER];
}
static void onItems()   // after the items exist, also after a PluginReload
{
    void *item = ourItem(MOB_CARD);
    if (!item) return;
    void **vt = field<void **>(item,0);
    if (vt == zitems::itemVtable()) {
        vt = copyVtable(vt,zitems::ITEM_VTABLE_SLOTS);
        if (!vt) return;
        field<void **>(item,0) = vt;
    }
    cardVtable = vt;
    vt[HOVER] = reinterpret_cast<void *>(hover);
}
static void install(ZeroMData *z)
{
    killedRef = z->hookGameFunction(PLAYER_KILLED,reinterpret_cast<const void *>(killed));
    if (!killedRef || z->onUnload(unload,nullptr) < 0) LOG("Mob Cards cannot count kills");
}
} // namespace mobCards

static bool mobRoll(void *level, int mob, mobs::Loot &out)
{
    bool byPlayer = false;
    const bool ok = mobLoot::roll(level,mobs::MOBS[mob].list,true,[&](void *stack) {
        if (void *item = field<void *>(stack,II_ITEM))
            if (!field<void *>(stack,II_TAG)) out.add(itemIdOf(item),field<int>(stack,II_AUX),field<int>(stack,II_COUNT));
    },&byPlayer);
    return ok && byPlayer;
}
static int farmRandom(int bound)
{
    static uint64_t state;
    if (!state) state = sceKernelGetProcessTimeWide() | 1;
    return nextIn(state,bound);
}
