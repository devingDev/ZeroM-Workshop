// The cutting board, the cooking pot, the stove and pizzas: one block with 15 variants (dishes.h). A second block with the
// same code holds the smeltery and the Tool Forge (forge.inc). L opens the dishes
// of a station on the loader's page. Ingredients are paid when a dish is done, first from the bag, then from the storage
// the player stands at, in one step that either happens completely or not at all. What is done waits in the station until it is taken (trays.h). EU 1.84.
#include "pantry.h"
#include "trays.h"
#include "../../common/include/pipez_api.h"
#include "../../common/include/block_status.h"
#include "../../common/include/container_slots.h"

namespace stations {
using namespace zitems;
using crops::Pos; using crops::Shared; using crops::method; using crops::keyOf; using crops::stateOf; using crops::releaseStack;
static const uint32_t CLAY_CTOR = 0x8141E998, CLAY_TABLE = 0x81D5AC64, CLAY_SIZE = 0xCC;
static const uint32_t SET_DESTROY_TIME = 0x8105F9C8, SET_EXPLODEABLE = 0x8105F782, REGISTER_BLOCK_ITEM = 0x812248AC;
static const uint32_t MULTI_ITEM = 0x812EED6A, MULTI_ITEM_SIZE = 0x84, NAME_MAPPER = 0x81224B4E, DESC_MAPPER = 0x81224B5E;
static const uint32_t GET_STATE = 0x8126A50A, SET_BLOCK = 0x812697AE, DIRECTIONS = 0x81DBDDC8, RENDER = 0x8171E954, RENDER_BOX = 0x816E49EE;
static const uint32_t RECIPES = 0x81DA6570, ADD_SHAPED = 0x813AB3FC, ADD_SHAPELESS = 0x813AB91C, BUILD_LISTS = 0x813AD1D8;
static const uint32_t EFFECT_LIST = 0x81DA6410 - 10 * 4, EFFECT_CTOR = 0x81302198;
static const uint32_t SOUND_BREW = 0x81DA6684, SOUND_CRACKLE = 0x81DA6828, SOUND_WOOD = 0x81DA6618, SOUND_POP = 0x81DA6984, SOUND_BREAK = 0x81DA6980;
static const int BLOCK_SLOTS = 145, NEIGHBOR_LIGHT = 0x3C, PLAYER_LEVEL = 0xFC, PLAYER_BAG = 0x60C, PLAYER_X = 0x118, PLAYER_YAW = 0x148;
static const int FOOD_EFFECT = 0x7C, FOOD_CHANCE = 0x80, FOOD_ALWAYS = 0x79, STACK_COUNT = 8, STACK_ITEM = 0x10, STACK_TAG = 0x14, STACK_AUX = 0x1C;
enum { ON_PLACE = 66, USE = 85, SOLID = 56, LEVEL_ADD_TICK = 65, LEVEL_PLAY_SOUND = 55, STATE_BLOCK = 46, PLAYER_CHAT = 2 };
enum { BEAT = 5, BEATS = 20 / BEAT /* a second */, JOBS = 8, REACH = 12 };

static void *block, *forgeBlock, **table, *cookbook, *renderRef;
static void *sprites[dish::PICTURES];

static const PipezStorageApi *storage()
{
    auto *api = static_cast<const PipezStorageApi *>(zm->getService ? zm->getService(PIPEZ_LOCAL_STORAGE) : nullptr);
    return api && api->version >= 6 ? api : nullptr;
}
static int blockAt(void *level, int x, int y, int z)
{
    if (y < 0 || y > 255) return 0;
    const Pos p = {x,y,z};
    void *state = gameFn<void *(*)(void *, const Pos *)>(GET_STATE)(level,&p);
    return state ? keyOf(state) : 0;
}
static int dataAt(void *level, const Pos &p) { return dish::dataOf(blockAt(level,p.x,p.y,p.z)); }
static void setAt(void *level, const Pos &p, int key)
{
    if (void *state = stateOf(key)) gameFn<void (*)(void *, const Pos *, void *)>(SET_BLOCK)(level,&p,state);
}
static void soundAt(void *level, const Pos &p, uint32_t event, float volume, float pitch)
{
    Shared nobody = {nullptr,nullptr,{0,0}};
    if (void *sound = *static_cast<void **>(gameData(event)))
        method<void (*)(void *, Shared *, const Pos *, void *, float, float, float, int)>(level,LEVEL_PLAY_SOUND)
            (level,&nobody,&p,sound,volume,pitch,16.0f,4);
}
static void makeStack(Shared *out, int item, int count, int aux)
{
    alignas(8) unsigned char raw[crops::STACK_SIZE];
    sceClibMemset(raw,0,sizeof raw);
    gameFn<void *(*)(void *, void *, int, int)>(crops::STACK_CTOR)(raw,itemById(item),count,aux);
    gameFn<void (*)(Shared *, void *)>(crops::STACK_COPY)(out,raw);
}
static void drop(void *level, const Pos &p, int item, int aux, int count)
{
    if (count <= 0 || !itemById(item)) return;
    Shared stack = {nullptr,nullptr,{0,0}};
    makeStack(&stack,item,count,aux);
    gameFn<void (*)(void *, const Pos *, Shared *)>(crops::POP_RESOURCE)(level,&p,&stack);
    releaseStack(stack);
}
static void tell(void *player, const char *text)
{
    char16_t wide[160];
    int n = 0;
    for (; n < 159 && text[n]; ++n) wide[n] = char16_t((unsigned char)text[n]);
    wide[n] = 0;
    GameString s(wide);
    method<void (*)(void *, int, int *, unsigned, GameWString *, unsigned)>(player,PLAYER_CHAT)(player,0,nullptr,0,&s.s,1);
}
static int floorOf(double v) { const int i = int(v); return v < i ? i - 1 : i; }
static Pos feet(void *player)
{
    const double *at = &field<double>(player,PLAYER_X);
    return {floorOf(at[0]),floorOf(at[1]),floorOf(at[2])};
}
static bool nearBy(void *player, void *level, const Pos &p)
{
    if (!player || player != zm->Server || field<void *>(player,PLAYER_LEVEL) != level) return false;
    const Pos f = feet(player);
    const int dx = f.x - p.x, dy = f.y - p.y, dz = f.z - p.z;
    return dx * dx + dy * dy + dz * dz <= REACH * REACH;
}

// ---- what is there ----
static dish::Pantry pantry;
static PipeCraftItem quote[dish::Pantry::KEYS];
static int controller[3];
static bool linked;
static int sameStack(const Shared &s, const dish::Key &k)       // tagged stacks are never spent
{
    void *item = itemById(k.id);
    if (!item || !s.ptr || field<int>(s.ptr,STACK_COUNT) <= 0 || field<void *>(s.ptr,STACK_TAG) || field<int>(s.ptr,STACK_AUX) != k.aux ||
        field<void *>(s.ptr,STACK_ITEM) != item) return 0;
    return field<int>(s.ptr,STACK_COUNT);
}
static void countStock(void *player)
{
    pantry.fill();
    void *bag = field<void *>(player,PLAYER_BAG);
    for (int i = 0; bag && i < 36; ++i) {
        Shared s = {nullptr,nullptr,{0,0}};
        method<void (*)(Shared *, void *, unsigned)>(bag,C_GET_ITEM)(&s,bag,unsigned(i));
        for (int k = 0; s.ptr && k < pantry.size; ++k)
            if (const int n = sameStack(s,pantry.stock[k].key)) { pantry.stock[k].bag += n; break; }
        releaseStack(s);
    }
    linked = false;
    if (const PipezStorageApi *api = storage()) {
        for (int k = 0; k < pantry.size; ++k) quote[k] = {pantry.stock[k].key.id,pantry.stock[k].key.aux,0};
        const Pos f = feet(player);
        linked = api->craftStock(field<void *>(player,PLAYER_LEVEL),f.x,f.y,f.z,controller,quote,pantry.size) == 1;
        for (int k = 0; linked && k < pantry.size; ++k) pantry.stock[k].stored = quote[k].count;
    }
}
struct Bill { void *bag; const dish::Pay *pay; int lines; };
static int payFromBag(void *arg)
{
    const Bill &b = *static_cast<Bill *>(arg);
    for (int pass = 0; pass < 2; ++pass)                        // look first, so that a refusal changes nothing
        for (int l = 0; l < b.lines; ++l) {
            int left = b.pay[l].bag;
            for (int i = 0; b.bag && i < 36 && left; ++i) {
                Shared s = {nullptr,nullptr,{0,0}};
                method<void (*)(Shared *, void *, unsigned)>(b.bag,C_GET_ITEM)(&s,b.bag,unsigned(i));
                const int n = sameStack(s,b.pay[l].key), take = n < left ? n : left;
                releaseStack(s);
                if (take <= 0) continue;
                if (pass) {
                    Shared gone = {nullptr,nullptr,{0,0}};
                    method<void (*)(Shared *, void *, unsigned, int)>(b.bag,C_REMOVE_ITEM)(&gone,b.bag,unsigned(i),take);
                    releaseStack(gone);
                }
                left -= take;
            }
            if (left) return 0;
        }
    return 1;
}
// ---- what lies ready in the stations ----
static const uint32_t SAVE_PLAYER = 0x81849830, LOAD_PLAYER = 0x81849562, NBT_GET = 0x81102C98, NBT_PUT = 0x81102E58, NBT_INTS = 0x81251830, NBT_ARRAY = 0x81B06B94;
static const int PLAYER_DIM = 0x248;
static dish::Trays trays;
static void *saveRef, *loadRef;
static dish::Tray *trayAt(void *level, const Pos &p)            // only in the world the player is in
{
    void *player = zm->Server;
    return player && field<void *>(player,PLAYER_LEVEL) == level ? trays.at(p.x,p.y,p.z,field<int>(player,PLAYER_DIM)) : nullptr;
}
static void savePlayer(void *player, void *tag)
{
    ZEROM_NEXT(savePlayer,saveRef,player,tag);
    if (!tag || !player || (zm->Server && player != zm->Server)) return;
    static int words[dish::Trays::MOST_TRAYS * dish::Trays::WORDS];
    const int n = trays.pack(words);
    int *data = static_cast<int *>(gameFn<void *(*)(size_t)>(NBT_ARRAY,false)((n ? n : 1) * sizeof(int)));
    void *ints = data ? gameNew(0xC) : nullptr;
    if (!ints) return;
    sceClibMemcpy(data,words,n * sizeof(int));
    gameFn<void *(*)(void *)>(NBT_INTS)(ints);
    field<int *>(ints,4) = data;
    field<unsigned>(ints,8) = unsigned(n);
    GameString key(u"Zm.Tray");
    gameFn<void (*)(void *, GameWString *, void *)>(NBT_PUT)(tag,&key.s,ints);
}
static void loadPlayer(void *player, void *tag)
{
    trays.clear();
    if (tag) {
        GameString key(u"Zm.Tray");
        void *ints = gameFn<void *(*)(void *, GameWString *)>(NBT_GET)(tag,&key.s);
        const unsigned n = ints ? field<unsigned>(ints,8) : 0;
        if (n && n <= unsigned(dish::Trays::MOST_TRAYS * dish::Trays::WORDS)) trays.unpack(field<int *>(ints,4),int(n));
    }
    ZEROM_NEXT(loadPlayer,loadRef,player,tag);
}
// Puts as many as fit into the bag, like stacks first. Returns how many.
static int intoBag(void *player, const dish::Key &k, int count)
{
    void *bag = field<void *>(player,PLAYER_BAG), *item = itemById(k.id);
    if (!bag || !item) return 0;
    const int most = field<int>(item,ITEM_MAX_STACK) > 0 ? field<int>(item,ITEM_MAX_STACK) : 1;
    int left = count;
    for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < 36 && left; ++i) {
        Shared s = {nullptr,nullptr,{0,0}};
        method<void (*)(Shared *, void *, unsigned)>(bag,C_GET_ITEM)(&s,bag,unsigned(i));
        const bool empty = !s.ptr || field<int>(s.ptr,STACK_COUNT) <= 0 || itemIdOf(field<void *>(s.ptr,STACK_ITEM)) <= 0;        // -1 is an empty place
        const int same = empty ? 0 : sameStack(s,k), n = pass ? (empty ? most : 0) : same && same < most ? most - same : 0, put = n < left ? n : left;
        if (put > 0 && !pass) { field<int>(s.ptr,STACK_COUNT) = same + put; left -= put; }
        else if (put > 0) {
            Shared made = {nullptr,nullptr,{0,0}};
            makeStack(&made,k.id,put,k.aux);
            if (made.ptr) { method<void (*)(void *, unsigned, Shared *)>(bag,C_SET_ITEM)(bag,unsigned(i),&made); left -= put; }
            releaseStack(made);
        }
        releaseStack(s);
    }
    return count - left;
}
static void spill(void *level, dish::Tray &t)                   // what lay ready falls out
{
    const dish::Key k = dish::itemOf(t.item);
    void *item = itemById(k.id);
    const int most = item && field<int>(item,ITEM_MAX_STACK) > 0 ? field<int>(item,ITEM_MAX_STACK) : 1;
    for (; t.count > 0; t.count -= most) drop(level,{t.x,t.y,t.z},k.id,k.aux,t.count < most ? t.count : most);
    t.count = 0;
}
// Not every way a block goes asks for its drops: by hand without a pickaxe, or taken by a machine. Then this finds what is left over.
static void spillLost(void *player)
{
    void *level = player ? field<void *>(player,PLAYER_LEVEL) : nullptr;
    if (!level || player != zm->Server) return;
    for (dish::Tray &t : trays.list) {
        const Pos p = {t.x,t.y,t.z};
        if (t.count <= 0 || t.dim != field<int>(player,PLAYER_DIM) || !nearBy(player,level,p)) continue;
        const int data = dataAt(level,p);
        if (data < 0 || dish::stationOf(data) == dish::NONE) spill(level,t);
    }
}
// Counts and pays one dish and leaves it in the station. False when something is short by now.
static bool serve(void *player, void *level, const Pos &at, int d)
{
    if (trays.room(at.x,at.y,at.z,field<int>(player,PLAYER_DIM),dish::itemAt(d)) < dish::LIST[d].makes) return false;
    countStock(player);
    dish::Pay pay[dish::MOST * 5];
    PipeCraftItem need[dish::UNITS];
    const int lines = pantry.pay(d,pay);
    if (!lines) return false;
    int stored = 0;
    for (int l = 0; l < lines; ++l) if (pay[l].stored) need[stored++] = {pay[l].key.id,pay[l].key.aux,pay[l].stored};
    Bill bill = {field<void *>(player,PLAYER_BAG),pay,lines};
    const PipezStorageApi *api = storage();
    const int done = stored ? (api && linked ? api->craftSpend(field<void *>(player,PLAYER_LEVEL),controller,need,stored,payFromBag,&bill) : 0)
                            : payFromBag(&bill);
    if (done != 1) { LOG("%s: payment refused (%d)",dish::LIST[d].name,done); return false; }
    trays.add(at.x,at.y,at.z,field<int>(player,PLAYER_DIM),dish::itemAt(d),dish::LIST[d].makes);
    if (dish::LIST[d].back && !intoBag(player,{dish::LIST[d].back,0},1)) drop(level,feet(player),dish::LIST[d].back,0,1);      // the empty bucket
    soundAt(level,at,SOUND_POP,0.3f,1.2f);
    return true;
}

