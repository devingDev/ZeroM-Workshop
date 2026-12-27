#pragma once
#include <stdint.h>
#include "loops.h"
// Running machines play Mekanism's own loops (loops.h). No game calls here, tested on the PC.
// Each kind of machine is one voice: the loudest one near the player is heard, from where it stands.
namespace sounds {
static constexpr float REACH = 16.0f;       // blocks, as far as the game carries a block's sound
static constexpr float LOUD = 0.60f;        // of all machines at a full bar
enum { FRAMES = 512, LATE = 900 };          // samples per turn (23 ms), milliseconds until a machine counts as stopped

static int voiceOf(int type)        // -1: quiet. Mekanism has nothing for the Garden Cloche, the Mob Farm and the Quarry
{
    switch (baseOf(type)) {
    case M_ENRICH: return LOOP_ENRICHMENT_CHAMBER;      case M_CRUSH: return LOOP_CRUSHER;
    case M_SMELT: return LOOP_ENERGIZED_SMELTER;        case M_INFUSE: return LOOP_METALLURGIC_INFUSER;
    case M_GENERATOR: return LOOP_HEAT;                 case M_BIO: return LOOP_BIO;
    case M_SEPARATOR: return LOOP_ELECTROLYTIC_SEPARATOR; case M_GAS: return LOOP_GAS_BURNING;
    case M_REACTOR: return LOOP_FISSION_REACTOR;        case M_BARREL: return LOOP_GEIGER_SLOW;
    case M_PURIFY: return LOOP_PURIFICATION_CHAMBER;    case M_INJECT: return LOOP_CHEMICAL_INJECTION_CHAMBER;
    case M_DISSOLVE: return LOOP_CHEMICAL_DISSOLUTION_CHAMBER; case M_WASH: return LOOP_CHEMICAL_WASHER;
    case M_CRYSTAL: return LOOP_CHEMICAL_CRYSTALLIZER;  case M_PRC: return LOOP_PRESSURIZED_REACTION_CHAMBER;
    case M_DRILL: return LOOP_CRUSHER;
    case M_FOUNDRY: case M_OVEN: return LOOP_RESISTIVE_HEATER;          // the Coke Oven glows like Mekanism's heater
    }
    return -1;
}
static bool running(int type, int status, int rate) { return isGenerator(type) ? rate > 0 : status == RUNNING; }
static float quietOf(int muffling)          // four upgrades: silent
{
    const int most = UP_MAX[UP_MUFFLING];
    return float(muffling <= 0 ? most : muffling >= most ? 0 : most - muffling) / float(most);
}

static float root(float v)      // of a distance, two Newton steps are plenty
{
    if (v <= 0) return 0;
    union { float f; uint32_t i; } u = {v};
    u.i = (u.i >> 1) + 0x1fbd1df5u;
    u.f = 0.5f * (u.f + v / u.f);
    return 0.5f * (u.f + v / u.f);
}

// ---- which machine is heard: written on the server thread, read by the mixer ----
struct Source { float x, y, z, volume, loud; uint32_t at; };       // `at` in milliseconds, 0 never
struct Board {
    Source best[NUM_LOOPS];
    void offer(int voice, float x, float y, float z, float away2, float volume, uint32_t now)
    {
        if (voice < 0 || !(away2 < REACH * REACH)) return;
        const float loud = volume * (1.0f - root(away2) / REACH);
        Source &b = best[voice];
        const bool same = b.at && b.x == x && b.y == y && b.z == z;
        // Another machine takes over only when it is clearly louder, or two of a kind would pull the sound back and forth.
        if (!same && b.at && now - b.at < LATE && loud < b.loud * 1.15f) return;
        if (volume <= 0 && !same) return;
        b = {x,y,z,volume,loud,now ? now : 1};
    }
};

// ---- the loops ----
static const int16_t STEPS[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,
    209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,
    4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const int8_t MOVES[8] = {-1,-1,-1,-1,2,4,6,8};
struct Decoder {
    uint32_t at;
    int pred, index;
    void rewind(int voice) { at = 0; pred = LOOPS[voice].start; index = LOOPS[voice].index; }
    int next(int voice, const uint8_t *data)
    {
        if (at >= LOOPS[voice].samples) rewind(voice);
        const int code = data[LOOPS[voice].offset + (at >> 1)] >> (at & 1 ? 4 : 0) & 15, s = STEPS[index];
        ++at;
        int d = s >> 3;
        if (code & 4) d += s;
        if (code & 2) d += s >> 1;
        if (code & 1) d += s >> 2;
        pred += code & 8 ? -d : d;
        pred = pred > 32767 ? 32767 : pred < -32768 ? -32768 : pred;
        index += MOVES[code & 7];
        index = index < 0 ? 0 : index > 88 ? 88 : index;
        return pred;
    }
};
struct Listener { float x, y, z, rightX, rightZ, volume; };      // `right` has length 1, volume 0 to 1
struct Voice { Decoder d; float left, right; };

static void aim(const Source &s, const Listener &ear, uint32_t now, float *left, float *right)
{
    *left = *right = 0;
    if (!s.at || now - s.at >= LATE) return;
    const float dx = s.x - ear.x, dy = s.y - ear.y, dz = s.z - ear.z, away = root(dx * dx + dy * dy + dz * dz);
    if (away >= REACH) return;
    const float gain = LOUD * s.volume * ear.volume * (1.0f - away / REACH);
    float side = (dx * ear.rightX + dz * ear.rightZ) / (away < 2.0f ? 2.0f : away);     // -1 left, 1 right, calm when close
    *left = gain * (side > 0 ? 1.0f - 0.7f * side : 1.0f);
    *right = gain * (side < 0 ? 1.0f + 0.7f * side : 1.0f);
}
struct Mixer {
    Voice voices[NUM_LOOPS];
    float sumL[FRAMES], sumR[FRAMES];
    // Fills `out` with left and right. Returns how many voices sound, with 0 nothing was written.
    int mix(const Board &board, const Listener &ear, const uint8_t *data, uint32_t now, int16_t *out)
    {
        int heard = 0;
        for (int v = 0; v < NUM_LOOPS; ++v) {
            Voice &voice = voices[v];
            float left, right;
            aim(board.best[v],ear,now,&left,&right);
            const bool was = voice.left > 0 || voice.right > 0;
            if (!was && left <= 0 && right <= 0) continue;
            if (!was) voice.d.rewind(v);
            // A quarter of the way each turn: about a tenth of a second to fade in, to fade out and to follow a turn of the head.
            float toL = voice.left + (left - voice.left) * 0.25f, toR = voice.right + (right - voice.right) * 0.25f;
            if (left <= 0 && toL < 0.0005f) toL = 0;
            if (right <= 0 && toR < 0.0005f) toR = 0;
            if (!heard++) for (int i = 0; i < FRAMES; ++i) sumL[i] = sumR[i] = 0;
            const float stepL = (toL - voice.left) / FRAMES, stepR = (toR - voice.right) / FRAMES;
            float l = voice.left, r = voice.right;
            for (int i = 0; i < FRAMES; ++i) {
                const float s = float(voice.d.next(v,data));
                sumL[i] += s * (l += stepL);
                sumR[i] += s * (r += stepR);
            }
            voice.left = toL;
            voice.right = toR;
        }
        if (heard) for (int i = 0; i < FRAMES; ++i) {
            out[2 * i] = clip(sumL[i]);
            out[2 * i + 1] = clip(sumR[i]);
        }
        return heard;
    }
    static int16_t clip(float v) { return v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : int16_t(v); }
};
}
