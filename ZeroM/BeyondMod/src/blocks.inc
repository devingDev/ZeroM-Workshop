// The two blocks: 16 kinds of ground, and the things with a shape of their own (red door, rocket, gift).
namespace beyond {
static void *ground, *shaped, **groundTable, **shapedTable, *sprites[BLOCK_PICTURES], *renderRef;
struct Bounds { double x0, y0, z0, x1, y1, z1; };
static Bounds hulls[16];
static void wide(char16_t (&out)[40], const char *a, const char *b)
{
    int n = 0;
    for (; *a && n < 39; ++a) out[n++] = char16_t((unsigned char)*a);
    for (; *b && n < 39; ++b) out[n++] = char16_t((unsigned char)*b);
    out[n] = 0;
}
static void icons(void *, void *registry)
{
    for (int i = 0; i < BLOCK_PICTURES; ++i) {
        char16_t name[40];
        wide(name,"zerom_b_",PICTURE_NAMES[i]);
        GameString text(name);
        sprites[i] = method<void *(*)(void *, GameWString *)>(registry,2)(registry,&text.s);
    }
}
static void *texture(void *self, void *face, void *state)
{
    void **sides = static_cast<void **>(gameData(DIRECTIONS));
    int f = 2;
    for (int i = 0; i < 6; ++i) if (sides[i] == face) f = i;
    return sprites[faceOf(state ? keyOf(state) : self == shaped ? tall(0) : block(0),f)];
}
static const void *shapeOf(void *, void *state, void *, const Pos *) { return &hulls[state ? keyOf(state) & 15 : 0]; }
static bool never(void *, void *) { return false; }
static bool render(void *r, void *state, const Pos *pos, void *actual, void *entity)
{
    const int key = state ? keyOf(state) : 0;
    if (key >> 4 != ZM_BLOCK_BEYOND_TALL || !field<void *>(r,4) || field<bool>(r,0x2C)) return ZEROM_NEXT(render,renderRef,r,state,pos,actual,entity);
    struct Shape { float v[6]; };
    Shape &now = field<Shape>(r,0x14);
    const Shape saved = now;
    const bool outside = field<bool>(r,0x2D), all = field<bool>(r,0x11);
    field<bool>(r,0x11) = field<bool>(r,0x2D) = true;
    Box b[8];
    bool any = false;
    for (int i = 0, n = boxesOf(key & 15,b); i < n; ++i) {
        now = {{b[i].x0 / 16.0f,b[i].x1 / 16.0f,b[i].y0 / 16.0f,b[i].y1 / 16.0f,b[i].z0 / 16.0f,b[i].z1 / 16.0f}};
        any |= gameFn<bool (*)(void *, void *, const Pos *)>(RENDER_BOX)(r,state,pos);
    }
    now = saved;
    field<bool>(r,0x11) = all;
    field<bool>(r,0x2D) = outside;
    return any;
}
static void groundDrops(void *, void *level, const Pos *pos, void *state, float chanceLeft, int fortune)
{
    if (client(level)) return;
    void *random = field<void *>(level,LEVEL_RANDOM);
    if (chanceLeft < 1 && roll(random,100) >= int(chanceLeft * 100)) return;       // blown up
    const int data = keyOf(state) & 15;
    const Price loot = lootOf(data,uint32_t(roll(random,1 << 20)),fortune);
    if (loot.count) drop(level,*pos,loot.item,0,loot.count);
    else drop(level,*pos,itemOfBlock(ZM_BLOCK_BEYOND),data,1);
}
static void clearTall(void *level, const Pos &p, int low, int high)     // the other parts of a door or rocket
{
    for (int dy = low; dy <= high; ++dy) if (dy && rowOf(blockAt(level,p.x,p.y + dy,p.z)) >= 0) setAt(level,{p.x,p.y + dy,p.z},0);
}
static bool homeRocket(int place, const Pos &p)                  // the one that stands ready there. It comes back by itself, see tick
{
    if (place != MOON && place != MARS) return false;
    const Spot c = centre(place);
    return p.x == c.x * 16 + 3 && p.z == c.z * 16 && p.y > GROUND && p.y <= GROUND + 3;
}
static void openCrate(void *level, const Pos &p, bool vault);    // sites.inc
static void tallDrops(void *, void *level, const Pos *pos, void *state, float, int)
{
    if (client(level)) return;
    const Pos p = *pos;
    const int data = keyOf(state) & 15, place = blockAt(level,p.x,p.y,p.z) >= 0 && field<int>(zm->Server ? zm->Server : level,PLAYER_DIM) == 1 ? placeAt(p.x,p.z) : int(NOWHERE);
    if (data == CRATE || data == VAULT) { openCrate(level,p,data == VAULT); return; }
    if (data == ALTAR) return;                                   // it comes back where it belongs
    if (data == TORCH) { drop(level,p,itemOfBlock(ZM_BLOCK_BEYOND_TALL),TORCH,1); return; }
    if (data == ROCKET_FOOT) clearTall(level,p,1,2);
    if (data == ROCKET_BODY) clearTall(level,p,-1,1);
    if (data == ROCKET_TIP) clearTall(level,p,-2,-1);
    if (data == DOOR_LOW) clearTall(level,p,1,1);
    if (data == DOOR_HIGH) clearTall(level,p,-1,-1);
    if (data >= ROCKET_FOOT && data <= ROCKET_TIP && !homeRocket(place,p)) drop(level,p,ROCKET,0,1);
}
static void silk(Shared *out, void *, void *state)
{
    out->ptr = out->ctrl = nullptr;
    const int key = keyOf(state);
    if (key >> 4 == ZM_BLOCK_BEYOND) makeStack(out,itemOfBlock(ZM_BLOCK_BEYOND),1,key & 15);
    else if (isRocket(key)) makeStack(out,ROCKET,1,0);
    else makeStack(out,itemOfBlock(ZM_BLOCK_BEYOND_TALL),1,isDoor(key) ? int(DOOR_LOW) : key & 15);      // never nothing: the game asks this of every block one looks at
}
static void clone(Shared *out, void *self, void *, const Pos *, void *state) { silk(out,self,state); }
static int dropAux(void *, void *state) { return keyOf(state) & 15; }

static bool registerStates(void *b, int symbol)
{
    const int id = wsids::gameBlock(symbol);
    void **table = *static_cast<void ***>(gameData(STATE_TABLE));
    void *definition = method<void *(*)(void *)>(b,DEFINITION)(b);
    void **states = definition ? field<void **>(definition,0x14) : nullptr;
    int seen = 0;
    for (int i = 0, count = states ? field<int>(definition,0x18) : 0; i < count; ++i) if (states[i]) {
        const int data = method<int (*)(void *, void *)>(b,TO_DATA)(b,states[i]);
        if (data < 0 || data > 15) continue;
        field<int>(states[i],8) = id << 4 | data;
        table[(id << 4 | data) + 1] = states[i];
        seen |= 1 << data;
    }
    return seen == 0xFFFF;
}
static int auxOf(void **stack) { return stack && *stack ? field<int>(*stack,STACK_AUX) & 15 : 0; }
static uint32_t groundName(void **stack) { return blockNameId(auxOf(stack)); }
static uint32_t groundText(void **stack) { return groundName(stack) + 1; }
static uint32_t shapedName(void **stack) { return blockNameId(16 + auxOf(stack)); }
static uint32_t shapedText(void **stack) { return shapedName(stack) + 1; }
static bool makeBlock(void *&b, void **&table, int id, const char16_t *title, void *names, void *texts, float hardness)
{
    b = gameNew(CLAY_SIZE);
    if (!b) return false;
    sceClibMemset(b,0,CLAY_SIZE);
    gameFn<void *(*)(void *)>(CLAY_CTOR)(b);
    if (!(table = copyVtable(static_cast<void **>(gameText(CLAY_TABLE)) + 2,BLOCK_SLOTS))) return false;
    field<void **>(b,0) = table;
    table[DROP_AUX] = reinterpret_cast<void *>(dropAux);
    table[SILK] = reinterpret_cast<void *>(silk);
    table[CLONE] = reinterpret_cast<void *>(clone);
    table[ICONS] = reinterpret_cast<void *>(icons);
    table[TEXTURE] = reinterpret_cast<void *>(texture);
    gameFn<void *(*)(void *, float)>(SET_DESTROY_TIME)(b,hardness);
    gameFn<void *(*)(void *, float)>(SET_EXPLODEABLE)(b,3.0f);
    { GameString name(title); gameFn<void (*)(int, GameWString *, void *)>(REGISTER_BLOCK)(wsids::gameBlock(id),&name.s,b); }
    if (!registerStates(b,id)) LOG("block %d has missing variants",id);
    void *item = gameNew(MULTI_ITEM_SIZE);
    if (!item) return false;
    gameFn<void *(*)(void *, void *, void *, void *, void *)>(MULTI_ITEM)(item,b,b,static_cast<char *>(gameText(NAME_MAPPER)) + 1,static_cast<char *>(gameText(DESC_MAPPER)) + 1);
    field<void *>(item,0x7C) = names;
    field<void *>(item,0x80) = texts;
    gameFn<void (*)(void *, void *)>(REGISTER_BLOCK_ITEM)(b,item);
    return true;
}
static bool use(void *self, void *level, const Pos *pos, void *state, void **player, int hand, void *side, float x, float y, float z, bool test);   // travel.inc
namespace torch { static void block(); }                         // torch.inc
static bool createBlocks()
{
    for (int i = 0; i < 16; ++i) {
        const Box b = hullOf(i);
        hulls[i] = {b.x0 / 16.0,b.y0 / 16.0,b.z0 / 16.0,b.x1 / 16.0,b.y1 / 16.0,b.z1 / 16.0};
    }
    if (!makeBlock(ground,groundTable,ZM_BLOCK_BEYOND,u"zerom_beyond",reinterpret_cast<void *>(groundName),reinterpret_cast<void *>(groundText),0.8f)) return false;
    groundTable[SPAWN_RESOURCES] = reinterpret_cast<void *>(groundDrops);
    if (!makeBlock(shaped,shapedTable,ZM_BLOCK_BEYOND_TALL,u"zerom_beyond_tall",reinterpret_cast<void *>(shapedName),reinterpret_cast<void *>(shapedText),1.5f)) return false;
    shapedTable[SPAWN_RESOURCES] = reinterpret_cast<void *>(tallDrops);
    shapedTable[SHAPE] = reinterpret_cast<void *>(shapeOf);
    shapedTable[SOLID] = reinterpret_cast<void *>(never);
    shapedTable[USE] = reinterpret_cast<void *>(use);
    torch::block();
    field<bool>(shaped,NEIGHBOR_LIGHT) = true;
    // The material of clay: solid like stone, but a bare hand is enough. With stone's a rocket or torch mined by hand was lost.
    field<void *>(shaped,0x64) = *static_cast<void **>(gameData(0x81DA6110));
    return true;
}
} // namespace beyond