// ---- cooking ----
struct Job { void *player, *level; Pos at; int dish, left, beats, all; };
static Job jobs[JOBS];
static Job *jobAt(void *level, const Pos &p)
{
    for (auto &j : jobs) if (j.player && j.level == level && j.at.x == p.x && j.at.y == p.y && j.at.z == p.z) {
        if (j.player == zm->Server) return &j;
        j.player = nullptr;                                     // from a world that is gone
    }
    return nullptr;
}
static bool hot(void *level, const Pos &p, int station) { const int key = blockAt(level,p.x,p.y - 1,p.z); return dish::heats(station,key >> 4,key & 15); }
static void glow(void *level, const Pos &p, bool on)            // a full pot, a lit smeltery
{
    const int data = dataAt(level,p);
    if (data == (on ? dish::V_POT : dish::V_POT_COOKING)) setAt(level,p,dish::keyOfData(on ? dish::V_POT_COOKING : dish::V_POT));
    if (dish::isSmelter(data) && (data >= dish::V_SMELTER_LIT) != on) setAt(level,p,dish::keyOfData(on ? data + 4 : data - 4));
}
static void wake(void *level, const Pos &p) { method<void (*)(void *, const Pos *, void *, int)>(level,LEVEL_ADD_TICK)(level,&p,dataAt(level,p) < dish::V_FORGE ? block : forgeBlock,BEAT); }
static void rest(void *level, const Pos &p) { glow(level,p,false); }

