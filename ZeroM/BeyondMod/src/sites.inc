// Wrecks and ruins (rules in places.h): each flight brings one down somewhere else, a Star Map shows a ruin. A beam of light in the
// sky stands over each. They are built when the player comes near, a layer a tick, and only where nobody has built.
namespace beyond {
static struct { int which, layer, y0; bool check; } mason = {-1,0,0,false};
static Site &siteOf(int which) { return which == 2 ? memory.lair : which ? memory.ruin : memory.crash; }
static uint32_t luckOf(void *level) { return uint32_t(roll(field<void *>(level,LEVEL_RANDOM),1 << 20)); }
static void newSite(int which, int place, uint32_t luck)
{
    if (which == 2) {
        memory.lair.set(MARS,LAIR,nextLair(memory.lair.on() ? memory.lair.index() : -1));
        if (mason.which == 2) mason.which = -1;
        LOG("the Warden's arena goes to %d %d",memory.lair.at().x,memory.lair.at().z);
        return;
    }
    Site &s = siteOf(which);
    const Site &other = siteOf(!which);
    const int last = s.on() && s.place() == place ? s.index() : -1, taken = other.on() && other.place() == place ? other.index() : -1;
    s.set(place,which ? int(RUIN) : place == MARS ? int(WRECK) : int(SAUCER),nextSite(place,last,taken,luck));
    if (mason.which == which) mason.which = -1;
    const Spot at = s.at();
    LOG("%s at %d %d of place %d",which ? "ruin" : "wreck",at.x,at.z,place);
}
static void crashSomething(void *player, int place)              // a trip by rocket
{
    if (place != MOON && place != MARS) return;
    if (memory.crash.on() && memory.crash.place() == place) return;     // the last one still waits
    newSite(0,place,luckOf(field<void *>(player,PLAYER_LEVEL)));
    tell(player,"Something crashed out here. Follow the green light.");
}
static bool buildLayer(void *level, const Site &s, int y0, int y, bool check)   // false: the player lives here
{
    const Spot c = centre(s.place()), at = s.at();
    const int half = reach(s.kind());
    for (int x = -half; x <= half; ++x) for (int z = -half; z <= half; ++z) {
        const int lx = at.x + x, lz = at.z + z, natural = landAt(s.place(),lx,y0 + y,lz);
        const Pos p = {c.x * 16 + lx,y0 + y,c.z * 16 + lz};
        const int now = blockAt(level,p.x,p.y,p.z);
        if (check) { if (!siteFree(s.place(),x,y,z,natural,now)) return false; continue; }
        const int want = siteBlock(s.place(),s.kind(),x,y,z), key = want == NATURE ? natural : want;
        if (key != now && stateOf(key)) setAt(level,p,key);
    }
    return true;
}
static void sitesTick(void *player, void *level, int place)
{
    if (place == MARS && !memory.lair.on()) { newSite(2,place,0); tell(player,"Something big sleeps under the blue light."); }
    if (mason.which < 0) {
        for (int i = 0; i < 3; ++i) {
            Site &s = siteOf(i);
            if (!s.on() || s.place() != place) continue;
            const Spot c = centre(place), at = s.at();
            const Pos f = feet(player);
            const int dx = c.x * 16 + at.x - f.x, dz = c.z * 16 + at.z - f.z;
            if (s.built() && i == 2) {                           // its altar never goes
                const Pos a = {c.x * 16 + at.x,height(place,at.x,at.z) + 1,c.z * 16 + at.z};
                if (dx * dx + dz * dz < 400 && blockAt(level,a.x,a.y,a.z) != tall(ALTAR)) setAt(level,a,tall(ALTAR));
                continue;
            }
            if (s.built()) {                                     // the crate is gone: the light goes out
                const int box = s.kind() == RUIN ? VAULT : CRATE, x = s.kind() == WRECK ? 3 : 0, y = s.kind() == WRECK ? 0 : 2;
                if (dx * dx + dz * dz < 400 && blockAt(level,c.x * 16 + at.x + x,height(place,at.x,at.z) + y,c.z * 16 + at.z) != tall(box)) s.word = 0;
                continue;
            }
            if (dx * dx + dz * dz > 42 * 42) continue;
            mason = {i,SITE_LOW,height(place,at.x,at.z),true};
            break;
        }
        return;
    }
    Site &s = siteOf(mason.which);
    if (!s.on() || s.built() || s.place() != place) { mason.which = -1; return; }
    if (!buildLayer(level,s,mason.y0,mason.layer,mason.check)) {
        LOG("a building stands there, looking elsewhere");
        newSite(mason.which,place,luckOf(level));
        mason.which = -1;
        return;
    }
    if (++mason.layer <= SITE_HIGH) return;
    if (mason.check) { mason.check = false; mason.layer = SITE_LOW; return; }
    s.done();
    mason.which = -1;
    const Spot c = centre(place), at = s.at();
    LOG("built at %d %d",c.x * 16 + at.x,c.z * 16 + at.z);
    if (s.kind() == LAIR) return;
    for (int i = 0; i < 2; ++i) aliens::spawnAt(level,c.x * 16 + at.x + (i ? 5 : -5),c.z * 16 + at.z + (i ? -5 : 5));
}
static void openCrate(void *level, const Pos &p, bool vault)     // used or broken, both the same
{
    Price loot[8];
    const int place = placeAt(p.x,p.z), n = crateLoot(vault,place,memory.found,mix(p.x,p.z,luckOf(level)),loot);
    for (int i = 0; i < n; ++i) drop(level,p,loot[i].item,0,loot[i].count);
    soundAt(level,p,SOUND_POP,0.6f,0.6f);
}
static void useMap(int *out, void *self, void *level, void **player, int hand)
{
    reinterpret_cast<void (*)(int *, void *, void *, void **, int)>(itemVtable()[ITEM_USE])(out,self,level,player,hand);
    out[0] = 0;
    if (!level || client(level) || !player || *player != zm->Server) return;
    const int place = placeOf(*player);
    if (place != MOON && place != MARS) { tell(*player,"These are not the stars from here. Take it to the Moon or Mars."); return; }
    if (memory.ruin.on() && memory.ruin.place() == place) { tell(*player,"The golden light still burns. Follow it."); return; }
    takeFromBag(*player,STAR_MAP,1);
    newSite(1,place,luckOf(level));
    soundAt(level,feet(*player),SOUND_POP,0.6f,0.5f);
    tell(*player,"The map fades. Follow the golden light.");
}
// The light over a place, drawn far away on the sky: hills hide its foot. Read by the drawing thread, one number each.
static void beam(Pen &p, const Site &s, int place, uint32_t colour, uint32_t top)
{
    const Site now = {__atomic_load_n(&s.word,__ATOMIC_RELAXED)};
    if (!now.on() || now.place() != place) return;
    const Spot c = centre(place), at = now.at();
    const double *me = where(zm->Player);
    const float dx = float(c.x * 16 + at.x + 0.5 - me[0]), dz = float(c.z * 16 + at.z + 0.5 - me[2]), d2 = dx * dx + dz * dz;
    if (d2 < 100) return;
    union { float f; uint32_t i; } u = {d2};                    // the root, two Newton steps
    u.i = (u.i >> 1) + 0x1fbd1df5u;
    u.f = 0.5f * (u.f + d2 / u.f); u.f = 0.5f * (u.f + d2 / u.f);
    const float fx = dx / u.f * 88, fz = dz / u.f * 88, half = u.f < 40 ? 1.6f : 1.0f;
    p.begin();
    for (int k = 0; k < 2; ++k) {                               // a wide soft one, a narrow bright one
        const float w = half * (k ? 0.45f : 1), rx = -dz / u.f * w, rz = dx / u.f * w, near = k ? 0.98f : 1;
        const uint32_t low = k ? 0xFFFFFF : colour;
        for (int side = -1; side <= 1; side += 2) {
            const float x0 = fx * near - rx * side, x1 = fx * near + rx * side, z0 = fz * near - rz * side, z1 = fz * near + rz * side;
            p.colour(low); p.at(x0,-20,z0); p.at(x1,-20,z1); p.at(x1,22,z1); p.at(x0,22,z0);
            p.at(x0,22,z0); p.at(x1,22,z1); p.colour(top); p.at(x1,58,z1); p.at(x0,58,z0);
        }
    }
    p.end();
}
static void beams(Pen &p, int place)
{
    beam(p,memory.crash,place,0x5CFF8A,place == MARS ? 0x5E2B1C : 0x000004);
    beam(p,memory.ruin,place,0xFFC93A,place == MARS ? 0x5E2B1C : 0x000004);
    beam(p,memory.lair,place,0x4FB4FF,0x5E2B1C);
}
} // namespace beyond
