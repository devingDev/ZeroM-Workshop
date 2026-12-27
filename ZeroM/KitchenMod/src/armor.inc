// Armour of the new metals (numbers in metals.h): the game's ArmorItem on materials of our own. Made at the crafting table, mended
// at the Tool Forge. A whole set of one metal gives a power. A piece never breaks: it comes off before its last hit, or waits on the
// player until the bag has room. It is never dropped, because a dropped piece can roll out of reach. EU 1.84.
namespace plate {
using namespace zitems;
using crops::Pos; using crops::Shared; using crops::method; using crops::releaseStack;
using namespace stations;
static const uint32_t MATERIAL_CTOR = 0x810108F0, ARMOR_CTOR = 0x81010826, EQUIP_SOUND = 0x81DA6628;
static const int MATERIAL_SIZE = 0x30, ARMOR_SIZE = 0x8C, LIKE_DIAMOND = 3, WORN_LIST = 0x18, WORN_EACH = 12, WORN_SLOT = 36;
enum { TICK_SLOT = 25, HOVER_SLOT = 31 };
static void **table, *baseHover;

static int idOf(void *stack)                                     // 0 for an empty place, which itemIdOf calls -1
{
    const int id = stack && field<int>(stack,STACK_COUNT) > 0 ? itemIdOf(field<void *>(stack,STACK_ITEM)) : 0;
    return id > 0 ? id : 0;
}
static int mostOf(void *stack) { return field<int>(field<void *>(stack,STACK_ITEM),ITEM_MAX_DAMAGE); }
static bool spent(void *stack) { return tinker::armorSpent(field<int>(stack,STACK_AUX),mostOf(stack)); }
static void *wornAt(void *bag, int place)                       // 0 boots to 3 helmet
{
    char *list = field<char *>(bag,WORN_LIST);
    return list ? field<void *>(list,place * WORN_EACH) : nullptr;
}
// Runs after the game is done with the bag, so nothing changes under its hands.
static void takeOff(void *)
{
    void *player = zm->Server, *bag = player ? field<void *>(player,PLAYER_BAG) : nullptr;
    if (!bag) return;
    for (int place = 0; place < tinker::PIECES; ++place) {
        void *stack = wornAt(bag,place);
        const int id = idOf(stack);
        if (!tinker::isArmor(id) || !spent(stack)) continue;
        int room = -1;
        for (int i = 0; i < 36 && room < 0; ++i) {
            Shared s = {nullptr,nullptr,{0,0}};
            method<void (*)(Shared *, void *, unsigned)>(bag,C_GET_ITEM)(&s,bag,unsigned(i));
            if (!idOf(s.ptr)) room = i;
            releaseStack(s);
        }
        char text[96];
        if (room < 0) {
            static int told;
            int &used = field<int>(stack,STACK_AUX);
            const int limit = mostOf(stack) - tinker::ONE_HIT;
            if (told != id || used > limit) {
                sceClibSnprintf(text,sizeof text,"Worn out: %s %s. Make room in your bag.",tinker::METALS[tinker::metalOf(id)].name,tinker::pieceName(tinker::pieceOf(id)));
                tell(player,text);
            }
            told = id;
            used = limit;
            continue;
        }
        Shared piece = {nullptr,nullptr,{0,0}};
        method<void (*)(Shared *, void *, unsigned, int)>(bag,C_REMOVE_ITEM)(&piece,bag,unsigned(WORN_SLOT + place),1);
        if (!piece.ptr) continue;
        void *level = field<void *>(player,PLAYER_LEVEL);
        const Pos at = feet(player);
        method<void (*)(void *, unsigned, Shared *)>(bag,C_SET_ITEM)(bag,unsigned(room),&piece);
        releaseStack(piece);
        sceClibSnprintf(text,sizeof text,"Worn out: %s %s. Mend at a Tool Forge.",tinker::METALS[tinker::metalOf(id)].name,tinker::pieceName(tinker::pieceOf(id)));
        tell(player,text);
        soundAt(level,at,SOUND_BREAK,0.8f,0.9f);
    }
}
static void ticked(void *, void **stack, void *level, void **wearer, int, bool) // every tick for each piece, in the bag too
{
    void *who = wearer ? *wearer : nullptr;
    if (!level || field<bool>(level,crops::LEVEL_CLIENT) || !stack || !*stack || !who || who != zm->Server) return;
    void *bag = field<void *>(who,PLAYER_BAG);
    if (!bag) return;
    int place = 0;
    while (place < tinker::PIECES && wornAt(bag,place) != *stack) ++place;
    if (place == tinker::PIECES) return;                        // only carried
    if (spent(*stack)) { zm->runOnServerTick(takeOff,nullptr); return; }
    if (place) return;                                          // the boots look at the whole set
    const int metal = tinker::metalOf(idOf(*stack));
    for (int i = 1; i < tinker::PIECES; ++i) {
        const int id = idOf(wornAt(bag,i));
        if (!tinker::isArmor(id) || tinker::metalOf(id) != metal) return;
    }
    if (metal == tinker::SWIFT) forge::give(who,dish::SPEED,120,0,60);
    else forge::give(who,dish::FIRE_PROOF,120,0,60);
}
static void hover(void *self, void **stack, void *player, void *lines, bool advanced)
{
    reinterpret_cast<void (*)(void *, void **, void *, void *, bool)>(baseHover)(self,stack,player,lines,advanced);
    const int id = stack ? idOf(*stack) : 0;
    if (!lines || !tinker::isArmor(id)) return;
    if (spent(*stack)) forge::line(lines,"Worn out. Mend it at a Tool Forge.");
    forge::line(lines,tinker::PLATES[tinker::metalOf(id) - tinker::OLD_METALS].power);
}
static bool make(int metal, void *material, int piece)
{
    static const uint32_t SLOT[] = {0x81DA58A4,0x81DA58A0,0x81DA589C,0x81DA5898};       // head, chest, legs, feet
    const int id = tinker::armorOf(metal,piece);
    void *like = itemById(310 + piece), *item = like ? gameNew(ARMOR_SIZE) : nullptr;
    if (!item) return false;
    sceClibMemset(item,0,ARMOR_SIZE);
    gameFn<void *(*)(void *, void *, int, void *)>(ARMOR_CTOR)(item,material,LIKE_DIAMOND,*static_cast<void **>(gameData(SLOT[piece])));
    if (!table) {
        void **from = *static_cast<void ***>(item);
        if (!(table = copyVtable(from,ITEM_VTABLE_SLOTS))) return false;
        baseHover = from[HOVER_SLOT];
        table[TICK_SLOT] = reinterpret_cast<void *>(ticked);
        table[HOVER_SLOT] = reinterpret_cast<void *>(hover);
    }
    field<void **>(item,0) = table;
    char16_t icon[40], look[40];
    crops::armorIcon(metal,piece,icon);
    setIconName(item,icon);
    field<int>(item,ITEM_BASE_TYPE) = field<int>(like,ITEM_BASE_TYPE);
    field<int>(item,ITEM_MATERIAL) = field<int>(like,ITEM_MATERIAL);
    field<uint32_t>(item,ITEM_DESC_ID) = crops::nameOf(id);
    field<uint32_t>(item,ITEM_USE_DESC_ID) = crops::nameOf(id) + 1;
    if (!registerItem(id,icon,item)) return false;
    crops::wide(look,"zerom_",tinker::METALS[metal].id);
    zm->registerArmorModel(item,reinterpret_cast<const uint16_t *>(look));
    return true;
}
static void create()
{
    if (itemById(tinker::armorOf(tinker::OLD_METALS,0))) return;
    int made = 0;
    void *sound = *static_cast<void **>(gameData(EQUIP_SOUND));
    for (int m = tinker::OLD_METALS; m < tinker::METAL_COUNT; ++m) {
        const tinker::Plate &p = tinker::PLATES[m - tinker::OLD_METALS];
        void *material = gameNew(MATERIAL_SIZE);
        if (!material) continue;
        char16_t text[40];
        crops::wide(text,"zerom_",tinker::METALS[m].id);
        GameString name(text);
        gameFn<void *(*)(void *, GameWString *, int, const int *, int, void *, float)>(MATERIAL_CTOR)(material,&name.s,p.factor,p.guard,tinker::METALS[m].enchant,sound,p.tough);
        for (int i = 0; i < tinker::PIECES; ++i) made += make(m,material,i);
    }
    LOG("armour: %d of %d pieces",made,int(tinker::NEW_METALS * tinker::PIECES));
}
// Beyond brings the Titanium, and it may load after us. So the recipes wait until every mod has its items.
static void recipes()
{
    typedef void (*Add)(void *, void *, const char16_t *, ...);
    void *all = *static_cast<void **>(gameData(RECIPES));
    const Add shaped = gameFn<Add>(ADD_SHAPED);
    int made = 0;
    for (int m = tinker::OLD_METALS; all && m < tinker::METAL_COUNT; ++m) {
        void *ingot = itemById(tinker::METALS[m].ingot);
        for (int i = 0; ingot && i < tinker::PIECES; ++i) {
            void *item = itemById(tinker::armorOf(m,i)), *stack = item ? gameNew(crops::STACK_SIZE) : nullptr;
            if (!stack) continue;
            gameFn<void *(*)(void *, void *, int, int)>(crops::STACK_CTOR)(stack,item,1,0);
            const int column = 7 + i;                           // of the game's own helmets, chestplates and so on
            if (i == 0) shaped(all,stack,u"sscigb",u"###",u"# #",int(u'#'),ingot,int(u'A'),column);
            else if (i == 1) shaped(all,stack,u"ssscigb",u"# #",u"###",u"###",int(u'#'),ingot,int(u'A'),column);
            else if (i == 2) shaped(all,stack,u"ssscigb",u"###",u"# #",u"# #",int(u'#'),ingot,int(u'A'),column);
            else shaped(all,stack,u"sscigb",u"# #",u"# #",int(u'#'),ingot,int(u'A'),column);
            ++made;
        }
    }
    if (made) gameFn<void (*)(void *)>(BUILD_LISTS)(all);
    LOG("armour: %d recipes",made);
}
static void creative()
{
    static bool done;
    if (!done) recipes();
    done = true;
    for (int m = tinker::OLD_METALS; m < tinker::METAL_COUNT; ++m) for (int i = 0; i < tinker::PIECES; ++i)
        if (void *item = itemById(tinker::armorOf(m,i))) creativeAdd(CREATIVE_TOOLS,item);
}
}