static void showWork(const Pos &p, const char *note, bool open);
static void tick(void *, void *level, const Pos *pos, void *state, void *)
{
    if (!level || field<bool>(level,crops::LEVEL_CLIENT)) return;
    const Pos p = *pos;
    Job *j = jobAt(level,p);
    if (!j) { rest(level,p); return; }                          // also a pot that was cooking when the world was closed
    const int station = dish::LIST[j->dish].station;
    const char *why = nullptr;
    if (dish::stationOf(dish::dataOf(keyOf(state))) != station) { j->player = nullptr; return; }
    if (!nearBy(j->player,level,p)) why = "You walked away. Nothing was used up.";
    else if (!hot(level,p,station)) why = station == dish::POT ? "The pot went cold. Nothing was used up." : "The smeltery went cold. Nothing was used up.";
    else {
        if (j->beats % BEATS == 0)
            soundAt(level,p,station == dish::POT ? SOUND_BREW : station == dish::STOVE || station == dish::SMELTERY ? SOUND_CRACKLE : SOUND_WOOD,
                    station == dish::BOARD ? 0.4f : 0.6f,station == dish::BOARD ? 1.6f : station == dish::SMELTERY ? 0.6f : 1.0f);
        if (++j->beats >= dish::secondsOf(station) * BEATS) {
            j->beats = 0;
            if (!serve(j->player,level,p,j->dish)) why = "Something is missing now. The rest was not made.";
            else if (--j->left <= 0) { j->player = nullptr; rest(level,p); showWork(p,nullptr,false); return; }
        }
    }
    if (why) {
        if (zm->Server) tell(zm->Server,why);
        j->player = nullptr;
        rest(level,p);
        showWork(p,why,false);
        return;
    }
    showWork(p,nullptr,false);
    wake(level,p);
}

