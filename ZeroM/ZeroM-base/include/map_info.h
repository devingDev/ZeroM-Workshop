#pragma once
// The two lines under the minimap: where you are, the time of day and the biome.
namespace minimap {
// Ids as Biome::staticCtor 0x81062844 gives them. 40 to 47 are this version's own oceans.
inline const char *biomeName(int id)
{
    static const char *const plain[48] = {
        "Ocean", "Plains", "Desert", "Extreme Hills", "Forest", "Taiga", "Swamp", "River", "Nether", "The End",
        "Frozen Ocean", "Frozen River", "Ice Plains", "Ice Mountains", "Mushroom Island", "Mushroom Shore", "Beach",
        "Desert Hills", "Forest Hills", "Taiga Hills", "Hills Edge", "Jungle", "Jungle Hills", "Jungle Edge", "Deep Ocean",
        "Stone Beach", "Cold Beach", "Birch Forest", "Birch Hills", "Dark Forest", "Cold Taiga", "Cold Taiga Hills",
        "Mega Taiga", "Mega Taiga Hills", "Wooded Hills", "Savanna", "Savanna Plateau", "Mesa", "Wooded Mesa", "Mesa Plateau",
        "Warm Ocean", "Deep Warm Ocean", "Lukewarm Ocean", "Deep Lukewarm Sea", "Cold Ocean", "Deep Cold Ocean",
        "Frozen Ocean", "Deep Frozen Ocean"};
    switch (id) {
    case 127: return "The Void";
    case 129: return "Sunflower Plains";
    case 132: return "Flower Forest";
    case 140: return "Ice Spikes";
    case 160: case 161: return "Spruce Taiga";
    case 165: return "Mesa Bryce";
    }
    if (id >= 128 && id < 168) id -= 128;     // the rarer form of the same land
    return id >= 0 && id < 48 ? plain[id] : "";
}
// The game's day starts at six in the morning.
inline int minuteOfDay(long long time)
{
    long long t = (time % 24000 + 24000 + 6000) % 24000;
    return int(t * 60 / 1000);
}
// Beds work and monsters appear outside: 12542 to 23459, as Level::isDay has it.
inline bool nightTime(long long time)
{
    const long long t = (time % 24000 + 24000) % 24000;
    return t >= 12542 && t < 23460;
}
} // namespace minimap
