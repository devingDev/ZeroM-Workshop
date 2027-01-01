// Optional arguments are the original, top-down 32-bit BMP atlas dumps
// produced by dev atlas. No asset is needed for a clean build or CI.
#include "../src/workshop_atlas.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <cstring>

static void checkItems(const std::vector<uint8_t> &bytes, int w, int bgra, int cols=16)
{
    for (const auto &c : workshopCells) {
        if (c.top) continue;
        const uint32_t *pixels = workshopSprite(c.id);
        assert(pixels);
        for (int i = 0; i < 256; ++i) {
            int scale = w / (16 * cols);
            int y = ((c.front / 16) * 16 + i / 16) * scale + scale / 2;
            int x = ((c.front % 16) * 16 + i % 16) * scale + scale / 2;
            const uint8_t *p = bytes.data() + (y * w + x) * 4;
            uint32_t expected = p[3] < 128 ? 0 : 0xff000000u + p[bgra ? 2 : 0] +
                                256 * p[1] + 65536 * p[bgra ? 0 : 2];
            assert(pixels[i] == expected);
        }
    }
}

static void live(const char *path, int items)
{
    uint8_t header[54];
    FILE *file = std::fopen(path, "rb");
    assert(file && fread(header, 1, 54, file) == 54);
    assert(header[0] == 'B' && header[1] == 'M' && header[10] == 54 && header[28] == 32);
    int w, h;
    std::memcpy(&w, header + 18, 4);
    std::memcpy(&h, header + 22, 4);
    assert(w == 256 && h < 0 && -h <= 1088);
    h = -h;
    std::vector<uint8_t> bytes(w * h * 4);
    assert(fread(bytes.data(), 1, bytes.size(), file) == bytes.size());
    std::fclose(file);
    assert(workshopReadAtlas(items, bytes.data(), w, h, h / 16, 1) == (items ? 42 : 17));
    if (items) checkItems(bytes, w, 1);
    for (const auto &c : workshopCells) {
        if (items != !c.top) continue;
        const uint32_t *p = workshopSprite(c.id);
        int visible = 0;
        for (int i = 0; i < 256; ++i) visible += p[i] != 0;
        assert(visible > 10);
        // Check the default game's actual silhouettes independently of the
        // lookup table. In particular, the compass at 0x36 has 140 pixels.
        if (items) {
            static const int silhouettes[][2] = {
                {336,132},{265,132},{266,132},{331,88},{264,118},{388,114},
                {325,128},{326,128},{368,121},{288,55},{154,110},{310,78},{311,132},
                {312,112},{313,86},{278,68},{276,84},{280,37},{263,111},{295,30},{296,117},{287,75},{334,128}
            };
            int expected = 0;
            for (const auto &pair : silhouettes) if (c.id == pair[0]) expected = pair[1];
            assert(!expected || visible == expected);
        }
        if (c.id == 331) {
            assert(visible == 88);
            for (int i = 0; i < 256; ++i) assert(!(p[i] & 0xffff00));
        }
        if (c.id == 325 || c.id == 326) {
            // Full and empty buckets share a silhouette. Only water is blue.
            int blue = 0;
            for (int i = 0; i < 256; ++i) blue += ((p[i] >> 16) & 255) > (p[i] & 255) + 40;
            assert(blue == (c.id == 326 ? 34 : 0));
        }
        std::printf("%d=%d ", c.id, visible);
    }
    std::puts("visible pixels");
}

int main(int argc, char **argv)
{
    assert(workshopAtlasRevision() == 0 && !workshopSprite(0) && !workshopSprite(9999));
    static_assert(WORKSHOP_SPRITES == 59 && sizeof workshopSprites <= 59 * 1024, "sprite budget");
    for (int scale : {1,2,4}) for (int rows : {17,34,68}) for (int bgra : {0,1}) {
        int w = 256 * scale, h = rows * 16 * scale;
        std::vector<uint8_t> bytes(w * h * 4);
        unsigned random = rows + scale + bgra;
        for (auto &v : bytes) {
            random = 1664525u * random + 1013904223u;
            v = (uint8_t)(random >> 24);
        }
        if (rows != 34) {
            assert(workshopReadAtlas(1, bytes.data(), w, h, rows, bgra) == 42);
            checkItems(bytes, w, bgra);
        }
        if (rows != 17) {
            assert(workshopReadAtlas(0, bytes.data(), w, h, rows, bgra) == 17);
            for (const auto &c : workshopCells) if (c.top && c.side) {
                auto sprite = workshopSprite(c.id);
                assert(!sprite[0] && !sprite[15] && !sprite[240] && !sprite[255]);
            }
        }
        auto version = workshopAtlasRevision();
        assert(!workshopReadAtlas(1, nullptr, w, h, rows, bgra));
        assert(!workshopReadAtlas(1, bytes.data(), w, h-1, rows, bgra));
        assert(!workshopReadAtlas(2, bytes.data(), w, h, rows, bgra));
        assert(!workshopReadAtlas(1, bytes.data(), w-1, h, rows, bgra));
        assert(!workshopReadAtlas(0, bytes.data(), w, h, 3, bgra));
        assert(version == workshopAtlasRevision());
    }
    for (int cols : {16,32,64}) for (int rows : {64,128}) for (int bgra : {0,1}) {
        const int w=cols*16, h=rows*16;
        std::vector<uint8_t> bytes(w*h*4);
        for (size_t i=0;i<bytes.size();++i) bytes[i]=uint8_t(i*97+i/71);
        assert(workshopReadAtlas(1,bytes.data(),w,h,rows,bgra)==42);
        checkItems(bytes,w,bgra,cols);
        assert(workshopReadAtlas(0,bytes.data(),w,h,rows,bgra)==17);
        assert(!workshopReadAtlas(0,bytes.data(),w+1,h,rows,bgra));
        assert(!workshopReadAtlas(0,bytes.data(),w,h-1,rows,bgra));
        assert(!workshopReadAtlas(0,bytes.data(),w,0,rows,bgra));
        assert(!workshopReadAtlas(0,bytes.data(),w,h,0,bgra));
        assert(!workshopReadAtlas(0,bytes.data(),24*16,h,rows,bgra));
        assert(!workshopReadAtlas(0,bytes.data(),w,1,rows,bgra));
        assert(!workshopReadAtlas(0,bytes.data(),512,34*16,34,bgra));
    }
    if (argc == 3) { live(argv[1],1); live(argv[2],0); }
    std::printf("PASS  %u atlas uploads, 42 items and 17 blocks, RGBA/BGRA, 1x/2x/4x, %zu bytes\n",
                workshopAtlasRevision(), sizeof workshopSprites);
}