// ---- the pages ----
typedef void (*OpenPage)(Tab *);
static struct ListPage { void *level; Pos at; int station, metal /* whose parts the smeltery shows, or -1 */; char title[48], text[dish::COUNT + 4][96]; Entry rows[dish::COUNT + 4]; Tab page; } list;
static struct DishPage { int dish; char title[48], text[10][80]; Entry rows[10]; Tab page; } card;
static OpenPage opener() { return reinterpret_cast<OpenPage>(zm->getService ? zm->getService("zerom.panel.v1") : nullptr); }
static void showList(void *) { if (OpenPage open = opener()) open(&list.page); }
static void showCard(void *) { if (OpenPage open = opener()) open(&card.page); }

// The page of a station at work: what goes in, a bar, what lies ready. The loader draws it (panelWork), the rows are its data.
enum { WORK_ROWS = 5 };
static struct WorkPage { void *level; Pos at; int dish, side, hold; const char *note; char title[48], text[2][WORK_ROWS][96]; Entry rows[WORK_ROWS]; Tab page; } work;
static void showWorkPage(void *) { if (OpenPage open = opener()) open(&work.page); }
static void closePage(void *) { if (OpenPage open = opener()) open(nullptr); }
static void takeTask(void *);
static void stopTask(void *);
static void listTask(void *);
static void toCard(void *arg);
static void take(void *) { zm->runOnServerTick(takeTask,nullptr); }
static void stop(void *) { zm->runOnServerTick(stopTask,nullptr); }
static void toList(void *) { zm->runOnServerTick(listTask,nullptr); }
static void showWork(const Pos &p, const char *note, bool open)  // open: bring it up. Otherwise it only keeps the numbers of an open page fresh
{
    if (open) { work.level = list.level; work.at = p; work.hold = 0; }
    else if (!work.level || p.x != work.at.x || p.y != work.at.y || p.z != work.at.z) return;
    Job *j = jobAt(work.level,p);
    const dish::Tray *t = trayAt(work.level,p);
    if (open && !j && !t) return;
    if (note) { work.note = note; work.hold = 3 * BEATS; }       // long enough to read while the bar goes on
    else if (work.hold > 0) { --work.hold; note = work.note; }
    const int was = work.dish;
    if (j) work.dish = j->dish;
    else if (t) work.dish = dish::indexOf(t->item);
    if (work.dish < 0 || work.dish >= dish::COUNT) return;
    const dish::Dish &e = dish::LIST[work.dish];
    char (*text)[96] = work.text[work.side ^= 1];                // the page in sight is read by another thread: write into the other half
    char *to = pagePicture(text[0],t ? t->item : dish::itemAt(work.dish),0,!t);
    if (t) sceClibSnprintf(to,16,"%d",t->count);
    sceClibSnprintf(text[1],96,"%s",j ? "Stop" : "Make more");
    sceClibSnprintf(text[2],96,"Back");
    to = text[3];
    *to++ = PAGE_WORK;
    for (const auto &q : e.in) if (q.count) { to = pagePicture(to,dish::pictureItem(q.item),0,0); to += sceClibSnprintf(to,8,"%d",q.count); }
    const int one = dish::secondsOf(e.station) * BEATS, left = j ? j->left * one - j->beats : 0;
    if (j) sceClibSnprintf(to,40,"\t%d\t%d s\t%d / %d",j->beats * 100 / one,(left + BEATS - 1) / BEATS,j->all - j->left + 1,j->all);
    else sceClibSnprintf(to,40,"\t%d\t%s\t",t ? 100 : 0,t ? "Ready" : "");
    sceClibSnprintf(text[4],96,"%s",note ? note : e.name);
    static const EntryFunction does[WORK_ROWS] = {take,nullptr,toList,nullptr,nullptr};
    for (int i = 0; i < WORK_ROWS; ++i) work.rows[i] = {text[i],does[i],nullptr,false,false};
    work.rows[1] = {text[1],j ? stop : toCard,reinterpret_cast<void *>(uintptr_t(work.dish)),false,false};
    if (!open) return;
    sceClibSnprintf(work.title,sizeof work.title,"%s",dish::stationName(e.station));
    work.page = {work.title,work.rows,WORK_ROWS,was == work.dish ? work.page.current_selected_entry : 0};
    zm->runOnMainThread(showWorkPage,nullptr);
}
static void takeTask(void *)
{
    void *player = zm->Server;
    dish::Tray *t = player && nearBy(player,work.level,work.at) ? trayAt(work.level,work.at) : nullptr;
    if (!t) return;
    const int got = intoBag(player,dish::itemOf(t->item),t->count);
    t->count -= got;
    work.hold = 0;                                               // an old note goes
    if (got) soundAt(work.level,work.at,SOUND_POP,0.3f,1.4f);
    showWork(work.at,t->count > 0 ? "Your bag is full. The rest stays here." : nullptr,false);
}
static void stopTask(void *)
{
    Job *j = zm->Server ? jobAt(work.level,work.at) : nullptr;
    if (!j) return;
    j->player = nullptr;
    rest(work.level,work.at);
    showWork(work.at,"Stopped. Nothing more was used up.",false);
}
static void refuse(void *player, const char *why) { zm->runOnMainThread(closePage,nullptr); tell(player,why); }

