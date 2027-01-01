// One tile at a time must leave graphics memory exactly as the game's full upload would.
#include "../include/atlas_tiles.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>
using namespace atlas;

static std::mt19937 rng(1088);
static int pick(int n) { return int(rng() % unsigned(n)); }

struct Picture {
    int w, h, levels;
    std::vector<std::vector<uint32_t>> cpu;
    std::vector<uint32_t> gpu, full;
    static size_t room(int w, int h, int levels)
    {
        size_t n = 0;
        for (int k = 0, pw = powerOfTwo(w), ph = powerOfTwo(h); k < levels; ++k, pw /= 2, ph /= 2) n += size_t(pw) * ph;
        return n;
    }
    Picture(int width, int height, int count) : w(width), h(height), levels(count)
    {
        for (int k = 0; k < levels; ++k) {
            cpu.emplace_back(size_t(w >> k) * (h >> k));
            for (auto &p : cpu.back()) p = rng();
        }
        gpu.assign(room(w,h,levels) + 64,0xDEADBEEF);
        full = gpu;
        upload(gpu);
    }
    // 818E425E: the level's offset from sizes rounded up to powers of two, then w * h pixels in one piece.
    void upload(std::vector<uint32_t> &out) const
    {
        for (int k = 0; k < levels; ++k) {
            int pw = powerOfTwo(w), ph = powerOfTwo(h);
            size_t offset = 0, next = size_t(pw) * ph;
            for (int i = k; i > 0; --i) {
                pw = (pw + (pw < 0)) >> 1;
                ph = (ph + (ph < 0)) >> 1;
                offset += next;
                next = size_t(pw) * ph;
            }
            memcpy(&out[offset],cpu[k].data(),cpu[k].size() * 4);
        }
    }
    Sheet sheet()
    {
        Sheet s = {w,h,levels,{},gpu.data()};
        for (int k = 0; k < levels; ++k) s.cpu[k] = cpu[k].data();
        return s;
    }
    void blit(int x, int y, int tw, int th)      // 81897FEE on the copy in main memory
    {
        for (int k = 0; k < levels; ++k)
            for (int row = 0; row < th >> k; ++row)
                for (int col = 0; col < tw >> k; ++col)
                    cpu[k][size_t((y >> k) + row) * (w >> k) + (x >> k) + col] = rng();
    }
};

int main()
{
    int tiles = 0;
    static const int sizes[][3] = {{256,1024,5},{256,2048,5},{512,4096,5},{256,1088,5},{256,544,5},{256,272,5},{256,1088,1},{512,2176,5},{256,256,5},{128,48,4}};
    for (auto &size : sizes)
        for (int run = 0; run < 6; ++run) {
            Picture p(size[0],size[1],size[2]);
            for (int step = 0; step < 60; ++step) {
                const int unit = pick(4) ? 16 : 32, x = pick(p.w / unit) * unit, y = pick(p.h / unit) * unit;
                p.blit(x,y,unit,unit);
                assert(copyTile(p.sheet(),x,y,unit,unit));
                ++tiles;
            }
            p.upload(p.full);
            assert(p.gpu == p.full);
        }

    for (int run = 0; run < 4000; ++run) {               // 818A6100, byte by byte
        uint8_t a[68], b[68], out[68], want[68];
        for (int i = 0; i < 68; ++i) a[i] = uint8_t(rng()), b[i] = uint8_t(rng()), out[i] = want[i] = 0x5A;
        const int wa = pick(257), wb = 256 - wa - (wa < 256 && pick(2)), n = pick(17);
        for (int i = 0; i < n * 4; ++i) want[i] = i % 4 == 3 ? a[i] : uint8_t((a[i] * wa + b[i] * wb) >> 8);
        mix(out,a,b,wa,wb,n);
        assert(!memcmp(out,want,sizeof out));
    }

    Picture p(256,1088,5);
    const auto before = p.gpu;
    Sheet s = p.sheet();
    p.blit(0,0,256,1088);
    assert(!copyTile(s,-16,0,16,16) && !copyTile(s,0,-16,16,16) && !copyTile(s,248,0,16,16) && !copyTile(s,0,1080,16,16));
    assert(!copyTile(s,0,0,0,16) && !copyTile(s,0,0,16,0) && !copyTile(s,0,0,512,16));
    auto refuse = [&](void (*change)(Sheet &)) { Sheet bad = s; change(bad); assert(!copyTile(bad,0,0,16,16)); };
    refuse([](Sheet &b) { b.width = 272; });            // the game places these levels by another rule
    refuse([](Sheet &b) { b.gpu = nullptr; });
    refuse([](Sheet &b) { b.cpu[3] = nullptr; });
    refuse([](Sheet &b) { b.levels = 0; });
    refuse([](Sheet &b) { b.levels = 7; });
    refuse([](Sheet &b) { b.gpu = const_cast<uint32_t *>(b.cpu[0]); });    // shared memory: nothing to copy
    assert(p.gpu == before);
    std::printf("Animated tiles: %d copies equal a full upload byte for byte, 13 refusals left memory alone\n",tiles);
}
