// Red dust on the ground wherever a monster can appear near the player, yellow where it is only dark
// enough at night. Client thread. The game's own spawn rule decides about the ground. EU 1.84.
#include "spawn_check.h"

namespace spawnCheck {
using zitems::field;
using tree::Pos;
static const uint32_t SPAWN_OK = 0x8130E582;      // NaturalMobSpawner::isSpawnPositionOk(type, level, pos, ...)
static const uint32_t ADD_PARTICLE = 0x8126BC10;  // Level::addParticle(type, x, y, z, speed x, y, z, params)
static const uint32_t RED_DUST = 0x81DD14F4;      // ParticleType *, as in RedstoneTorchBlock::animateTick
static const int PLAYER_LEVEL = 0xFC, GET_BRIGHTNESS = 4, ON_GROUND = 0;
static const uint32_t DUST_RENDER = 0x8181DDF0;   // RedDustParticle::render(buffer, camera, six floats)
static const int SPEED = 0x40, AGE = 0xB4, LIFETIME = 0xB8;
// Particle::render fetches the light of its block and then drops it (0x81817B04), so a quad gets whatever light the
// buffer was last given. BufferBuilder::tex2 0x816CCDEC keeps that at +0x14: block light << 4 | sky light << 20.
static const int BUFFER_LIGHT = 0x14, FULL_LIGHT = 0xF000F0;
static void *renderRef;
static unsigned ticks;
static int marks, cycleMarks;                     // the last whole round, for the log

static int floorOf(double v) { int i = int(v); return v < i ? i - 1 : i; }

// A mark holds still and stays until the next one is there.
static void dress(void *dust)
{
    if (field<int>(dust,LIFETIME) != LIFE) {
        field<int>(dust,LIFETIME) = LIFE;
        field<int>(dust,AGE) = 0;
        for (int i = 0; i < 3; ++i) field<double>(dust,SPEED + 8 * i) = 0;
    }
}
static void render(void *dust, void *buffer, void *camera, float a, float b, float c, float d, float e, float f)
{
    if (!dust || !buffer || !featureEnabled(F_SPAWNS))
        return ZEROM_NEXT(render,renderRef,dust,buffer,camera,a,b,c,d,e,f);
    dress(dust);
    // In the dark, where they matter, marks lit like the ground would be black.
    int &light = field<int>(buffer,BUFFER_LIGHT);
    const int before = light;
    light = FULL_LIGHT;
    ZEROM_NEXT(render,renderRef,dust,buffer,camera,a,b,c,d,e,f);
    light = before;
}

static void tick(Player *player)
{
    if (!featureEnabled(F_SPAWNS)) return;
    void *level = field<void *>(player,PLAYER_LEVEL), *dust = *static_cast<void **>(zitems::gameData(RED_DUST));
    if (!level || !dust) return;
    const int dx = slice(ticks++), x = floorOf(player->getX()) + dx;
    const int y0 = floorOf(player->getY()), z0 = floorOf(player->getZ());
    auto light = sorting::method<int (*)(void *, int, const Pos *)>(level,GET_BRIGHTNESS);
    auto ok = zitems::gameFn<int (*)(int, void *, const Pos *, int, int)>(SPAWN_OK);
    auto add = zitems::gameFn<void (*)(void *, void *, int, int, double, double, double, double, double, double, int, int)>(ADD_PARTICLE);
    for (int dz = -REACH; dz <= REACH; ++dz) for (int dy = -DOWN; dy <= UP; ++dy) {
        const Pos at = {x,y0 + dy,z0 + dz};
        if (at.y < 1 || at.y > 255) continue;
        const int block = light(level,BLOCK_LIGHT,&at);
        if (block > DARK || !(ok(ON_GROUND,level,&at,1,1) & 255)) continue;
        const Color c = color(danger(block,light(level,SKY_LIGHT,&at)));
        add(level,dust,0,0,at.x + .5,at.y + .15,at.z + .5,c.r,c.g,c.b,0,0);
        ++marks;
    }
    if (ticks % SLICES == 0) {
        if ((marks != 0) != (cycleMarks != 0)) LOG("Spawn check: %d places nearby",marks);
        cycleMarks = marks;
        marks = 0;
    }
}

// Select + Down, from the loader's input hook. Returns the new state.
static int flip()
{
    const int on = !featureEnabled(F_SPAWNS);
    toggle(reinterpret_cast<void *>(intptr_t(F_SPAWNS)));
    return on;
}
static bool install()
{
    renderRef = zm->hookGameFunction(DUST_RENDER,reinterpret_cast<const void *>(render));
    if (!renderRef) LOG("Spawn check marks blink and stay as dark as the ground");
    return zm->apiVersion >= 9 && zm->registerService &&
           zm->registerService("extras.spawns.v1",reinterpret_cast<void *>(flip)) == 0;
}
} // namespace spawnCheck