static void startTask(void *arg)
{
    const int d = int(uintptr_t(arg)) & 255, times = int(uintptr_t(arg)) >> 8;
    void *player = zm->Server, *level = list.level;
    if (!player || d >= dish::COUNT || !nearBy(player,level,list.at) || dish::stationOf(dataAt(level,list.at)) != dish::LIST[d].station) return;
    if (jobAt(level,list.at)) { showWork(list.at,"One thing at a time. This is still on.",true); return; }
    if (!hot(level,list.at,list.station)) { refuse(player,dish::coldText(list.station)); return; }
    if (trays.room(list.at.x,list.at.y,list.at.z,field<int>(player,PLAYER_DIM),dish::itemAt(d)) < times * dish::LIST[d].makes) {
        if (trayAt(level,list.at)) showWork(list.at,"Take what is ready first.",true);
        else refuse(player,"Too many stations hold something. Empty one first.");
        return;
    }
    for (auto &j : jobs) if (!j.player || j.player != player) {
        j = {player,level,list.at,d,times,0,times};
        glow(level,list.at,true);
        wake(level,list.at);
        LOG("%d x %s on the %s",times,dish::LIST[d].name,dish::stationName(list.station));
        work.dish = -1;
        showWork(list.at,nullptr,true);
        return;
    }
    refuse(player,"All your stations are busy.");
}
static void start(void *arg) { zm->runOnServerTick(startTask,arg); }        // rows run on the input thread
static void cardTask(void *arg)
{
    const int d = int(uintptr_t(arg));
    void *player = zm->Server;
    if (!player || d < 0 || d >= dish::COUNT || field<void *>(player,PLAYER_LEVEL) != list.level) return;
    countStock(player);
    const dish::Dish &e = dish::LIST[d];
    int n = 0;
    auto row = [&](ZeroMTask task, uintptr_t value) { card.rows[n] = {card.text[n],task,reinterpret_cast<void *>(value),false,false}; ++n; };
    const int ready = pantry.times(d), many = ready > 8 ? 8 : ready;
    const bool here = list.station == e.station;
    if (here && ready) {
        sceClibSnprintf(pagePicture(card.text[n],dish::itemAt(d),0,0),sizeof card.text[n] - 4,"Make %d\t%d s",e.makes,dish::secondsOf(e.station));
        row(start,uintptr_t(d | 1 << 8));
        if (many > 1) {
            sceClibSnprintf(pagePicture(card.text[n],dish::itemAt(d),0,0),sizeof card.text[n] - 4,"Make %d\t%d s",many * e.makes,many * dish::secondsOf(e.station));
            row(start,uintptr_t(d | many << 8));
        }
    }
    sceClibSnprintf(card.text[n],sizeof card.text[n],"Back");
    row(toList,0);
    int side = 0;
    for (const auto &p : e.in) if (p.count) {                   // two in a row, with their names
        char *to = card.text[n], *end = to + sizeof card.text[n];
        if (side) while (*to) ++to;
        if (side) *to++ = '\t';
        to = dish::partPicture(pantry,p,to,end,sceClibSnprintf);
        sceClibSnprintf(to,size_t(end - to),"%s%s",to[-1] >= '0' && to[-1] <= '9' && (p.count > 1 || pantry.have(p.item) < p.count) ? " " : "",dish::partName(p.item));
        side ^= 1;
        if (!side) row(nullptr,0);
    }
    if (side) row(nullptr,0);
    if (!here && e.station != dish::NONE) { sceClibSnprintf(pagePicture(card.text[n],dish::STATION_PICTURE + e.station,0,0),sizeof card.text[n] - 4,"%s",dish::stationName(e.station)); row(nullptr,0); }
    { dish::effectRow(d,card.text[n],sizeof card.text[n],sceClibSnprintf); row(nullptr,0); }
    sceClibSnprintf(card.title,sizeof card.title,"%s",e.name);
    card.dish = d;
    card.page = {card.title,card.rows,n,0};
    zm->runOnMainThread(showCard,nullptr);
}
static void toCard(void *arg) { zm->runOnServerTick(cardTask,arg); }
static void workTask(void *) { showWork(list.at,nullptr,true); }
static void toWork(void *) { zm->runOnServerTick(workTask,nullptr); }
static void toMetal(void *arg) { list.metal = int(uintptr_t(arg)) - 1; zm->runOnServerTick(listTask,nullptr); }        // 0: back to all metals
static void listTask(void *)
{
    void *player = zm->Server;
    if (!player || field<void *>(player,PLAYER_LEVEL) != list.level) return;
    countStock(player);
    int sorted[dish::COUNT], found = dish::order(pantry,list.station,sorted), n = 0, ready = 0;
    auto add = [&](ZeroMTask task, int value) { list.rows[n] = {list.text[n],task,reinterpret_cast<void *>(uintptr_t(value)),false,false}; ++n; };
    const bool melts = list.station == dish::SMELTERY;
    if (list.station != dish::NONE) {                           // back to what is on, or ready
        const Job *j = jobAt(list.level,list.at);
        const dish::Tray *t = trayAt(list.level,list.at);
        if (j || t) { sceClibSnprintf(pagePicture(list.text[n],t ? t->item : dish::itemAt(j->dish),0,0),90,"%s\t%s",dish::LIST[t ? dish::indexOf(t->item) : j->dish].name,t ? "Ready to take" : "Working"); add(toWork,0); }
    }
    if (melts && list.metal < 0) for (int have = 1; have >= 0; --have) for (int m = 0; m < tinker::METAL_COUNT; ++m) {      // what you carry comes first
        const int ingots = pantry.have(tinker::METALS[m].ingot);
        if ((ingots > 0) != bool(have)) continue;
        dish::metalText(m,ingots,list.text[n],sizeof list.text[n],sceClibSnprintf);
        add(toMetal,m + 1);
    }
    for (int i = 0; i < found; ++i) {
        const int item = dish::itemAt(sorted[i]);
        if (melts && (tinker::isPart(item) ? tinker::metalOf(item) : -1) != list.metal) continue;       // the first page has the alloys
        dish::rowText(pantry,sorted[i],list.text[n],sizeof list.text[n],sceClibSnprintf);
        add(toCard,sorted[i]);
        ready += pantry.times(sorted[i]) > 0;
    }
    if (melts && list.metal >= 0) { sceClibSnprintf(list.text[n],sizeof list.text[n],"Back"); add(toMetal,0); }
    if (list.station != dish::NONE && !hot(list.level,list.at,list.station)) {
        sceClibSnprintf(pagePicture(list.text[n],list.station == dish::POT ? dish::STATION_PICTURE + dish::STOVE : int(dish::LAVA_BUCKET),0,0),sizeof list.text[n] - 4,"%s",dish::coldText(list.station));
        list.rows[n] = {list.text[n],nullptr,nullptr,false,false};
        ++n;
    }
    sceClibSnprintf(list.title,sizeof list.title,"%s",list.station == dish::NONE ? "Cookbook" : list.metal >= 0 ? tinker::METALS[list.metal].name : dish::stationName(list.station));
    list.page = {list.title,list.rows,n,0};
    zm->runOnMainThread(showList,nullptr);
    LOG("%s: %d dishes, %d ready, storage %s",list.title,n,ready,linked ? "linked" : "not in reach");
}
static void openForge();                        // forge.inc
static void openFor(void *player, void *level, const Pos &p, int station)
{
    if (!opener()) { tell(player,"This needs all matching Workshop files."); return; }
    if (player != zm->Server) { tell(player,"Only the host can use this."); return; }
    spillLost(player);
    list.level = level; list.at = p; list.station = station; list.metal = -1;
    if (station == dish::FORGE) openForge();
    else if (station != dish::NONE && (jobAt(level,p) || trayAt(level,p))) { work.dish = -1; showWork(p,nullptr,true); }
    else listTask(nullptr);
}

