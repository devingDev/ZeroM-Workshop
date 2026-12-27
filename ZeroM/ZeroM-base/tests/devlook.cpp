// The board between the client, server and display threads, and the lookups
// that decide whether a block costs anything at all.
#include "../include/devlook.h"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <thread>
using namespace devlook;

static void handoff()
{
    static Latest<Status> board;
    Status s = {};
    assert(!board.read(s));
    std::atomic<bool> stop(false);
    std::atomic<int> reads(0);
    auto reader = [&] {
        uint32_t last = 0;
        while (!stop.load()) {
            Status v;
            if (!board.read(v)) continue;
            for (char c : v.text) assert(c == char('a' + v.id % 26));
            assert(v.tone == int(v.id) && v.id >= last);
            last = v.id;
            ++reads;
        }
    };
    std::thread a(reader), b(reader);
    uint32_t id = 0;
    while (++id < 300000 || reads.load() < 1000) {
        s.id = id;
        s.tone = int(id);
        memset(s.text, 'a' + id % 26, sizeof s.text);
        board.write(s);
    }
    stop.store(true);
    a.join();
    b.join();
    board.generation = UINT32_MAX;
    board.write(s);
    assert(board.generation == 2 && board.read(s));
    printf("PASS  %u status updates, %d complete reads on two threads, no mixed text\n", id - 1, reads.load());
}

static void targets()
{
    Latest<Pick> board = {};
    Picker picker = {};
    Pick p, seen = {0, ZM_BLOCK_MACHINES << 4 | 1, 0, 5, 64, -9};
    picker.update(board, seen);
    assert(board.read(p) && p.id == 1 && p.same(seen));
    picker.update(board, seen);
    assert(board.read(p) && p.id == 1);
    const uint32_t still = board.generation;
    for (int i = 0; i < 100; ++i) picker.update(board, seen);
    assert(board.generation == still);          // a steady look writes nothing
    Pick away = {};
    picker.update(board, away);
    assert(board.read(p) && p.id == 2 && !p.code);
    picker.update(board, seen);
    assert(board.read(p) && p.id == 3);         // an old answer no longer matches
    for (int Pick::*f : {&Pick::x, &Pick::y, &Pick::z, &Pick::dim, &Pick::code, &Pick::face}) {
        uint32_t before = p.id;
        ++(seen.*f);
        picker.update(board, seen);
        assert(board.read(p) && p.id == before + 1);
    }
    picker.last.id = UINT32_MAX;
    ++seen.x;
    picker.update(board, seen);
    assert(board.read(p) && p.id == 1);

    Pick at = {1, 1, 0, 10, 64, 10};
    assert(near(at, 0, 10.5, 65, 14) && !near(at, 1, 10.5, 65, 14) && !near(at, 0, 10.5, 65, 24));
    int live = 0;
    for (int code = 0; code < 319 * 16; ++code) live += described(code);
    assert(live == 5 * 16 + 8 && !described(1 << 4) && !described(ZM_BLOCK_PIPEZ << 4 | 9));
    puts("PASS  target changes, stale answers, reach, dimension and every block with live status");
}

static void crops()
{
    assert(growth(59 << 4) == 0 && growth(59 << 4 | 7) == 100 && growth(141 << 4 | 3) == 42);
    assert(growth(207 << 4 | 3) == 100 && growth(115 << 4 | 1) == 33);
    assert(growth(127 << 4 | 3) == 0 && growth(127 << 4 | 7) == 50 && growth(127 << 4 | 9) == 100);
    assert(growth(2 << 4) == -1 && growth(0) == -1);
    puts("PASS  growth of wheat, stems, carrots, potatoes, beetroots, nether wart and cocoa");
}

int main()
{
    handoff();
    targets();
    crops();
}
