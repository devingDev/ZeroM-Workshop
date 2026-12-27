#pragma once
// Machines side by side pass things on without a pipe: harvest into a Crusher, Bio Fuel into whatever runs on it.
// Every other pair only does so when the face is set to Item output with the Configurator: a Crusher and
// an Energized Smelter would otherwise hand the same ingot back and forth forever. No game calls here.
namespace neighbours {
static bool mayGive(int from, int side, bool fuel)               // side: the setting of the face that gives
{
    if (side == FACE_OUTPUT) return true;
    if (side != FACE_AUTO) return false;
    return from == M_CLOCHE || (fuel && baseOf(from) == M_CRUSH);
}
static bool mayTake(int from, int to, int side, int fromSide)
{
    if (side != FACE_AUTO && side != FACE_INPUT) return false;
    if (isFactory(to) || isFactory(from)) return false;          // their lanes belong to the controller
    if (fromSide == FACE_OUTPUT) return true;
    return from == M_CLOCHE ? to == M_CRUSH : to == M_BIO || to == M_PRC || to == M_FARM;
}
// The storage network comes first: what it takes is not handed on.
static bool stored(int channels) { return (channels & PIPE_ITEMS) && !(channels & PIPE_NO_PUSH); }
static int amount(int have, int there, int limit)
{
    const int room = limit - there;
    return have < room ? have : room > 0 ? room : 0;
}
}
