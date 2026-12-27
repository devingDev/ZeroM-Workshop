// Machine sounds: Mekanism's loops, mixed here and played through our own audio port. Rules in sounds.h.
// run() is called on the server thread at the end of a machine's exchange, twice a second for each machine.
// The game's SoundEngine tells where the player's ears are, for every frame, and holds the sound slider of the options.
#include <psp2/audioout.h>
#include "sounds.h"
#include "../../common/include/sound_levels.h"
extern "C" const uint8_t zeromLoops[];
__asm__(".section .rodata.zeromLoops,\"a\",%progbits\n.balign 4\n.global zeromLoops\nzeromLoops:\n.incbin \"" LOOPS_BIN "\"\n.balign 4\n.text\n");
namespace sounds {
static const uint32_t ENGINE_SLIDER = 0xD0, ENGINE_EAR = 0xE4;      // float; {bool used; float x, y, z, backX, 0, backZ}
static Board board;
static Mixer mixer;
static const SoundLevels *levels;
static SceUID thread = -1;
static volatile bool leaving;
static int16_t blocks[2][2 * FRAMES] __attribute__((aligned(64)));

static uint32_t clockMs() { return uint32_t(sceKernelGetProcessTimeWide() / 1000); }
static bool listen(Listener &ear)
{
    char *engine = levels ? static_cast<char *>(__atomic_load_n(&levels->engine,__ATOMIC_ACQUIRE)) : nullptr;
    if (!engine || !*(engine + ENGINE_EAR)) return false;
    const float *at = reinterpret_cast<const float *>(engine + ENGINE_EAR + 4);
    ear = {at[0],at[1],at[2],at[5],-at[3],*reinterpret_cast<const float *>(engine + ENGINE_SLIDER) * soundStrength(levels->bar[SOUND_MACHINES])};
    return true;
}
static int play(SceSize, void *)
{
    const int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_VOICE,FRAMES,LOOP_RATE,SCE_AUDIO_OUT_MODE_STEREO);
    LOG("machine sounds: port %08X, %d loops",(unsigned)port,int(NUM_LOOPS));
    if (port < 0) return 0;
    int turn = 0, last = 0;
    uint8_t sampled = levels->sample;
    uint32_t sampleEnd = 0;
    while (!leaving) {
        const uint32_t now = clockMs();
        Listener ear = {};
        const bool ears = listen(ear);
        Board heard = board;
        if (levels->sample != sampled) { sampled = levels->sample; sampleEnd = now + 1200; }
        if (int32_t(sampleEnd - now) > 0 && ears) heard.best[LOOP_ENRICHMENT_CHAMBER] = {ear.x,ear.y,ear.z,1,1,now ? now : 1};
        const int n = mixer.mix(heard,ear,zeromLoops,now,blocks[turn]);
        if (n != last) LOG("machine sounds: %d voices",n);
        last = n;
        if (!n) { sceKernelDelayThread(60000); continue; }
        sceAudioOutOutput(port,blocks[turn]);       // waits until the other half has been taken
        turn ^= 1;
    }
    sceAudioOutOutput(port,nullptr);
    sceAudioOutReleasePort(port);
    return 0;
}
static void start()
{
    if (thread >= 0 || !zm->getService) return;
    if (!(levels = static_cast<const SoundLevels *>(zm->getService(SOUND_LEVELS)))) return;
    thread = sceKernelCreateThread("zerom_machines",play,96,0x4000,0,0,nullptr);
    if (thread >= 0) sceKernelStartThread(thread,0,nullptr);
}
static void stop()
{
    leaving = true;
    if (thread >= 0) { sceKernelWaitThreadEnd(thread,nullptr,nullptr); sceKernelDeleteThread(thread); }
    thread = -1;
}
static void run(void *level, int type, int x, int y, int z, const Upgrades &u)
{
    if (thread < 0) start();            // any machine: the volume page plays its sample through the same thread
    const int voice = voiceOf(type);
    if (voice < 0 || !running(type,u.status,u.rate)) return;
    Listener ear;
    if (!listen(ear)) return;
    const float cx = x + 0.5f, cy = y + 0.5f, cz = z + 0.5f, dx = cx - ear.x, dy = cy - ear.y, dz = cz - ear.z;
    const float away2 = dx * dx + dy * dy + dz * dz;
    if (away2 >= REACH * REACH) return;
    // The ears belong to one of this level's players, or the machine is in another dimension.
    auto &players = static_cast<Level *>(level)->players();
    for (int i = 0; i < int(players.size()); ++i) {
        Player *p = players[i];
        if (!p) continue;
        const float px = float(p->getX()) - ear.x, py = float(p->getY()) - ear.y, pz = float(p->getZ()) - ear.z;
        if (px * px + py * py + pz * pz > 100.0f) continue;
        board.offer(voice,cx,cy,cz,away2,quietOf(u.n[UP_MUFFLING]),clockMs());
        return;
    }
}
}
