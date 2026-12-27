#pragma once
// Where monsters can appear: block light 7 or less (Monster::isDarkEnoughToSpawn 0x81304D98).
// No game calls here. One slice of the area per tick, so the work stays small and level.
namespace spawnCheck {
enum { REACH = 8, SLICES = 2 * REACH + 1, DOWN = 5, UP = 3, DARK = 7, BLOCK_LIGHT = 0, SKY_LIGHT = 15,
       LIFE = SLICES + 9 };           // a mark lasts until after the next one has appeared
enum Danger { SAFE, AT_NIGHT, ALWAYS };

inline Danger danger(int block, int sky) { return block > DARK ? SAFE : sky > DARK ? AT_NIGHT : ALWAYS; }
// Neighbouring slices are not neighbours in time, or the marks would sweep across the ground.
inline int slice(unsigned tick) { return int(tick * 7 % SLICES) - REACH; }
// Red dust takes its colour from the speed. Exactly 0 red would mean full red.
struct Color { double r, g, b; };
inline Color color(Danger d) { return d == ALWAYS ? Color{1,.08,.08} : Color{1,.8,.05}; }
} // namespace spawnCheck
