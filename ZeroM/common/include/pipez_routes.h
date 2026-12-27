#pragma once
#include "pipez_water.h"
#include "pipez_api.h"
#include "reactor_shell.h"

namespace pipez {
enum Line { ITEM = 0, EXTRACT = 1, RF = 2, FLUID = 3, GAS = 4, UNIVERSAL = 5 };
static int channels(int variant)
{
    switch (variant) {
    case ITEM: return PIPE_ITEMS;
    case RF: return PIPE_RF;
    case FLUID: return PIPE_FLUID;
    case GAS: return PIPE_GAS;
    case UNIVERSAL: return PIPE_ALL;
    default: return storageBlock(variant) ? PIPE_ALL : 0;
    }
}

// Scratch belongs to the server tick thread. Carry only the intersection of
// channels along a path. A second path to a junction can add new channels.
struct Routes {
    // Separate pull and push reachability until all paths have merged.
    static const int PUSH = 32;
    static int faceMask(int face)
    {
        switch (face) {
        case FACE_INPUT: return PIPE_ITEMS;
        case FACE_OUTPUT: return PUSH;
        case FACE_RF: return PIPE_RF;
        case FACE_FLUID: return PIPE_FLUID;
        case FACE_GAS: return PIPE_GAS;
        case FACE_OFF: return 0;
        default: return PIPE_ALL | PUSH;
        }
    }
    struct Node { int x, y, z, mask, variant; };
    static const int LIMIT = 128;
    Node nodes[LIMIT];
    int queue[5 * LIMIT];
    int count, end;

    template<unsigned N>
    static void port(PipePort (&row)[N], int dx, int y, int dz, int face)
    {
        for (auto &p : row) {
            if (!p.faces)
                p = {(int16_t)dx,(int16_t)dz,(uint8_t)y,0};
            if (p.dx == dx && p.dz == dz && p.y == y) {
                p.faces |= (uint8_t)(1 << face);
                return;
            }
        }
    }

    void visit(int x, int y, int z, int variant, int mask)
    {
        int allowed = channels(variant);
        mask &= allowed | ((allowed & PIPE_ITEMS) ? PUSH : 0);
        if (!mask)
            return;
        int i = 0;
        for (; i < count; ++i)
            if (nodes[i].x == x && nodes[i].y == y && nodes[i].z == z)
                break;
        if (i == count) {
            if (count == LIMIT)
                return;
            nodes[count++] = {x, y, z, 0, variant};
        }
        if (mask & ~nodes[i].mask) {
            nodes[i].mask |= mask;
            queue[end++] = i; // at most five new bits per node
        }
    }
    template<class Read>
    int find(Read read, int x, int y, int z, int *ctrl, const int8_t *sides = nullptr,
             int *waterSource = nullptr, PipePorts *ports = nullptr)
    {
        static const int dx[] = {0,0,0,0,-1,1}, dy[] = {-1,1,0,0,0,0}, dz[] = {0,0,-1,1,0,0};
        count = end = 0;
        if (ports) *ports = {};
        bool water = false;
        int root = -1;
        PipePort drills[2] = {};             // they store little, so every cube comes before them
        for (int head = -1; head < end; ++head) {
            Node p = head < 0 ? Node{x,y,z,PIPE_ALL | PUSH,-1} : nodes[queue[head]];
            if (p.variant == 8 && root < 0)
                root = queue[head];
            // A big machine is asked for at its heart, and every place around it counts. After those the heart's own
            // six: the reactor may have a pipe built into its floor.
            const bigMachine::Outline big = head < 0 ? bigMachine::outline(read,x,y,z) : bigMachine::Outline{};
            const int around = bigMachine::places(big);
            for (int at = 0; at < around + 6; ++at) {
                int side = at - around, a, b, c;
                if (at < around) bigMachine::place(big,at,side,a,b,c);
                else a = p.x + dx[side], b = p.y + dy[side], c = p.z + dz[side];
                if (b < 0 || b > 255 || (a == x && b == y && c == z))
                    continue;
                int mask = head < 0 && sides ? faceMask(sides[side]) : p.mask;
                if (!mask) continue;
                int code = read(a,b,c);
                if (renewableWater(code)) {
                    if ((mask & PIPE_FLUID) && (head < 0 || p.variant == FLUID || p.variant == UNIVERSAL)) {
                        if (!water && waterSource)
                            waterSource[0] = a, waterSource[1] = b, waterSource[2] = c;
                        water = true;
                    }
                } else if ((code >> 4) == ZM_BLOCK_PIPEZ) {
                    visit(a,b,c,code & 15,mask);
                } else if (ports && (code >> 4) == ZM_BLOCK_INDUSTRY) {
                    // This is the boundary already read by the pipe walk.
                    // Do not widen a route by walking through an endpoint.
                    const int data = code & 15;
                    if (data == 15 && (mask & PIPE_GAS))
                        port(ports->gas,a-x,b,c-z,side^1);
                    else if (data == 14 && (mask & PIPE_FLUID))
                        port(ports->fluid,a-x,b,c-z,side^1);
                    else if (data >= 4 && data <= 7 && (mask & PIPE_RF))
                        port(ports->power,a-x,b,c-z,side^1);
                } else if (ports && code == (ZM_BLOCK_WORKSHOP << 4 | 10) && (mask & PIPE_RF)) {
                    port(drills,a-x,b,c-z,side^1);
                }
            }
        }
        if (ports) {
            int next = 0;
            for (auto &p : ports->power) if (!p.faces && next < 2) p = drills[next++];
        }
        if (root < 0)
            return water ? PIPE_WATER_SOURCE : 0;
        const Node &n = nodes[root];
        ctrl[0] = n.x; ctrl[1] = n.y; ctrl[2] = n.z;
        int result = n.mask & PIPE_ALL;
        if ((n.mask & PUSH) && !(n.mask & PIPE_ITEMS)) result |= PIPE_ITEMS | PIPE_NO_PULL;
        if ((n.mask & PIPE_ITEMS) && !(n.mask & PUSH)) result |= PIPE_NO_PUSH;
        return result | (water ? PIPE_WATER_SOURCE : 0);
    }
};
} // namespace pipez
