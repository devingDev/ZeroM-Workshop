// The Big Torch: which places it guards, its list, its saved form and its shape.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include "../../common/include/big_torch.h"
#include "../../common/include/block_labels.h"
#include "../src/things.h"
int main()
{
    static bigTorch::Table t, back;
    assert(t.guard(0,0,0) == -1);
    int cells = 0;
    for (int bx : {0,15,16,-1,-16,-17,4000000}) for (int bz : {0,-1,33}) {
        t = {};
        assert(t.add(0,bx,70,bz) && t.add(0,bx,70,bz) && t.count == 1);
        int guarded = 0;
        for (int x = bx - 90; x <= bx + 90; ++x) for (int z = bz - 90; z <= bz + 90; ++z) {
            const bool in = t.guard(0,x,z) == 0;
            const int cx = x >> 4, cz = z >> 4;
            assert(in == (std::abs(cx - (bx >> 4)) <= 4 && std::abs(cz - (bz >> 4)) <= 4));
            guarded += in;
            ++cells;
        }
        assert(guarded == 144 * 144 && t.guard(-1,bx,bz) == -1 && t.guard(1,bx,bz) == -1);
        assert(t.guard(0,bx + 64,bz - 64) == 0);         // at least four whole chunks in every direction
    }
    t = {};
    for (int i = 0; i < bigTorch::LIMIT; ++i) assert(t.add(i % 3 - 1,i * 1000,i,-i * 1000));
    assert(!t.add(0,5,5,5) && t.add(0,1000,1,-1000) && t.count == bigTorch::LIMIT);
    int d[bigTorch::SAVE_MAX];
    const unsigned n = t.save(d);
    assert(n == bigTorch::SAVE_MAX);
    back.load(d,n);
    assert(back.count == t.count && !std::memcmp(back.list,t.list,sizeof t.list));
    d[1] = 9; d[7] = 300;                                 // two damaged records
    back.load(d,n);
    assert(back.count == t.count - 2);
    for (unsigned bad : {0u,2u,n + 4}) { back.load(d,bad); assert(!back.count); }
    d[0] = 7; back.load(d,n); assert(!back.count);
    back.load(nullptr,5); assert(!back.count);
    // Every other torch on the list still guards after one is dropped while asking.
    t = {};
    for (int i = 0; i < 5; ++i) t.add(0,i,60,0);
    int asked = 0;
    for (int i = t.guard(0,8,8); i >= 0; i = t.guard(0,8,8,i)) { t.drop(i); ++asked; }
    assert(asked == 5 && !t.count);
    using namespace beyond;
    assert(tall(TORCH) == (ZM_BLOCK_BEYOND_TALL << 4 | bigTorch::DATA) && !std::strcmp(blockLabel(tall(TORCH)),"Big Torch"));
    Box b[8];
    const int parts = boxesOf(TORCH,b);
    for (int i = 1; i < parts; ++i) assert(b[i].y0 == b[i - 1].y1);
    assert(b[0].y0 == 0 && b[parts - 1].y1 == 16 && pictureOf(itemOfBlock(ZM_BLOCK_BEYOND_TALL),TORCH) == ART[P_BIG_TORCH]);
    printf("PASS  Big Torch: 9 x 9 chunks, %d places asked, %d torches saved and read back, damaged records left out\n",cells,int(bigTorch::LIMIT));
}