// ---- the block ----
static void eatFrom(void *level, void *player, const Pos &p, int data)      // one slice of a pizza
{
    const int left = dish::slicesOf(data) - 1;
    setAt(level,p,left ? dish::BLOCK << 4 | (data + 1) : 0);
    drop(level,feet(player),dish::sliceItem(data),0,1);
    soundAt(level,p,SOUND_POP,0.3f,0.9f);
}
static bool use(void *, void *level, const Pos *pos, void *state, void **player, int hand, void *, float, float, float, bool test)
{
    if (test) return false;
    if (!level || field<bool>(level,crops::LEVEL_CLIENT) || !player || !*player || hand) return true;
    const int data = dish::dataOf(keyOf(state)), station = dish::stationOf(data);
    const Pos p = *pos;
    if (dish::isPizza(data)) eatFrom(level,*player,p,data);
    else if (station != dish::NONE) {
        if (!jobAt(level,p)) rest(level,p);
        openFor(*player,level,p,station);
    }
    return true;
}
static void onPlace(void *, void *level, const Pos *pos, void *state)
{
    const int now = dish::dataOf(keyOf(state));
    if (!level || field<bool>(level,crops::LEVEL_CLIENT) || (now != dish::V_STOVE && now != dish::V_SMELTER) || !nearBy(zm->Server,level,*pos)) return;
    const int turn = dish::stoveFacing(field<float>(zm->Server,PLAYER_YAW)) - dish::V_STOVE;
    const Pos p = *pos;
    if (turn) setAt(level,p,dish::keyOfData(now + turn));
}
static int itemOfData(int data) { return dish::blockItem(dish::keyOfData(data) >> 4); }
static int auxOfData(int data) { return dish::keyOfData(dish::wholeOf(data)) & 15; }
static void spawnResources(void *, void *level, const Pos *pos, void *state, float chance, int)
{
    if (field<bool>(level,crops::LEVEL_CLIENT)) return;
    if (dish::Tray *t = trayAt(level,*pos)) spill(level,*t);
    if (chance < 1 && crops::roll(field<void *>(level,crops::LEVEL_RANDOM),100) >= int(chance * 100)) return;       // blown up
    const int data = dish::dataOf(keyOf(state));
    if (data == dish::V_COUNT || data >= dish::V_END) return;
    if (dish::isPizza(data) && dish::slicesOf(data) < dish::SLICES) drop(level,*pos,dish::sliceItem(data),0,dish::slicesOf(data));
    else drop(level,*pos,itemOfData(data),auxOfData(data),1);
}
static void clone(Shared *out, void *, void *, const Pos *, void *state)
{
    out->ptr = out->ctrl = nullptr;
    const int data = dish::dataOf(keyOf(state));
    makeStack(out,itemOfData(data),1,auxOfData(data));
}
static int dropAux(void *, void *state) { return auxOfData(dish::dataOf(keyOf(state))); }
static void silkItem(Shared *out, void *, void *state)          // Silk Touch: no half pizza, no turned stove
{
    out->ptr = out->ctrl = nullptr;
    const int data = dish::dataOf(keyOf(state));
    if (dish::isPizza(data) && dish::slicesOf(data) < dish::SLICES) makeStack(out,dish::sliceItem(data),dish::slicesOf(data),0);
    else makeStack(out,itemOfData(data),1,auxOfData(data));
}
struct Bounds { double x0, y0, z0, x1, y1, z1; };
static Bounds hulls[dish::V_END + 7];
static int dataOf(void *state) { const int d = state ? dish::dataOf(keyOf(state)) : 0; return d < 0 ? 0 : d; }
static const void *shape(void *, void *state, void *, const Pos *) { return &hulls[dataOf(state)]; }
static bool solid(void *, void *state) { const int d = dataOf(state); return dish::isStove(d) || d >= dish::V_FORGE; }
static void icons(void *, void *registry)
{
    for (int i = 0; i < dish::PICTURES; ++i) {
        char16_t name[40];
        crops::wide(name,"zerom_k_",dish::PICTURE_NAMES[i]);
        GameString text(name);
        sprites[i] = method<void *(*)(void *, GameWString *)>(registry,2)(registry,&text.s);
    }
}
static void *texture(void *, void *face, void *state)
{
    void **sides = static_cast<void **>(gameData(DIRECTIONS));
    int f = 2;
    for (int i = 0; i < 6; ++i) if (sides[i] == face) f = i;
    return sprites[dish::pictureOf(dataOf(state),f)];
}
// The same box drawing as the pipes and Waystones: PipezMod/src/pipe_render.inc.
static bool render(void *r, void *state, const Pos *pos, void *actual, void *entity)
{
    const int key = state ? keyOf(state) : 0;
    if (key >> 4 != dish::BLOCK || dish::isStove(key & 15) || !field<void *>(r,4) || field<bool>(r,0x2C))
        return ZEROM_NEXT(render,renderRef,r,state,pos,actual,entity);
    struct Shape { float v[6]; };
    Shape &now = field<Shape>(r,0x14);
    const Shape saved = now;
    const bool outside = field<bool>(r,0x2D), all = field<bool>(r,0x11);
    field<bool>(r,0x11) = field<bool>(r,0x2D) = true;
    auto draw = gameFn<bool (*)(void *, void *, const Pos *)>(RENDER_BOX);
    dish::Box b[8];
    bool any = false;
    for (int i = 0, n = dish::boxesOf(key & 15,b); i < n; ++i) {
        now = {{b[i].x0 / 16.0f,b[i].x1 / 16.0f,b[i].y0 / 16.0f,b[i].y1 / 16.0f,b[i].z0 / 16.0f,b[i].z1 / 16.0f}};
        any |= draw(r,state,pos);
    }
    now = saved;
    field<bool>(r,0x11) = all;
    field<bool>(r,0x2D) = outside;
    return any;
}
static int status(void *level, int x, int y, int z, int, char *out, int size)       // the line under the block's name
{
    const Pos p = {x,y,z};
    const int data = dataAt(level,p);
    if (dish::isPizza(data)) { sceClibSnprintf(out,size,dish::slicesOf(data) == 1 ? "1 slice" : "%d slices",dish::slicesOf(data)); return STATUS_INFO; }
    if (Job *j = data < 0 ? nullptr : jobAt(level,p)) {
        const int all = dish::secondsOf(dish::LIST[j->dish].station) * BEATS;
        sceClibSnprintf(out,size,"%.25s %d%%",dish::LIST[j->dish].name,j->beats * 100 / all);
        return STATUS_GOOD;
    }
    if (const dish::Tray *t = data < 0 ? nullptr : trayAt(level,p)) { sceClibSnprintf(out,size,"%d ready to take",t->count); return STATUS_GOOD; }
    if (data == dish::V_POT && !hot(level,p,dish::POT)) { sceClibSnprintf(out,size,"Cold, needs heat below"); return STATUS_WAIT; }
    if (dish::isSmelter(data) && !hot(level,p,dish::SMELTERY)) { sceClibSnprintf(out,size,"Cold, needs lava below"); return STATUS_WAIT; }
    return STATUS_NONE;
}

