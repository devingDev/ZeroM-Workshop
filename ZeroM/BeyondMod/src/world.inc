// The land. The End builds it, chunk by chunk, wherever one of our places lies. Everything else in the End stays as it is.
namespace beyond {
static void *heightsRef, *decorateRef, *hasChunkRef, *mobsRef, *newsRef;
static Spot seat;                        // the place that has the seat, in blocks. 0 0: none of ours
static void openArea(int place)          // the game draws and fences in two areas of the End: ours takes the seat of the outer island, NOWHERE gives it back
{
    int *area = static_cast<int *>(gameData(END_AREAS)) + 2;
    const Spot c = centre(place);
    area[0] = c.x; area[1] = c.z;
    seat = place ? Spot{c.x * 16,c.z * 16} : Spot{0,0};
}
static void heights(void *self, int cx, int cz, void *primer)
{
    const int place = placeOfChunk(cx,cz);
    if (!place) { ZEROM_NEXT(heights,heightsRef,self,cx,cz,primer); return; }
    const Spot c = centre(place);
    auto put = gameFn<void (*)(void *, int, int, int, void *)>(PRIMER_SET);
    for (int x = 0; x < 16; ++x) for (int z = 0; z < 16; ++z) {
        const int wx = (cx - c.x) * 16 + x, wz = (cz - c.z) * 16 + z, top = height(place,wx,wz);
        for (int y = 20; y < 90; ++y) if (const int key = blockOf(place,wx,y,wz,top)) if (void *state = stateOf(key)) put(primer,x,y,z,state);
    }
    Thing t[8];
    for (int i = 0, n = things(place,t); i < n; ++i) {
        const int x = t[i].x + (c.x - cx) * 16, z = t[i].z + (c.z - cz) * 16;
        if (x >= 0 && x < 16 && z >= 0 && z < 16) if (void *state = stateOf(t[i].key)) put(primer,x,t[i].y,z,state);
    }
}
static void decorate(void *self, int cx, int cz)
{
    if (!placeOfChunk(cx,cz)) ZEROM_NEXT(decorate,decorateRef,self,cx,cz);
}
static bool hasChunk(void *self, int cx, int cz)
{
    // The game remembers the answer for each chunk. Asked while one of us has the seat, it would say no to the outer island for good.
    return field<bool>(self,NEW_END) && (placeOfChunk(cx,cz) || outerIsland(cx,cz)) ? true : ZEROM_NEXT(hasChunk,hasChunkRef,self,cx,cz);
}
static void *mobs(void *self, void *kind, const Pos *pos)        // Endermen live on Mars. Nobody lives on the Moon or in a dream
{
    static struct { void *first, *last, *end; uint32_t pad; } none;
    const int place = pos ? placeAt(pos->x,pos->z) : int(NOWHERE);
    return place == MOON || isDream(place) ? static_cast<void *>(&none) : ZEROM_NEXT(mobs,mobsRef,self,kind,pos);
}
// A changed block travels to the player with 10 bits for x and z: enough for the game's worlds, not for our places at 640. Without this the change
// lands 1024 blocks away and the old block stays in sight.
static void news(void *packet, void *in)
{
    ZEROM_NEXT(news,newsRef,packet,in);
    if (field<int>(packet,0x30) != NEWS_END || !seat.x) return;
    field<int>(packet,0x1C) = unwrap(field<int>(packet,0x1C),seat.x);
    field<int>(packet,0x24) = unwrap(field<int>(packet,0x24),seat.z);
}
static void installWorld()
{
    newsRef = zm->hookGameFunction(BLOCK_NEWS,reinterpret_cast<const void *>(news));
    mobsRef = zm->hookGameFunction(END_MOBS,reinterpret_cast<const void *>(mobs));
    heightsRef = zm->hookGameFunction(END_HEIGHTS,reinterpret_cast<const void *>(heights));
    decorateRef = zm->hookGameFunction(END_DECORATE,reinterpret_cast<const void *>(decorate));
    hasChunkRef = zm->hookGameFunction(END_HAS_CHUNK,reinterpret_cast<const void *>(hasChunk));
}
} // namespace beyond
