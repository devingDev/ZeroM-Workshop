// Tinkers' tools: numbers, traits, wear, mending and the hammer's nine blocks.
#include "../src/pantry.h"
#include "../../ExtrasMod/src/tree_felling.h"
#include "../../common/include/block_labels.h"
#include <assert.h>
#include <math.h>
#include <random>
#include <set>
#include <string>
using namespace tinker;
enum { STEEL_HEAD = 3 };
static const double PI = 3.14159265358979;

static int width(const std::string &s) { int w = 0; for (char c : s) w += c == ' ' ? 4 : 6; return w; }
int main()
{
    std::set<int> ids;
    for (int m = 0; m < METAL_COUNT; ++m) {
        for (int k = 0; k < KINDS; ++k) {
            const dish::Dish &d = dish::LIST[dish::indexOf(partOf(m,k))];                // the list and the numbers agree
            assert(d.station == dish::SMELTERY && d.in[0].item == METALS[m].ingot && !d.in[1].count && d.in[0].count == (k == PICK || k == AXE ? 3 : k == SWORD ? 2 : k == HAMMER ? 5 : 1));
            assert(std::string(d.name) == std::string(METALS[m].name) + (k == PICK ? " Pickaxe Head" : k == SWORD ? " Blade" : k == HAMMER ? " Hammer Head" : k == AXE ? " Axe Head" : k == SHOVEL ? " Shovel Head" : " Rod"));
            assert(isPart(partOf(m,k)) && metalOf(partOf(m,k)) == m && kindOf(partOf(m,k)) == k && ids.insert(partOf(m,k)).second);
            if (k == ROD) continue;
            assert(isTool(toolOf(m,k)) && metalOf(toolOf(m,k)) == m && kindOf(toolOf(m,k)) == k && ids.insert(toolOf(m,k)).second);
            const std::string say = std::string(METALS[m].trait) + ": " + traitText(m,k);
            assert(width(say) <= 336 - 35 || (puts(say.c_str()),false));
        }
        if (m >= OLD_METALS) for (int p = 0; p < PIECES; ++p) {
            const int a = armorOf(m,p);
            assert(isArmor(a) && !isPart(a) && !isTool(a) && metalOf(a) == m && pieceOf(a) == p && dish::indexOf(a) == -1 && ids.insert(a).second);
            // Even the thinnest piece holds many hits, and the last one never destroys it.
            static const int LIKE[PIECES] = {11,16,15,13};
            const int most = LIKE[p] * PLATES[m - OLD_METALS].factor;
            assert(most > 8 * ONE_HIT && !armorSpent(most / 2,most) && armorSpent(most - ONE_HIT,most) && !armorSpent(most - ONE_HIT - 1,most) && !armorSpent(most - ONE_HIT - most / 4,most));
        }
        assert(!isTool(toolOf(m,ROD)) && !isPart(toolOf(m,ROD)) && *dish::partName(METALS[m].ingot));
    }
    for (int d = 0; d < dish::COUNT; ++d) assert(dish::indexOf(dish::itemAt(d)) == d && ids.count(dish::itemAt(d)) == size_t(isPart(dish::itemAt(d))));
    for (int i = 0; i < 2000; ++i) { const int d = dish::indexOf(i); assert(d < dish::COUNT && (d < 0 || dish::itemAt(d) == i)); assert((isPart(i) || isTool(i) || isArmor(i)) == (ids.count(i) == 1)); }
    // Saved worlds: these numbers may never move.
    assert(toolOf(0,PICK) == 1320 && toolOf(6,HAMMER) == 1346 && partOf(6,ROD) == 1313 && partOf(0,AXE) == 1348 && toolOf(0,AXE) == 1362 && toolOf(6,SHOVEL) == 1375);
    assert(partOf(7,PICK) == 1441 && armorOf(7,0) == 1447 && toolOf(7,PICK) == 1451 && toolOf(7,SHOVEL) == 1455 && METALS[8].ingot == 1456 && partOf(8,SHOVEL) == 1462 && toolOf(8,SHOVEL) == 1471 && !isNew(1472));
    for (int i = 1200; i < 1600; ++i) if (i < NEW_END || i % 16 != 14) assert(tree::axe(i) == (isTool(i) && kindOf(i) == AXE));
    assert(flintInstead(SHOVEL,13,13) && !flintInstead(PICK,13,13) && !flintInstead(SHOVEL,13,318) && !flintInstead(SHOVEL,3,3));
    assert(dish::itemAt(dish::COUNT - 1) == partOf(METAL_COUNT - 1,SHOVEL) && dish::itemAt(dish::THIRD) == partOf(OLD_METALS,PICK) && dish::itemAt(dish::THIRD - 1) == LATE_TOOL - 1 && dish::FIRST + dish::EARLY == FIRST_PART + 4 * OLD_METALS && FIRST_TOOL >= dish::FIRST + dish::EARLY && !isTool(TOOL_END) && !isPart(FIRST_PART - 1));
    for (int a = 0; a < 3; ++a) assert(std::string(dish::LIST[dish::EMBER_STEEL + a - dish::FIRST].id) == METALS[4 + a].id && METALS[4 + a].ingot == dish::EMBER_STEEL + a);

    for (int head = 0; head < METAL_COUNT; ++head) for (int handle = WOOD; handle < METAL_COUNT; ++handle) for (int k = 0; k < KINDS; ++k) if (k != ROD) {
        const Tool t = {(signed char)head,(signed char)handle,(signed char)k};
        int levels = 0;
        for (int tr = 0; tr < METAL_COUNT; ++tr) levels += t.level(tr);
        assert(levels == 1 + (handle != WOOD) && t.level(head) >= 1);
        const int most = usesOf(head,k);
        assert(most > 0 && most < 32767 && mendOf(t,most) > 0);
        for (int used = 0; used <= most; used += 7) {
            assert(sparedOf(t,used,most) >= 0 && sparedOf(t,used,most) <= 94);          // nothing lasts for ever
            assert(used == 0 || sparedOf(t,used,most) >= sparedOf(t,used - 1,most));
            const int n = ingotsFor(t,used,most);
            assert(used ? n >= 1 && n <= 5 && n * mendOf(t,most) >= used : n == 0);
        }
    }
    assert(sparedOf({3,WOOD,PICK},0,900) == 50);
    // Fierce: ores and iron blocks as before, obsidian four or six times as fast, bedrock (-1) never.
    assert(forceOf({FIERCE,WOOD,PICK},3) == 1 && forceOf({FIERCE,WOOD,PICK},5) == 1 && forceOf({FIERCE,WOOD,PICK},50) == 4 && forceOf({FIERCE,FIERCE,PICK},50) == 6 &&
           forceOf({FIERCE,WOOD,PICK},-1) == 1 && forceOf({STEEL_HEAD,WOOD,PICK},50) == 1 && forceOf({FIERCE,FIERCE,PICK},10) == 2);
    assert(swiftOf({SWIFT,WOOD,PICK}) == 1 && swiftOf({SWIFT,SWIFT,PICK}) == 2 && !swiftOf({FIERCE,WOOD,PICK}) && rageOf({SWIFT,FIERCE,SWORD}) == 8);
    // Both are worth the trip, and the user's netherite (2031 uses, armour 37 and 3) stays ahead of them.
    assert(METALS[SWIFT].speed > 8 && METALS[SWIFT].damage > METALS[TOUGH].damage && METALS[SWIFT].damage < METALS[FIERCE].damage && PLATES[0].factor == 33 && PLATES[0].tough == 2 && METALS[FIERCE].uses > 1561 && METALS[FIERCE].uses < 2031 && METALS[FIERCE].damage > 3 && PLATES[1].factor > 33 && PLATES[1].factor < 37 && PLATES[1].tough > 2 && PLATES[1].tough < 3);

    // A block that drops itself never doubles, or placing and mining it would make metal from nothing.
    for (int b = 0; b < 320; ++b) assert((b > 255 || !doubles(b,b)) && !doubles(b,0x300 + b));
    assert(doubles(56,264) && doubles(15,265) && doubles(280,1100) && !doubles(1,265) && !doubles(4,1));

    // The face the hammer sees, against a slow walk along the look.
    std::mt19937 rng(5);
    std::uniform_real_distribution<double> u(0,1);
    int faces[3] = {0,0,0};
    for (int i = 0; i < 200000; ++i) {
        const int block[3] = {int(rng() % 9) - 4,int(rng() % 9) - 4,int(rng() % 9) - 4};
        const double eye[3] = {u(rng),u(rng),u(rng)}, goal[3] = {block[0] + u(rng),block[1] + u(rng),block[2] + u(rng)};
        const double d[3] = {goal[0] - eye[0],goal[1] - eye[1],goal[2] - eye[2]}, len = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (len < 1.8) continue;
        const float yaw = float(atan2(-d[0],d[2]) * 180 / PI) + 360.0f * (int(rng() % 5) - 2), pitch = float(-asin(d[1] / len) * 180 / PI);
        double look[3];
        lookOf(yaw,pitch,look);
        for (int a = 0; a < 3; ++a) assert(fabs(look[a] - d[a] / len) < 1e-4);
        double best = -1; int want = -1;
        for (int a = 0; a < 3; ++a) if (look[a] != 0) { const double t = ((look[a] > 0 ? block[a] : block[a] + 1) - eye[a]) / look[a]; if (t > best) { best = t; want = a; } }
        double second = -1;
        for (int a = 0; a < 3; ++a) if (a != want && look[a] != 0) second = std::max(second,((look[a] > 0 ? block[a] : block[a] + 1) - eye[a]) / look[a]);
        if (best - second < 1e-3) continue;                                             // an edge may go either way
        const int face = faceAxis(eye,look,block);
        double enter = best, leave = 1e9;
        for (int a = 0; a < 3; ++a) if (look[a] != 0) leave = std::min(leave,((look[a] > 0 ? block[a] + 1 : block[a]) - eye[a]) / look[a]);
        if (leave - enter < 1e-3) continue;                                             // only a corner
        assert(face == want);
        ++faces[face];
        int out[8][3];
        assert(plane(face,block,out) == 8);
        std::set<std::string> cells;
        for (const auto &c : out) {
            assert(c[face] == block[face]);
            int far = 0;
            for (int a = 0; a < 3; ++a) { assert(abs(c[a] - block[a]) <= 1); far += c[a] != block[a]; }
            assert(far && cells.insert(std::to_string(c[0]) + "," + std::to_string(c[1]) + "," + std::to_string(c[2])).second);
        }
    }
    assert(faces[0] > 10000 && faces[1] > 10000 && faces[2] > 10000);
    const double eye[3] = {0.5,1.6,0.5}, down[3] = {0,-1,0};
    const int aside[3] = {3,0,0};
    assert(faceAxis(eye,down,aside) == 1);                                              // a late press still has an answer
    assert(comesAlong(1.5f,3.0f) && !comesAlong(1.5f,50.0f) && comesAlong(50.0f,50.0f) && !comesAlong(1.5f,-1.0f));

    // A tool never breaks: whatever it does, the last use leaves it worn out, and one ingot brings it back.
    for (int m = 0; m < METAL_COUNT; ++m) for (int k = 0; k < KINDS; ++k) if (k != ROD) for (int mix = 0; mix < 4; ++mix) {
        const int full = usesOf(m,k);
        int used = 0, steps = 0;
        for (; !wornOut(used,full); ++steps) { const bool hit = (steps + mix) % (mix + 1) == 0; used = lastUse(k,hit,used,full) ? full : used + wearOf(k,hit); assert(used <= full && steps <= full); }
        Tool t = {(signed char)m,WOOD,(signed char)k};
        assert(used == full && steps >= full / 2 && !wornOut(used - mendOf(t,full),full));
    }

    // The two blocks share one numbering.
    for (int data = 0; data < dish::V_END; ++data) if (data != dish::V_COUNT) {
        assert(dish::dataOf(dish::keyOfData(data)) == data && blockLabel(dish::keyOfData(data)));
        if (data >= dish::V_FORGE) assert(std::string(dish::stationName(dish::stationOf(data))) == blockLabel(dish::keyOfData(data)));
        for (int f = 0; f < 6; ++f) assert(dish::pictureOf(data,f) >= 0 && dish::pictureOf(data,f) < dish::PICTURES);
    }
    for (int s = 0; s < 4; ++s) assert(dish::pictureOf(dish::V_SMELTER + s,2 + s) == dish::P_SMELTER_FRONT && dish::pictureOf(dish::V_SMELTER_LIT + s,2 + s) == dish::P_SMELTER_LIT);
    assert(dish::dataOf(289 << 4) == -1 && dish::heats(dish::SMELTERY,11,0) && !dish::heats(dish::SMELTERY,51,0) && dish::heats(dish::POT,51,0) && dish::heats(dish::BOARD,0,0));
    printf("PASS  %d metals, %d tools, hammer faces %d %d %d\n",int(METAL_COUNT),int(METAL_COUNT * TOOLS_EACH * (METAL_COUNT + 1)),faces[0],faces[1],faces[2]);
}