// ---- the cookbook ----
static void **bookTable;
static bool canRead() { return true; }          // lets the game offer "Use"
static void readBook(int *out, void *self, void *level, void **player, int hand)
{
    reinterpret_cast<void (*)(int *, void *, void *, void **, int)>(itemVtable()[8])(out,self,level,player,hand);
    out[0] = 0;
    if (level && !field<bool>(level,crops::LEVEL_CLIENT) && player && *player) openFor(*player,level,feet(*player),dish::NONE);
}

// ---- making them ----
static int auxOf(void **stack) { return stack && *stack ? field<int>(*stack,STACK_AUX) : 0; }
static uint32_t nameMapper(void **stack) { return crops::blockName(dish::wholeOf(auxOf(stack))); }
static uint32_t descMapper(void **stack) { return nameMapper(stack) + 1; }

static uint32_t forgeName(void **stack) { return crops::blockName(crops::FORGE_NAMES + (auxOf(stack) ? 1 : 0)); }
static uint32_t forgeDesc(void **stack) { return forgeName(stack) + 1; }
static bool makeBlock(void *&block, int id, const char16_t *title, void *names, void *descriptions, float hardness)
{
    block = gameNew(CLAY_SIZE);
    if (!block) return false;
    sceClibMemset(block,0,CLAY_SIZE);
    gameFn<void *(*)(void *)>(CLAY_CTOR)(block);
    if (!table) table = copyVtable(static_cast<void **>(gameText(CLAY_TABLE)) + 2,BLOCK_SLOTS);
    if (!table) return false;
    for (int i = 0; i < int(sizeof hulls / sizeof *hulls); ++i) {
        const dish::Box b = dish::hull(dish::wholeOf(i));       // a pizza stays as easy to hit as at the start
        hulls[i] = {b.x0 / 16.0,b.y0 / 16.0,b.z0 / 16.0,b.x1 / 16.0,b.y1 / 16.0,b.z1 / 16.0};
    }
    field<void **>(block,0) = table;
    table[crops::SHAPE] = reinterpret_cast<void *>(shape);
    table[SOLID] = reinterpret_cast<void *>(solid);
    table[crops::TICK] = reinterpret_cast<void *>(tick);
    table[ON_PLACE] = reinterpret_cast<void *>(onPlace);
    table[crops::SPAWN_RESOURCES] = reinterpret_cast<void *>(spawnResources);
    table[USE] = reinterpret_cast<void *>(use);
    table[74] = reinterpret_cast<void *>(dropAux);
    table[103] = reinterpret_cast<void *>(silkItem);
    table[crops::CLONE] = reinterpret_cast<void *>(clone);
    table[crops::ICONS] = reinterpret_cast<void *>(icons);
    table[crops::TEXTURE] = reinterpret_cast<void *>(texture);
    gameFn<void *(*)(void *, float)>(SET_DESTROY_TIME)(block,hardness);
    gameFn<void *(*)(void *, float)>(SET_EXPLODEABLE)(block,3.0f);
    {
        GameString name(title);
        gameFn<void (*)(int, GameWString *, void *)>(crops::REGISTER_BLOCK)(wsids::gameBlock(id),&name.s,block);
    }
    if (!crops::registerStates(block,id)) LOG("block %d has missing variants",id);
    field<bool>(block,NEIGHBOR_LIGHT) = true;
    void *item = gameNew(MULTI_ITEM_SIZE);
    if (!item) return false;
    gameFn<void *(*)(void *, void *, void *, void *, void *)>(MULTI_ITEM)(item,block,block,static_cast<char *>(gameText(NAME_MAPPER)) + 1,
                                                                          static_cast<char *>(gameText(DESC_MAPPER)) + 1);
    field<void *>(item,0x7C) = names;
    field<void *>(item,0x80) = descriptions;
    gameFn<void (*)(void *, void *)>(REGISTER_BLOCK_ITEM)(block,item);
    return itemById(dish::blockItem(id)) != nullptr;
}
static bool makeItem(int id, const char *name, const dish::Dish *food)
{
    void *item;
    if (food && food->hunger) {
        item = gameNew(0x90);
        if (!item) return false;
        sceClibMemset(item,0,0x90);
        gameFn<void *(*)(void *, int, float, bool)>(crops::FOOD_CTOR)(item,food->hunger,food->saturation,false);
        if (food->effect) field<bool>(item,FOOD_ALWAYS) = true;         // a full player may still want what it does
    } else item = newItem();
    if (!item) return false;
    char16_t icon[40];
    crops::wide(icon,"zerom_",name);
    setIconName(item,icon);
    field<uint32_t>(item,ITEM_DESC_ID) = crops::nameOf(id);
    field<uint32_t>(item,ITEM_USE_DESC_ID) = crops::nameOf(id) + 1;
    return registerItem(id,icon,item);
}
static void *stackOf(void *item, int count, int aux)
{
    void *s = gameNew(crops::STACK_SIZE);
    if (s) gameFn<void *(*)(void *, void *, int, int)>(crops::STACK_CTOR)(s,item,count,aux);
    return s;
}
// The Food tab has no free column. Golden apples and carrots share the first one, which scrolls: ours join them.
// Without a type there they go to the crafting table and furnace in Structures, as our machines do.
static void addRecipes()
{
    typedef void (*Add)(void *, void *, const char16_t *, ...);
    void *recipes = *static_cast<void **>(gameData(RECIPES)), *item = itemById(dish::blockItem(dish::BLOCK));
    void *iron = itemById(265), *bowl = itemById(281), *brick = itemById(336), *apple = itemById(322), *book = itemById(340), *wheat = itemById(dish::WHEAT);
    void *planks = stateOf(5 << 4), *furnace = stateOf(61 << 4 | 2);
    if (!recipes || !item || !iron || !bowl || !brick || !apple || !book || !wheat || !planks || !furnace) { LOG("kitchen: recipes not added"); return; }
    auto blockOf = [](void *state) { return method<void *(*)(void *)>(state,STATE_BLOCK)(state); };
    const Add shaped = gameFn<Add>(ADD_SHAPED);
    const int own = field<int>(apple,ITEM_BASE_TYPE), column = own ? own : 30, tab = own ? 'F' : 'S';
    shaped(recipes,stackOf(item,1,dish::V_BOARD),u"sscictgb",u"I ",u"PP",(int)u'I',iron,(int)u'P',blockOf(planks),tab,column);
    shaped(recipes,stackOf(item,1,dish::V_POT),u"sscicigb",u"IBI",u" I ",(int)u'I',iron,(int)u'B',bowl,tab,column);
    shaped(recipes,stackOf(item,1,dish::V_STOVE),u"sscictgb",u"BBB",u"BFB",(int)u'B',brick,(int)u'F',blockOf(furnace),tab,column);
    if (cookbook) shaped(recipes,stackOf(cookbook,1,0),u"scicigb",u"WB",(int)u'W',wheat,(int)u'B',book,tab,column);
    // The two for tools stand under the pickaxes. Not beside the machines: a column shows 48 recipes, and that one has 47.
    void *forge = itemById(dish::blockItem(ZM_BLOCK_FORGE)), *bucket = itemById(325), *pick = itemById(278);
    const int picks = pick ? field<int>(pick,ITEM_BASE_TYPE) : 0;
    if (forge && bucket && picks) {
        shaped(recipes,stackOf(forge,1,1),u"ssscicigb",u"BBB",u"BUB",u"BBB",(int)u'B',brick,(int)u'U',bucket,'T',picks);
        shaped(recipes,stackOf(forge,1,0),u"sscictgb",u"III",u"PPP",(int)u'I',iron,(int)u'P',blockOf(planks),'T',picks);
        LOG("forge: 2 crafting recipes under the pickaxes, column type %d",picks);
    }
    gameFn<void (*)(void *)>(BUILD_LISTS)(recipes);
    LOG("kitchen: 4 crafting recipes in tab %c, column type %d",tab,column);
}
static bool ready;
static void create()
{
    if (itemById(dish::FIRST) || !makeBlock(block,dish::BLOCK,u"zerom_kitchen",reinterpret_cast<void *>(nameMapper),reinterpret_cast<void *>(descMapper),0.6f)) return;
    if (!makeBlock(forgeBlock,ZM_BLOCK_FORGE,u"zerom_forge",reinterpret_cast<void *>(forgeName),reinterpret_cast<void *>(forgeDesc),2.0f)) LOG("no Tool Forge");
    int made = 0, wanted = 0;
    for (int d = 0; d < dish::COUNT; ++d) {
        if (dish::itemOf(dish::itemAt(d)).id != dish::itemAt(d)) continue;
        ++wanted; made += makeItem(dish::itemAt(d),dish::LIST[d].id,&dish::LIST[d]);
    }
    ++wanted; made += makeItem(dish::COOKBOOK,"cookbook",nullptr);
    cookbook = itemById(dish::COOKBOOK);
    if (cookbook && (bookTable = copyVtable(itemVtable(),ITEM_VTABLE_SLOTS))) {
        bookTable[7] = reinterpret_cast<void *>(canRead);
        bookTable[8] = reinterpret_cast<void *>(readBook);
        field<void **>(cookbook,0) = bookTable;
        field<int>(cookbook,ITEM_MAX_STACK) = 1;
    }
    ready = made == wanted;
    LOG("kitchen: %d of %d items",made,wanted);
    addRecipes();
}
static void creative()
{
    if (!ready) return;
    void *item = itemById(dish::blockItem(dish::BLOCK));
    int effects = 0;
    for (int d = 0; d < dish::COUNT; ++d) {
        const dish::Dish &e = dish::LIST[d];
        const dish::Key k = dish::itemOf(dish::itemAt(d));
        creativeAdd(e.station == dish::SMELTERY ? CREATIVE_MATERIALS : CREATIVE_FOOD,itemById(k.id),k.aux);
        void *kind = e.effect ? *static_cast<void **>(gameData(EFFECT_LIST + e.effect * 4)) : nullptr, *food = kind ? itemById(k.id) : nullptr;
        void *effect = food ? gameNew(0x14) : nullptr;
        if (!effect) continue;
        gameFn<void (*)(void *, void *, int, int, int, int)>(EFFECT_CTOR)(effect,kind,e.seconds * 20,0,false,true);
        field<void *>(food,FOOD_EFFECT) = effect;
        field<float>(food,FOOD_CHANCE) = 2.0f;
        ++effects;
    }
    static const int PLACED[] = {dish::V_BOARD,dish::V_POT,dish::V_STOVE};
    for (int v : PLACED) creativeAdd(CREATIVE_DECORATION,item,v);
    if (cookbook) creativeAdd(CREATIVE_TOOLS,cookbook);
    for (int v = 0; v < 2; ++v) if (void *forge = itemById(dish::blockItem(ZM_BLOCK_FORGE))) creativeAdd(CREATIVE_DECORATION,forge,v);
    LOG("kitchen: %d dishes do something",effects);
}
static void readAnywhere(void *)
{
    void *player = zm->Server, *level = player ? field<void *>(player,PLAYER_LEVEL) : nullptr;
    if (level) openFor(player,level,feet(player),dish::NONE);
}
static void openCookbook() { zm->runOnServerTick(readAnywhere,nullptr); }      // from the loader's Home page
static void install()
{
    if (zm->registerService) zm->registerService("kitchen.cookbook.v1",reinterpret_cast<void *>(openCookbook));
    saveRef = zm->hookGameFunction(SAVE_PLAYER,reinterpret_cast<const void *>(savePlayer));
    loadRef = zm->hookGameFunction(LOAD_PLAYER,reinterpret_cast<const void *>(loadPlayer));
    renderRef = zm->hookGameFunction(RENDER,reinterpret_cast<const void *>(render));
    if (zm->registerService) zm->registerService(BLOCK_STATUS_KITCHEN,reinterpret_cast<void *>(status));
}
}
