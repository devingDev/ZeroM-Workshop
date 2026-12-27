// Going there and coming back: the rocket and its page, dreams, the red door, gifts and what the keepsakes do.
#include "dream.h"
#include "../../common/include/container_slots.h"
#include "../../common/include/page_pictures.h"
#include "../../common/include/waystones.h"
namespace beyond {
static void *saveRef, *loadRef, *stepRef, *fallRef;
static Memory memory = {0,-1,0,0,0,0,{0},{0},0,{0}};
static int landed;                       // the place of a freshly loaded player, until the first tick
static struct { void *player; int asleep, slept, launch, to, dream; Pos rocket; } now;
static struct { int wait, check, soft, goal; volatile int hold, settled; double x, y, z, low; } leap;      // a jump, kept when the game makes a new player for a dimension
enum { SETTLE = 6, HOLD_TICKS = 60 };                     // ticks between a change of dimension and the jump inside it: the client follows first

// ---- saved with the player ----
static const char16_t *const KEYS[Memory::WORDS] = {u"Zm.HomX",u"Zm.HomY",u"Zm.HomZ",u"Zm.HomD",u"Zm.Drm",u"Zm.At",u"Zm.Wrk",u"Zm.Rui",u"Zm.Fnd",u"Zm.Lai"};
static void savePlayer(void *player, void *tag)
{
    ZEROM_NEXT(savePlayer,saveRef,player,tag);
    if (!tag || !player || (zm->Server && player != zm->Server)) return;
    memory.at = placeOf(player);
    const int *w = &memory.x;
    for (int i = 0; i < Memory::WORDS; ++i) { GameString key(KEYS[i]); gameFn<void (*)(void *, GameWString *, int)>(TAG_PUT_INT)(tag,&key.s,w[i]); }
}
static void loadPlayer(void *player, void *tag)
{
    memory.clear();
    int *w = &memory.x;
    for (int i = 0; tag && i < Memory::WORDS; ++i) {
        GameString key(KEYS[i]);
        if (void *value = gameFn<void *(*)(void *, GameWString *)>(TAG_GET)(tag,&key.s)) w[i] = field<int>(value,4);
    }
    if (memory.y < -1 || memory.y > 255) memory.y = -1;
    if (memory.at < 0 || memory.at >= PLACES) memory.at = 0;
    landed = memory.at;
    openArea(landed);                    // before the game reads the position: it moves everyone outside its areas to the dragon's island. A world left on the Moon may have been open before
    ZEROM_NEXT(loadPlayer,loadRef,player,tag);
}

// ---- the bag ----
static int inBag(void *player, int item)
{
    void *bag = field<void *>(player,PLAYER_BAG);
    int n = 0;
    for (int i = 0; bag && i < 36; ++i) {
        Shared s = {nullptr,nullptr,{0,0}};
        method<void (*)(Shared *, void *, unsigned)>(bag,C_GET_ITEM)(&s,bag,unsigned(i));
        if (s.ptr && field<void *>(s.ptr,STACK_ITEM) == itemById(item) && !field<void *>(s.ptr,STACK_TAG) && field<int>(s.ptr,STACK_COUNT) > 0) n += field<int>(s.ptr,STACK_COUNT);
        releaseStack(s);
    }
    return n;
}
static void takeFromBag(void *player, int item, int count)
{
    void *bag = field<void *>(player,PLAYER_BAG);
    for (int i = 0; bag && i < 36 && count > 0; ++i) {
        Shared s = {nullptr,nullptr,{0,0}};
        method<void (*)(Shared *, void *, unsigned)>(bag,C_GET_ITEM)(&s,bag,unsigned(i));
        const int have = s.ptr && field<void *>(s.ptr,STACK_ITEM) == itemById(item) && !field<void *>(s.ptr,STACK_TAG) ? field<int>(s.ptr,STACK_COUNT) : 0, n = have < count ? have : count;
        releaseStack(s);
        if (n <= 0) continue;
        Shared gone = {nullptr,nullptr,{0,0}};
        method<void (*)(Shared *, void *, unsigned, int)>(bag,C_REMOVE_ITEM)(&gone,bag,unsigned(i),n);
        releaseStack(gone);
        count -= n;
    }
}
static int held(void *player)
{
    void *bag = field<void *>(player,PLAYER_BAG);
    const int slot = bag ? field<int>(bag,BAG_SLOT) : -1;
    if (slot < 0 || slot > 8) return 0;
    Shared s = {nullptr,nullptr,{0,0}};
    method<void (*)(Shared *, void *, unsigned)>(bag,C_GET_ITEM)(&s,bag,unsigned(slot));
    void *item = s.ptr && field<int>(s.ptr,STACK_COUNT) > 0 ? field<void *>(s.ptr,STACK_ITEM) : nullptr;
    int id = 0;
    for (int i = CHEESE_SLICE; item && i < ITEM_END; ++i) if (itemById(i) == item) id = i;
    releaseStack(s);
    return id;
}

static bool gives(int key) { const int id = key >> 4; return waystone::replaceable(key) || id == 175 || id == 37 || id == 38; }      // grass and flowers make room
} // namespace beyond
#include "rays.inc"
#include "aliens.inc"
#include "gear.inc"
#include "sites.inc"
#include "warden.inc"
namespace beyond {
// ---- going ----
static int quiet;                        // our own trip: the next message about the End is left out
static void changeDimension(void *player, int to)
{
    const int from = field<int>(player,PLAYER_DIM);
    if (from == to) return;
    __atomic_store_n(&quiet,1,__ATOMIC_RELEASE);
    if (from == 1) {                     // the dragon's bar would stay on the screen at home
        void *level = field<void *>(player,PLAYER_LEVEL), *dimension = level ? field<void *>(level,LEVEL_DIMENSION) : nullptr;
        void *fight = dimension ? field<void *>(dimension,END_FIGHT) : nullptr, *bar = fight ? field<void *>(fight,0) : nullptr;
        Shared me = {player,nullptr,{0,0}};
        if (bar) gameFn<void (*)(void *, Shared *)>(BOSS_BAR_REMOVE)(bar,&me);
    }
    Shared moved = {nullptr,nullptr,{0,0}};
    gameFn<void (*)(Shared *, void *, int)>(CHANGE_DIMENSION)(&moved,player,to);
    // Out of the End the game expects its credits and a new player, so it leaves this one out of the new world.
    if (from == 1) {
        if (moved.ptr == player) method<bool (*)(void *, Shared *)>(field<void *>(player,PLAYER_LEVEL),LEVEL_ADD_ENTITY)(field<void *>(player,PLAYER_LEVEL),&moved);
        else LOG("no player came back from the End");
    }
    releaseStack(moved);
}
static void land(void *player)
{
    openArea(leap.goal);
    leap.hold = HOLD_TICKS;              // the client floats until the ground has been sent
    method<void (*)(void *, double, double, double)>(player,PLAYER_TELEPORT)(player,leap.x,leap.y,leap.z);
}
static void jump(void *player, int place, double x, double y, double z, double low, bool wait)     // low: whoever is below it has sunk into the ground
{
    leap.goal = place;
    leap.x = x; leap.y = y; leap.z = z; leap.low = low;
    leap.wait = wait ? SETTLE : 0;
    leap.check = 400;
    leap.soft = 200;                     // no fall counts for ten seconds
    leap.settled = 0;
    if (!wait) land(player);
}
static void arrive(void *player, int place, bool wait)          // from a little above
{
    const Spot c = centre(place);
    jump(player,place,c.x * 16 + 0.5,GROUND + 2.6,c.z * 16 + 0.5,place == POOLS ? POOL_FLOOR - 4 : GROUND + 0.9,wait);
}
static bool there(void *player)
{
    const double *p = where(player), dx = p[0] - leap.x, dz = p[2] - leap.z;
    return dx > -3 && dx < 3 && dz > -3 && dz < 3 && p[1] >= leap.low;
}
static void leapTick(void *player)      // a client that is still loading answers with its old place: say it again until it has arrived
{
    if (leap.soft) --leap.soft;
    if (leap.wait) { if (--leap.wait == 0) land(player); return; }
    if (!leap.check) return;
    if (leap.settled >= 10 && there(player)) { leap.check = 0; return; }
    if (--leap.check % 20 == 0) land(player);
}
static bool roomInEnd(void *player)      // worlds from the first versions have a small End without room for more
{
    void *level = field<void *>(player,PLAYER_LEVEL);
    if (field<int>(player,PLAYER_DIM) != 1) return true;
    void *dimension = level ? field<void *>(level,LEVEL_DIMENSION) : nullptr;
    return !dimension || field<bool>(dimension,NEW_END);
}
static void rememberHome(void *player)
{
    if (memory.away()) return;
    const Pos f = feet(player);
    memory.x = f.x; memory.y = f.y < 0 ? 0 : f.y; memory.z = f.z; memory.dim = field<int>(player,PLAYER_DIM);
}
static void goHome(void *player)
{
    if (!memory.away()) return;
    const Memory m = memory;
    const bool other = field<int>(player,PLAYER_DIM) != m.dim;
    if (other) {                         // our places lie outside the borders of the Overworld: a player who arrives there is never updated again
        // The game itself takes them times three into the Overworld and by three into the Nether, whose worlds are that much apart.
        double *p = where(player), scale = m.dim == 0 ? 1 / 3.0 : 3.0;
        p[0] = (m.x + 0.5) * scale; p[1] = m.y + 0.1; p[2] = (m.z + 0.5) * scale;
    }
    changeDimension(player,m.dim);
    jump(player,NOWHERE,m.x + 0.5,m.y + 0.1,m.z + 0.5,m.y - 0.6,other);
    memory.y = -1;
    now.dream = now.launch = 0;
    LOG("home again at %d %d %d, dimension %d",m.x,m.y,m.z,m.dim);
}
static void goTo(void *player, int place)
{
    rememberHome(player);
    openArea(place);
    const bool other = field<int>(player,PLAYER_DIM) != 1;
    changeDimension(player,1);
    if (!roomInEnd(player)) {
        goHome(player);
        tell(player,"This world is from an older version of the game. Its sky is too small for that.");
        return;
    }
    arrive(player,place,other);
    now.dream = isDream(place) ? DREAM_TICKS : 0;
    dreamClock = 0;
    LOG("arrived at place %d",place);
}

// ---- the rocket ----
static const uint32_t IS_CREATIVE = 0x72B;                       // flights are free there
typedef void (*OpenPage)(Tab *);
static struct { void *level; Pos at; char title[24], text[4][64]; Entry rows[4]; Tab page; } board;
static OpenPage opener() { return reinterpret_cast<OpenPage>(zm->getService ? zm->getService("zerom.panel.v1") : nullptr); }
static void showBoard(void *) { if (OpenPage open = opener()) open(&board.page); }
static bool beside(void *player, const Pos &p)
{
    const Pos f = feet(player);
    const int dx = f.x - p.x, dy = f.y - p.y, dz = f.z - p.z;
    return dx * dx + dy * dy + dz * dz < 64;
}
static void launch(void *arg)
{
    void *player = zm->Server;
    const int to = int(uintptr_t(arg));
    if (!player || now.launch || field<void *>(player,PLAYER_LEVEL) != board.level || !beside(player,board.at) || !isRocket(blockAt(board.level,board.at.x,board.at.y,board.at.z))) return;
    if (method<bool (*)(void *)>(player,PLAYER_RIDES)(player)) { tell(player,"Get off your mount first."); return; }
    Price price[PRICES];
    const int n = field<bool>(player,IS_CREATIVE) ? 0 : priceOf(to,memory.found & SHIELDED,price);
    for (int i = 0; i < n; ++i) if (inBag(player,price[i].item) < price[i].count) {
        tell(player,price[i].item == TITANIUM ? "Mars needs a heat shield: 8 Titanium from the Moon, only once." : price[i].item == CHEESE_SLICE ? "It is a long way to Mars. Take 4 Moon Cheese along." :
             price[i].count > 1 ? "Mars takes two Rocket Fuel." : "The rocket needs Rocket Fuel.");
        return;
    }
    for (int i = 0; i < n; ++i) takeFromBag(player,price[i].item,price[i].count);
    if (n == PRICES) memory.found |= SHIELDED;
    if (to) rememberHome(player);        // before the lift: home is on the ground
    now.launch = LAUNCH_TICKS; now.to = to; now.rocket = board.at;
}
static void pick(void *arg)              // rows run on the input thread
{
    if (OpenPage open = opener()) open(nullptr);
    zm->runOnServerTick(launch,arg);
}
static void openBoard(void *player, void *level, const Pos &foot)
{
    if (now.launch) return;
    if (player != zm->Server || !opener()) { tell(player,"Only the host can fly the rocket."); return; }
    static const char *const NAMES_OF[3] = {"Home","The Moon","Mars"};
    const int here = placeOf(player);
    int n = 0;
    board.level = level; board.at = foot;
    for (int to = NOWHERE; to <= MARS; ++to) {
        if (to == here) continue;
        char *text = board.text[n], *end = text + sizeof board.text[n], *at = pagePicture(text,FLIGHT_PICTURE + to,0,0);
        at += sceClibSnprintf(at,size_t(end - at),"%s",NAMES_OF[to]);
        Price price[PRICES];
        for (int i = 0, k = field<bool>(player,IS_CREATIVE) ? 0 : priceOf(to,memory.found & SHIELDED,price); i < k; ++i) {
            if (!i) *at++ = '\t';
            at = pagePicture(at,price[i].item,0,inBag(player,price[i].item) < price[i].count);
            at += sceClibSnprintf(at,size_t(end - at),"%d ",price[i].count);
        }
        board.rows[n] = {text,pick,reinterpret_cast<void *>(uintptr_t(to)),false,false};
        ++n;
    }
    sceClibSnprintf(board.title,sizeof board.title,"Rocket");
    board.page = {board.title,board.rows,n,0};
    zm->runOnMainThread(showBoard,nullptr);
}

// ---- using the things ----
static void homeTask(void *) { if (zm->Server) goHome(zm->Server); }
static void giftTask(void *arg)
{
    void *player = zm->Server;
    if (!player) return;
    const int place = int(uintptr_t(arg));
    if (memory.took(place) && inBag(player,keepsakeOf(place))) { tell(player,"The box is empty. You still have what was in it."); return; }
    memory.take(place);
    drop(field<void *>(player,PLAYER_LEVEL),feet(player),keepsakeOf(place),0,1);
    tell(player,ITEMS[keepsakeOf(place) - CHEESE_SLICE].text);
}
namespace torch { static void use(void *player, void *level, const Pos &p); }
static bool use(void *, void *level, const Pos *pos, void *state, void **player, int hand, void *, float, float, float, bool test)
{
    if (test) return false;
    if (!level || client(level) || !player || !*player || hand) return true;
    const Pos p = *pos;
    const int data = keyOf(state) & 15, place = placeOf(*player);
    if (keyOf(state) >> 4 == ZM_BLOCK_BEYOND_TALL && (data == CRATE || data == VAULT)) { setAt(level,p,0); openCrate(level,p,data == VAULT); }
    else if (isRocket(keyOf(state))) openBoard(*player,level,{p.x,p.y - (data - ROCKET_FOOT),p.z});
    else if (*player != zm->Server) return true;
    else if (keyOf(state) == tall(TORCH)) torch::use(*player,level,p);
    else if (keyOf(state) == tall(ALTAR)) warden::call(*player,level,p);
    else if (isDoor(keyOf(state)) && memory.away()) { soundAt(level,p,SOUND_WOOD,0.8f,0.6f); zm->runOnServerTick(homeTask,nullptr); }
    else if (data == GIFT && isDream(place)) { soundAt(level,p,SOUND_POP,0.5f,0.7f); setAt(level,p,0); zm->runOnServerTick(giftTask,reinterpret_cast<void *>(uintptr_t(place))); }
    return true;
}
static int placeRocket(void *, void **player, void *level, const Pos *pos, int, void *, float, float, float, bool test)
{
    if (test || !player || !*player || !level) return 0;
    if (client(level)) return 0;
    const Pos p = {pos->x,pos->y + (gives(blockAt(level,pos->x,pos->y,pos->z)) ? 0 : 1),pos->z};
    for (int i = 0; i < 3; ++i) if (p.y + i > 250 || !gives(blockAt(level,p.x,p.y + i,p.z))) { tell(*player,"A rocket needs three free blocks of height."); return 0; }
    for (int i = 0; i < 3; ++i) setAt(level,{p.x,p.y + i,p.z},tall(ROCKET_FOOT + i));
    soundAt(level,p,SOUND_WOOD,0.8f,0.7f);
    takeFromBag(*player,ROCKET,1);
    return 0;
}
static bool canUse() { return true; }
static void useKey(int *out, void *self, void *level, void **player, int hand)
{
    reinterpret_cast<void (*)(int *, void *, void *, void **, int)>(itemVtable()[ITEM_USE])(out,self,level,player,hand);
    out[0] = 0;
    if (!level || client(level) || !player || *player != zm->Server) return;
    // Away: back to where the journey began. At home: to the bed.
    if (memory.away()) { zm->runOnServerTick(homeTask,nullptr); return; }
    const Pos *bed = field<const Pos *>(*player,PLAYER_HOME);
    if (!bed) { tell(*player,"The key turns, but you have no bed to wake up in."); return; }
    memory.x = bed->x; memory.y = bed->y + 1; memory.z = bed->z; memory.dim = 0;
    zm->runOnServerTick(homeTask,nullptr);
}

// ---- every tick ----
static void startDream(void *player, int place)
{
    memory.night(place);
    goTo(player,place);
    tell(player,place == MEADOW ? "You are not awake." : place == POOLS ? "The water is warm. Nobody is here." : "You have been here before.");
}
static bool noDreams()                   // the switch in Extras, on without Extras
{
    static const bool *on;
    if (!on && zm->getService) on = static_cast<const bool *>(zm->getService("extras.dreams.v1"));
    return on && !__atomic_load_n(on,__ATOMIC_RELAXED);
}
static void tick(void *)
{
    void *player = zm->Server;
    if (!player) return;
    if (player != now.player) { sceClibMemset(&now,0,sizeof now); now.player = player; if (isDream(placeOf(player))) now.dream = DREAM_TICKS; }
    void *level = field<void *>(player,PLAYER_LEVEL);
    if (!level || !method<bool (*)(void *)>(player,PLAYER_ALIVE)(player)) { now.launch = 0; return; }
    leapTick(player);
    const int place = placeOf(player), dim = field<int>(player,PLAYER_DIM);
    if (dim != 1 && memory.away() && !now.launch) memory.y = -1;         // came back another way, or died there
    if (landed && dim == 1 && !place) { openArea(landed); arrive(player,landed,false); LOG("brought back to place %d",landed); }
    landed = 0;
    openArea(seatOf(place,leap.check > 0,leap.goal));
    if (place && !leap.wait && where(player)[1] < 20) arrive(player,place,false);   // who falls out of a dream lands in it again

    // A whole night slept through?
    const bool asleep = field<bool>(player,PLAYER_ASLEEP);
    if (now.asleep && !asleep && now.slept >= 95 && dim == 0 && !noDreams()) {
        const uint32_t luck = uint32_t(roll(field<void *>(level,LEVEL_RANDOM),1 << 20));
        if (dreams(luck,memory.without(),!memory.ever())) startDream(player,nextDream(memory.last()));
        else memory.night(0);
    }
    now.asleep = asleep;
    now.slept = asleep ? field<int>(player,PLAYER_SLEPT) : 0;

    if (now.launch) {
        const Pos r = now.rocket;
        if (now.launch == LAUNCH_TICKS || now.launch == LAUNCH_TICKS - 16 || now.launch == LAUNCH_TICKS - 32) tell(player,now.launch == LAUNCH_TICKS ? "3" : now.launch == LAUNCH_TICKS - 16 ? "2" : "1");
        if (now.launch < LAUNCH_TICKS - 32 && now.launch % 4 == 0) soundAt(level,r,SOUND_CRACKLE,1.6f,0.5f);
        if (--now.launch == 0) { const int to = now.to; if (to) { goTo(player,to); if (placeOf(player) == to || leap.goal == to) crashSomething(player,to); } else goHome(player); }
    }
    if (isDream(place)) {
        if (now.dream == WAKE_WARNING) tell(player,"It is getting lighter.");
        if (now.dream && --now.dream == 0) goHome(player);
    }
    static int beat;
    ++beat;
    if ((place == MOON || place == MARS) && beat % 60 == 0 && !leap.check) {      // nobody gets stranded: a broken rocket is there again
        const Spot c = centre(place);
        const Pos at = {c.x * 16 + 3,GROUND + 1,c.z * 16};
        const Pos f = feet(player);
        const int dx = f.x - at.x, dz = f.z - at.z;
        if ((dx || dz) && dx * dx + dz * dz < 1600) for (int i = 0; i < 3; ++i) if (blockAt(level,at.x,at.y + i,at.z) != tall(ROCKET_FOOT + i)) setAt(level,{at.x,at.y + i,at.z},tall(ROCKET_FOOT + i));
    }
    if (beat % 40 == 0 && held(player) == PAPER_EYE) {         // night vision, always a little longer than the next look
        give(player,NIGHT_VISION,300,0);
    }
    if (cooling) --cooling;
    if (beat % 40 == 1) gearTick(player,beat - 1);
    if ((place == MOON || place == MARS) && !leap.check) { sitesTick(player,level,place); if (beat % 10 == 3) aliens::tick(player,level,place); }
    if (place == MARS && !leap.check) warden::tick(player,level,beat);
}
static void step(void *player)           // the local player moves
{
    ZEROM_NEXT(step,stepRef,player);
    if (!player || player != zm->Player || !zm->Server) return;
    zm->runOnServerTick(tick,nullptr);
    showRays(field<void *>(player,PLAYER_LEVEL));
    static unsigned n;
    if (n++ % 5 == 0) myHeld = held(player);
    double &dy = field<double>(player,PLAYER_DY);
    ++dreamClock;
    if (now.launch && now.launch < LIFT_TICKS) { dy = 0.9; return; }
    if (leap.check && !leap.wait) leap.settled = there(player) ? leap.settled + 1 : 0;
    if (leap.hold) {
        --leap.hold;
        const Pos f = feet(player);
        if (there(player) && blockAt(field<void *>(player,PLAYER_LEVEL),f.x,floorOf(leap.low),f.z)) leap.hold = 0;
        else { if (dy < 0) dy = 0; return; }
    }
    if (field<uint8_t>(player,PLAYER_GROUND) || field<uint8_t>(player,PLAYER_FLYING)) return;
    const int place = placeOf(player);
    if (place == MOON) dy += 0.05;
    else if (place == MARS || place == MEADOW) dy += 0.03;
    if (myHeld == UMBRELLA && dy < -0.12) dy = -0.12;
}
static void *hurtRef;
static void startled(void *) { void *player = zm->Server; if (player && memory.away()) { goHome(player); gameFn<void (*)(void *, float)>(SET_HEALTH)(player,10); tell(player,"You wake up with a start."); } }
static void hurt(void *player, void *source, float amount)      // nobody dies in a dream: they wake up, with all their things
{
    if (player && player == zm->Server && memory.away() && isDream(placeOf(player)) && amount >= gameFn<float (*)(void *)>(GET_HEALTH)(player)) {
        zm->runOnServerTick(startled,nullptr);
        return;
    }
    ZEROM_NEXT(hurt,hurtRef,player,source,amount);
}
static void *chatRef;
static void chat(void *self, Shared *packet)     // nobody needs to read "has entered The End" on the Moon
{
    const int kind = packet && packet->ptr ? field<int>(packet->ptr,CHAT_KIND) : 0;
    if ((kind == CHAT_ENTERED_END || kind == CHAT_LEFT_END) && __atomic_exchange_n(&quiet,0,__ATOMIC_ACQ_REL)) return;
    ZEROM_NEXT(chat,chatRef,self,packet);
}
static void fall(void *player, float distance, float scale)
{
    if (player == zm->Server && (placeOf(player) || held(player) == UMBRELLA || now.launch || leap.soft || booted(player))) return;
    ZEROM_NEXT(fall,fallRef,player,distance,scale);
}
static void devGo(void *arg)              // "place N" from the PC: 0 home, 1 to 5 the places, 6 a third of the Warden's health, 7 a new wreck, 8 a new ruin, 9 the next night is a dream
{
    const int to = int(uintptr_t(arg));
    if (!zm->Server) return;
    if (to == 9) memory.nights = 0;
    else if (to == 6) { if (warden::fight.mob) strike(zm->Server,warden::fight.mob,PLAYER_SOURCE,99); }
    else if (to == 7 || to == 8) { const int here = placeOf(zm->Server); if (here == MOON || here == MARS) newSite(to == 8,here,luckOf(field<void *>(zm->Server,PLAYER_LEVEL))); }    // a wreck or a ruin
    else if (to >= MEADOW) startDream(zm->Server,to);
    else if (to) goTo(zm->Server,to);
    else goHome(zm->Server);
}
static void installTravel()
{
    aliens::install();
    warden::install();
    zm->registerImage(reinterpret_cast<const uint16_t *>(u"armor/zerom_gravity_1"),BOOTS_WORN,64,32);
    if (zm->registerService) zm->registerService("beyond.go.v1",reinterpret_cast<void *>(devGo));
    saveRef = zm->hookGameFunction(SAVE_PLAYER,reinterpret_cast<const void *>(savePlayer));
    loadRef = zm->hookGameFunction(LOAD_PLAYER,reinterpret_cast<const void *>(loadPlayer));
    stepRef = zm->hookGameFunction(AI_STEP,reinterpret_cast<const void *>(step));
    fallRef = zm->hookGameFunction(FALL_DAMAGE,reinterpret_cast<const void *>(fall));
    hurtRef = zm->hookGameFunction(ACTUALLY_HURT,reinterpret_cast<const void *>(hurt));
    chatRef = zm->hookGameFunction(HANDLE_CHAT,reinterpret_cast<const void *>(chat));
}
} // namespace beyond
