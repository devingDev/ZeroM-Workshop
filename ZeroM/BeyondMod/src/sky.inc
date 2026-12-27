// The skies. A box with a soft colour change, stars from the game's own list, and pictures made of small squares.
#include "sky_art.h"
namespace beyond {
static void *skyRef, *fogRef, *lightRef;
static int viewed;                       // where the local player is, set once a frame
struct Tint { uint32_t zenith, horizon, fog, light; bool stars; };     // light: how the ground looks where no lamp is
static const Tint TINTS[PLACES] = {{0,0,0,0,false},{0x000004,0x07070D,0x05050A,0xC4C8D8,true},{0x5E2B1C,0xD98A54,0xC47A4A,0xE8C8B0,false},{0x8FC7F2,0xFFD0E6,0xF9C6DF,0xFFF4FA,false},
                                   {0xBFE6E8,0xDDF3F2,0xC4E6E6,0xD4ECF0,false},{0x0B0A06,0x14120A,0x17140B,0x6A6038,false}};
static void drawFn(uint32_t fn) { gameFn<void (*)()>(fn)(); }
struct Pen {
    void *b;
    void colour(uint32_t c) { gameFn<void (*)(void *, int)>(0x816CD59E)(b,int(c)); }
    void at(float x, float y, float z) { gameFn<void (*)(void *, float, float, float)>(0x816CD30E)(b,x,y,z); }
    void begin() { gameFn<void (*)(void *)>(0x816CCD4A)(b); }
    void end() { gameFn<void (*)(void *)>(0x816CCB4C)(b); }
};
static void dome(Pen &p, const Tint &t)
{
    static const float D = 100, LOW = -12, HIGH = 60;
    static const signed char X[5] = {-1,1,1,-1,-1}, Z[5] = {-1,-1,1,1,-1};
    p.begin();
    for (int i = 0; i < 4; ++i) {
        const float x0 = X[i] * D, z0 = Z[i] * D, x1 = X[i + 1] * D, z1 = Z[i + 1] * D;
        for (int side = 0; side < 2; ++side) {                   // both ways round, so it does not matter which faces are skipped
            const float ax = side ? x1 : x0, az = side ? z1 : z0, bx = side ? x0 : x1, bz = side ? z0 : z1;
            p.colour(t.horizon); p.at(ax,-D,az); p.at(bx,-D,bz); p.at(bx,LOW,bz); p.at(ax,LOW,az);
            p.at(ax,LOW,az); p.at(bx,LOW,bz); p.colour(t.zenith); p.at(bx,HIGH,bz); p.at(ax,HIGH,az);
        }
    }
    p.colour(t.zenith);
    p.at(-D,HIGH,-D); p.at(D,HIGH,-D); p.at(D,HIGH,D); p.at(-D,HIGH,D);
    p.at(-D,HIGH,D); p.at(D,HIGH,D); p.at(D,HIGH,-D); p.at(-D,HIGH,-D);
    p.end();
}
// A 32 x 32 picture on the sky, facing the player. yaw and pitch say where, half says how large at a distance of 90.
static void picture(Pen &p, const unsigned char *art, const uint32_t *colours, float yaw, float pitch, float half, int closed)
{
    auto sine = gameFn<float (*)(float)>(0x812CCCC4);            // the game's table of sines
    const float cy = sine(yaw + 1.5707963f), sy = sine(yaw), cp = sine(pitch + 1.5707963f), sp = sine(pitch), R = 90;
    const float fx = sy * cp, fy = sp, fz = cy * cp, rx = cy, rz = -sy, ux = -sy * sp, uy = cp, uz = -cy * sp, step = half / 16;
    p.begin();
    for (int y = 0; y < 32; ++y) {
        if (y < closed || y >= 32 - closed) continue;            // lids
        for (int x = 0; x < 32;) {
            const int c = art[y * 32 + x];
            int n = 1;
            while (x + n < 32 && art[y * 32 + x + n] == c) ++n;
            if (c) {
                const float a = (x - 16) * step, b = (x + n - 16) * step, t = (16 - y) * step, u = (15 - y) * step;
                p.colour(colours[c]);
                auto v = [&](float i, float j) { p.at(fx * R + rx * i + ux * j,fy * R + uy * j,fz * R + rz * i + uz * j); };
                v(a,t); v(b,t); v(b,u); v(a,u);
                v(a,u); v(b,u); v(b,t); v(a,t);
            }
            x += n;
        }
    }
    p.end();
}
static void beams(Pen &p, int place);   // sites.inc
static unsigned dreamClock;              // ticks since we arrived
static void sky(void *self, float partial)
{
    void *me = zm->Player;
    viewed = me ? placeOf(me) : int(NOWHERE);
    if (!viewed) { ZEROM_NEXT(sky,skyRef,self,partial); return; }
    const Tint &t = TINTS[viewed];
    drawFn(0x817776D2);                                          // fog off
    drawFn(0x81777532);                                          // alpha test off
    drawFn(0x81770D26);                                          // blending off
    gameFn<void (*)(bool)>(0x81770D00)(false);                   // no depth
    drawFn(0x8177154E);                                          // no texture
    Pen p = {gameFn<void *(*)(void *)>(0x81880C26)(gameFn<void *(*)()>(0x81880C14)())};
    gameFn<void (*)(void *, int)>(0x816CD6B8)(p.b,0);
    dome(p,t);
    if (t.stars) {
        gameFn<void (*)(float, float, float)>(0x81771B9E)(0.9f,0.9f,1.0f);
        gameFn<void (*)(int)>(0x81777C30)(field<int>(self,0xE8));
    }
    beams(p,viewed);
    if (viewed == MOON) picture(p,EARTH,EARTH_COLOURS,0.9f,0.62f,17,0);
    if (viewed == MARS) {
        picture(p,SMALL_SUN,SUN_COLOURS,2.4f,0.7f,7,0);
        picture(p,ROCK_MOON,ROCK_COLOURS,-0.7f,0.8f,4,0);
        picture(p,ROCK_MOON,ROCK_COLOURS,0.3f,0.45f,2.5f,0);
    }
    if (viewed == MEADOW) {                                      // it opens slowly, and now and then it blinks
        const int open = int(dreamClock / 40), lids = dreamClock % 340 < 5 ? 14 : open > 13 ? 0 : 14 - open;
        picture(p,GREAT_EYE,EYE_COLOURS,0,0.75f,42,lids);
    }
    gameFn<void (*)(void *, int)>(0x816CD6B8)(p.b,1);
    gameFn<void (*)(float, float, float)>(0x81771B9E)(1,1,1);
    drawFn(0x81771528);
    gameFn<void (*)(bool)>(0x81770D00)(true);
    drawFn(0x8177754C);
    drawFn(0x817776B8);
}
static void *fog(void *self, float day, float partial)
{
    if (!viewed) return ZEROM_NEXT(fog,fogRef,self,day,partial);
    const uint32_t c = TINTS[viewed].fog;
    return gameFn<void *(*)(double, double, double)>(NEW_VEC3)((c >> 16 & 255) / 255.0,(c >> 8 & 255) / 255.0,(c & 255) / 255.0);
}
// The table of light colours, 16 steps of lamp light in each row. The End makes it green: ours are made here.
static int myHeld;                       // travel.inc keeps it up to date
static void light(void *self, int *table, int size, int width, int height, int texture)
{
    if (viewed && size == 256 && width == 16 && height == 16) {
        const uint32_t dark = myHeld == PAPER_EYE ? 0xF0F4FF : TINTS[viewed].light, lamp = 0xFFF0D0;
        for (int i = 0; i < 256; ++i) {
            const int b = i & 15, k = b * b * 256 / 225;
            uint32_t out = 0xFF000000u;
            for (int c = 0; c < 3; ++c) {
                const int from = int(dark >> (16 - 8 * c) & 255), to = int(lamp >> (16 - 8 * c) & 255);
                out |= uint32_t(from < to ? from + (to - from) * k / 256 : from) << 8 * c;
            }
            table[i] = int(out);
        }
    }
    ZEROM_NEXT(light,lightRef,self,table,size,width,height,texture);
}
static void installSky()
{
    lightRef = zm->hookGameFunction(LIGHT_UPLOAD,reinterpret_cast<const void *>(light));
    skyRef = zm->hookGameFunction(RENDER_SKY,reinterpret_cast<const void *>(sky));
    fogRef = zm->hookGameFunction(END_FOG,reinterpret_cast<const void *>(fog));
}
} // namespace beyond
