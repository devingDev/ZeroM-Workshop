// Exercise the exact overlay renderer and controller logic on the host.
// Pass an output directory to write native RGBA framebuffer previews.
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "../src/quick_craft.h"
#include "../../ZeroM-base/include/version.h"
#include "../src/workshop_art.h"
#include "../../PipezMod/include/icon_zerom_disk_16k.h"
#include "../../PipezMod/include/icon_zerom_disk_1k.h"
#include "../../PipezMod/include/icon_zerom_disk_4k.h"
#include "../../PipezMod/include/icon_zerom_disk_64k.h"
#include "../../PipezMod/include/icon_zerom_pipe_blue.h"
#include "../../PipezMod/include/icon_zerom_pipe_brown.h"
#include "../../PipezMod/include/icon_zerom_pipe_cyan.h"
#include "../../PipezMod/include/icon_zerom_pipe_gray.h"
#include "../../PipezMod/include/icon_zerom_pipe_green.h"
#include "../../PipezMod/include/icon_zerom_pipe_light_blue.h"
#include "../../PipezMod/include/icon_zerom_pipe_lime.h"
#include "../../PipezMod/include/icon_zerom_pipe_magenta.h"
#include "../../PipezMod/include/icon_zerom_pipe_orange.h"
#include "../../PipezMod/include/icon_zerom_pipe_pink.h"
#include "../../PipezMod/include/icon_zerom_pipe_purple.h"
#include "../../PipezMod/include/icon_zerom_pipe_silver.h"
#include "../../PipezMod/include/icon_zerom_backpack.h"
#include "../../PipezMod/include/icon_zerom_wand.h"
#include "../../PipezMod/include/icon_zerom_wand_stone.h"
#include "../../PipezMod/include/icon_zerom_pipe_black.h"
#include "../../PipezMod/include/icon_zerom_pipe_white.h"
#include "../../PipezMod/include/icon_zerom_pipe_yellow.h"
#include "../../PipezMod/include/icon_zerom_wireless_grid.h"
static const int PIPE_ID=ZM_BLOCK_PIPEZ, DISK_ID=1020, DISK_TIERS=4, WIRELESS_ID=1030, BACKPACK_ID=1016, WAND_ID=1017, STONE_WAND_ID=1018;
#include "../../PipezMod/src/workshop_art.inc"
#include "../src/workshop_pages.h"

static int page;
#define BOOK_ASSERT(x) do { if (!(x)) { \
    fprintf(stderr, "Workshop page %d (%s), line %d, failed %s\n", page, bookAt(&workshopBook, page)->title, __LINE__, #x); \
    abort(); \
} } while (0)
#define sceClibSnprintf snprintf
#define sceClibMemset memset
#define sceClibMemcpy memcpy
#define WORKSHOP_PALETTE_TEST
static unsigned bookColorProbes;
#if !defined(__ARM_NEON) && !defined(WORKSHOP_PORTABLE_BLIT)
// Run the exact vector copy loop on hosts without ARM intrinsics.
#define WORKSHOP_VECTOR_ROWS
struct uint32x4_t { uint32_t lane[4]; };
static int loads, stores;
static uint32x4_t vld1q_u32(const uint32_t *p)
{
    ++loads;
    uint32x4_t v;
    memcpy(v.lane, p, sizeof v.lane);
    return v;
}
static void vst1q_u32(uint32_t *p, uint32x4_t v)
{
    assert(!((uintptr_t)p & 15));
    memcpy(p, v.lane, sizeof v.lane);
    ++stores;
}
#endif
#include "../../ZeroM-base/src/workshop_view.inc"

// Verify a pixel against the original linear palette, including ties in
// nearest-colour selection after a high-detail pack fills the page.
static void testPalette()
{
    uint32_t palette[256];
    std::copy_n(bookColors,WB_PALETTE,palette);
    unsigned linear = 0, probes = 0, pixels = 0;
    for (int pass=0; pass<4; ++pass) {
        bookResetColors();
        int count = WB_PALETTE;
        auto check = [&](uint32_t color) {
            int ink = WB_PALETTE;
            for (;ink<count;++ink) {
                ++linear;
                if (palette[ink] == color) break;
            }
            if (ink == count) {
                if (count<256) palette[count++] = color;
                else {
                    int distance = 3*256*256;
                    for (int i=0; i<count; ++i) {
                        int d=0;
                        for (int b : {0,8,16}) {
                            int v = int(color>>b & 255)-int(palette[i]>>b & 255);
                            d += v*v;
                        }
                        if (d < distance) { distance=d; ink=i; }
                    }
                }
            }
            assert(bookInk(color)==ink && count==bookColorCount);
        };
        bookColorProbes = 0;
        for (int j=0;j<9;++j) {
            const uint8_t *icon = workshopPages[(pass*9 + j)%workshopCount].icon;
            if (!icon) icon = ZEROM_MEK_MACHINE_WHITE;
            for (int i=0;i<256;++i,icon+=4) {
                if (icon[3]<128) continue;
                check(0xff000000u | icon[0] | icon[1]<<8 | icon[2]<<16);
                ++pixels;
            }
        }
        probes += bookColorProbes;
        unsigned saved = linear;
        for (unsigned i=0;i<768;++i) check(0xff000000u | (i*314159u & 0xffffffu));
        assert(bookColorCount == 256);
        linear = saved;
    }
    assert(probes*5 < linear);
    printf("PASS  Journal icon palette, %u pixels, %u -> %u lookups, identical colours including overflow\n",
           pixels,linear,probes);
}
#include "workshop_tracking.inc"
#include "workshop_panels.inc"

enum { SCE_CTRL_SELECT = 1, SCE_CTRL_LTRIGGER = 2, SCE_CTRL_RTRIGGER = 4, SCE_CTRL_TRIANGLE = 8,
       SCE_CTRL_CROSS = 16, SCE_CTRL_CIRCLE = 32, SCE_CTRL_SQUARE = 64,
       SCE_CTRL_UP = 128, SCE_CTRL_DOWN = 256, SCE_CTRL_LEFT = 512, SCE_CTRL_RIGHT = 1024,
       SCE_CTRL_START = 2048 };
#include "../../ZeroM-base/src/menu_input.h"
#include "../../ZeroM-base/src/hand_wheel.h"

static void testInput()
{
    MenuInput state = {};
    uint64_t now = 1000000;
    auto sample = [&](uint32_t buttons, bool active = false) {
        return menuSample(&state, buttons, now += 16667, active);
    };
    // A normal Select release reaches host options. A chord never does.
    assert(sample(1).hidden & SCE_CTRL_SELECT);
    assert(sample(0).replay);
    now += 100000;
    assert(!sample(0).replay);
    for (uint32_t shoulder : {2u, 4u, 8u}) {
        sample(1);
        assert(sample(1 | shoulder).shortcut == (shoulder == 2 ? MENU_MODS : shoulder == 4 ? MENU_QUESTS : MENU_RECIPES));
        for (int i = 0; i < 90; ++i) {
            auto held = sample(1 | shoulder, true);
            assert(held.shortcut == MENU_NONE && !held.pressed && !held.replay);
        }
        auto released = sample(shoulder, true);
        assert((released.hidden & shoulder) && !released.pressed && !released.replay);
        assert(!sample(0, true).replay);
        assert(sample(shoulder, true).pressed == shoulder);
        assert(!sample(shoulder, true).pressed);
        sample(0, true);
    }
    assert(sample(3, true).shortcut == MENU_MODS);
    assert(!sample(0).replay);
    sample(1, true);
    assert(!sample(0).replay);
    // A closing button stays suppressed until physical release.
    sample(16, true);
    state.swallow |= 16;
    assert(sample(16).hidden & 16);
    sample(0);
    assert(sample(16).pressed == 16);
}

static void testCatalogue()
{
    WorkshopMarks all = 0, route = 0;
    int projects = 0;
    for (auto &q : workshopPages) {
        assert(q.marks && !(q.marks & all));
        assert(!(q.prerequisite & ~all));
        assert(q.chapter < WORKSHOP_CHAPTERS);
        if (!q.icon) {
            auto art = workshopBook.networkIcon(q.marks);
            assert(art && art != ZEROM_CONFIGURATOR);
        }
        if (q.project) ++projects;
        else {
            // No required step should depend on an optional project.
            assert(!(q.prerequisite & ~route));
            route |= q.marks;
        }
        all |= q.marks;
    }
    assert(all == WORKSHOP_ALL && workshopCount == 59 && projects == 31);
    for (int i = 0; i < workshopBook.tipCount; ++i) {
        auto &tip = workshopTips[i];
        assert(!tip.marks && !tip.prerequisite && tip.chapter >= WORKSHOP_CHAPTERS && tip.chapter <= WORKSHOP_TIPS);
        assert(!i || tip.chapter >= workshopTips[i - 1].chapter);
        assert(!bookDone(&tip, 0) && !bookDone(&tip, WORKSHOP_ALL));
        assert(bookQuestIcon(&workshopBook, &tip) && bookAt(&workshopBook, workshopCount + i) == &tip);
    }
    assert(workshopBook.networkIcon(Q_SINK) == ZEROM_PIPE_GRAY);
    // Crops has seven projects sharing a row. Check the
    // label widths and margins on the narrower 720x408 display.
    for (int chapter = 0; chapter <= WORKSHOP_TIPS; ++chapter) {
        auto layout = bookLayout(&workshopBook, chapter);
        int previousRight = 0;
        for (int i = layout.first; i < layout.first + layout.mainCount + layout.projects; ++i) {
            auto &q = *bookAt(&workshopBook, i);
            assert(q.chapter == chapter && bool(q.project) == (i >= layout.first + layout.mainCount));
            if (i == layout.first + layout.mainCount) previousRight = BOOK_PROJECT_MARGIN;
            int half = bookWidth(q.label) / 2, x = bookNodeX(layout, i);
            if (x - half < previousRight + 2 || x + half > BOOK_MAP_WIDTH - 2) fprintf(stderr,"label %s: %d to %d after %d\n",q.label,x - half,x + half,previousRight);
            assert(x - half >= previousRight + 2 && x + half <= BOOK_MAP_WIDTH - 2);
            previousRight = x + half;
        }
    }
    assert((route & 0x1fffffu) == (0x1fffffu & ~Q_BUILDER));
    assert(workshopPages[bookNext(&workshopBook, route, -1)].project);
    WorkshopMarks marks = 0;
    for (int i = 0; i < workshopCount; ++i) {
        int next = bookNext(&workshopBook, marks, -1);
        auto &q = workshopPages[next];
        assert(!bookDone(&q, marks) && !(q.prerequisite & ~marks));
        marks |= q.marks;
    }
    assert(marks == all);
}

static int goalPage(WorkshopMarks mark)
{
    for (int i = 0; i < workshopCount; ++i)
        if (workshopPages[i].marks == mark) return i;
    std::abort();
}

// Only the server publishes. Display and input read independently on the
// 32-bit Vita. Deliberately vary both words and wrap the generation counter.
static void testSnapshots()
{
    WorkshopBook snapshot = {};
    snapshot.generation = UINT32_MAX - 100;
    auto publish = [&](uint32_t value) {
        workshopPublish(&snapshot, (WorkshopMarks(~value) << 32) | value);
    };
    publish(0);
    std::atomic<int> ready(0);
    std::atomic<bool> finished(false);
    std::thread readers[2];
    for (auto &reader : readers) reader = std::thread([&]() {
        ++ready;
        BookCursor previous = 0;
        do {
            WorkshopMarks got = workshopRead(&snapshot);
            assert(uint32_t(got >> 32) == ~uint32_t(got));
            assert(uint32_t(got) >= previous);
            previous = uint32_t(got);
        } while (!finished.load());
    });
    while (ready.load() != 2) std::this_thread::yield();
    for (uint32_t i = 1; i <= 200000; ++i) publish(i);
    finished.store(true);
    for (auto &reader : readers) reader.join();
    assert(uint32_t(workshopRead(&snapshot)) == 200000);
    puts("PASS  200000 paired progress updates, two readers and generation wrap");
}

static void testMainRoute()
{
    const auto *book = &workshopBook;
    WorkshopMarks marks = 0;
    BookCursor cursor = BOOK_AUTO;
    int main = 0;
    for (int i = 0; i < workshopCount; ++i) {
        auto &q = workshopPages[i];
        if (q.project) continue;
        assert(bookPage(book, marks, cursor) == i);
        assert(bookNext(book, marks, -1) == i);
        assert(!(q.prerequisite & ~marks));
        cursor = bookMove(book, marks, cursor, BOOK_RIGHT);
        marks |= q.marks;
        ++main;
    }
    assert(main == 28 && cursor == 0);
    auto nextMark = [=](WorkshopMarks start, BookAction action) {
        return workshopPages[bookMove(book, 0, goalPage(start), action)].marks;
    };
    assert(nextMark(Q_HEAT, BOOK_RIGHT) == Q_CONTROLLER);
    assert(nextMark(Q_CONTROLLER, BOOK_RIGHT) == Q_CABLE);
    assert(nextMark(Q_CABLE, BOOK_RIGHT) == Q_GRID);
    assert(nextMark(Q_GRID, BOOK_RIGHT) == Q_INFUSER);
    assert(nextMark(Q_GRID, BOOK_DOWN) == Q_STORAGE_CRAFT);
    assert(nextMark(Q_STORAGE_CRAFT, BOOK_UP) == Q_GRID);
    assert(nextMark(Q_DRIVE, BOOK_LEFT) == Q_REMOTE);
    assert(nextMark(Q_REMOTE, BOOK_RIGHT) == Q_DRIVE);
    assert(bookNext(book, UINT32_MAX, -1) == goalPage(Q_CABLE));
    assert(bookNext(book, WORKSHOP_ALL, -1) == goalPage(Q_FLIGHT));
    assert(bookNext(book, Q_CONTROLLER | Q_CABLE | Q_GRID, 1) == goalPage(Q_DRIVE));
    puts("PASS  Main route visits all 28 goals in order, Storage after Heat, old save resumes at Cable");
}

static void testNavigation(WorkshopMarks marks)
{
    const auto *book = &workshopBook;
    auto move = [=](int index, BookAction action) { return bookMove(book, marks, index, action); };
    const int pages = bookPages(book);
    std::vector<char> visited(pages);
    auto at = [=](BookCursor page) -> const WorkshopQuest & { return *bookAt(book, page); };
    BookCursor current = bookPage(book, marks, BOOK_AUTO);
    for (int i = 0; i < WORKSHOP_TABS; ++i) {
        auto layout = bookLayout(book, at(current).chapter);
        assert(layout.mainCount >= 3 && layout.mainCount <= 7 && layout.projects <= 9);
        BookCursor top = move(current, BOOK_UP);
        assert(!at(top).project && at(top).chapter == at(current).chapter);
        uint32_t position = layout.first;
        for (int j = 0; j < layout.mainCount; ++j) {
            visited[position] = true;
            assert(move(move(position, BOOK_LEFT), BOOK_RIGHT) == position);
            if (layout.projects) {
                uint32_t project = move(position, BOOK_DOWN);
                assert(at(project).project);
                for (int k = 0; k < layout.projects; ++k) {
                    visited[project] = true;
                    project = move(project, BOOK_RIGHT);
                }
            }
            assert(move(move(position, BOOK_OPEN), BOOK_BACK) == position);
            assert(move(position, BOOK_NEXT) == (unsigned)bookNext(book, marks, -1));
            assert(move(position | BOOK_DETAIL, BOOK_R) & BOOK_DETAIL);
            assert((move(position | BOOK_CIRCLE_OK, BOOK_OPEN) & BOOK_CIRCLE_OK));
            position = move(position, BOOK_RIGHT);
        }
        current = move(current, BOOK_R);
    }
    for (char reached : visited) assert(reached);
    const uint32_t beyond = bookNext(book, marks, WORKSHOP_BEYOND);
    const uint32_t tips = bookNext(book, marks, WORKSHOP_TIPS), tools = bookNext(book, marks, WORKSHOP_TOOLS);
    assert(move(goalPage(Q_OVEN), BOOK_L) == tips && at(tips).chapter == WORKSHOP_TIPS && at(move(tips, BOOK_R)).chapter == 0);
    assert(move(tips, BOOK_L) == beyond && move(beyond, BOOK_L) == tools && move(tools, BOOK_L) == (unsigned)workshopCount && at(workshopCount).chapter == WORKSHOP_FOOD);
    assert(at(move(workshopCount, BOOK_L)).chapter == WORKSHOP_CHAPTERS - 1);
}

static void preview(const char *dir, const char *name, int w, int h, BookCursor cursor,
                    WorkshopMarks marks, const WorkshopRecipes *recipes = nullptr)
{
    std::vector<uint32_t> pixels(w * h);
    workshopPublish(&workshopBook, marks);
    assert(bookRender(&workshopBook, recipes, cursor, 1, pixels.data(), w, w, h));
    char path[1024];
    snprintf(path, sizeof path, "%s/workshop-preview-%s-%dx%d.rgba", dir, name, w, h);
    FILE *out = fopen(path, "wb");
    assert(out && fwrite(pixels.data(), 4, pixels.size(), out) == pixels.size());
    fclose(out);
    if (!recipes) return;
    // Replay these exact pages in a fresh process. No drawing cache, mutable
    // icon pointers or screenshots are passed to the second renderer.
    snprintf(path, sizeof path, "%s/frames.tsv", dir);
    out = fopen(path, "ab");
    assert(out);
    BenchWord reply = recipes->bench ? recipes->bench->reply : 0;
    fprintf(out,"workshop-preview-%s-%dx%d.png\t%u %08X%08X %08X%08X %08X%08X 1 %08X\n",
            name,w,h,unsigned(ZEROM_BUILD_NUMBER),unsigned(marks>>32),unsigned(marks),unsigned(cursor>>32),unsigned(cursor),unsigned(reply>>32),unsigned(reply),
            recipes->bench ? unsigned(bookFreeWord(recipes->bench->creative,recipes->bench->taken)) : 0u);
    assert(fclose(out) == 0);
}

static int networkIconReads;
static const uint8_t *countNetworkIcons(WorkshopMarks marks)
{
    ++networkIconReads;
    return workshopNetworkIcon(marks);
}

static void testNoticeCache()
{
    WorkshopBook sample = workshopBook;
    sample.networkIcon = countNetworkIcons;
    constexpr int w = 720, h = 408, pitch = 736;
    std::vector<uint32_t> pixels(pitch * h);
    uint32_t number = goalPage(Q_CABLE) + 1;
    auto alert = [&]() {
        bookNotice(&sample, number, true, pixels.data(), pitch, w, h);
    };
    workshopPublish(&sample, 0);
    assert(!bookPaintNotice(&sample, number));
    assert(!bookPaintNotice(&sample, 0));
    assert(!bookPaintNotice(&sample, workshopCount + 1));
    assert(bookPaintNotice(&sample, WORKSHOP_WELCOME));
    workshopPublish(&sample, Q_CABLE);
    assert(!bookPaintNotice(&sample, WORKSHOP_WELCOME));
    networkIconReads = 0;
    alert();
    auto expected = pixels;
    for (int i = 0; i < 120; ++i) {
        std::fill(pixels.begin(), pixels.end(), 0);
        bookFlightMeter(pixels.data(), pitch, w, h, 640 - i);
        alert();
        assert(std::equal(expected.begin() + 70 * pitch, expected.end(), pixels.begin() + 70 * pitch));
        assert(bookHudValue == 640 - i);
    }
    assert(networkIconReads == 1);
    // A full page or a panel reuses the indexed page and must invalidate the alert.
    assert(bookRender(&sample, nullptr, goalPage(Q_OVEN), 1, pixels.data(), pitch, w, h));
    assert(!bookNoticeCache);
    networkIconReads = 1;       // the chapter pictures of a page read some too
    std::fill(pixels.begin(), pixels.end(), 0);
    alert();
    assert(networkIconReads == 2 && pixels == expected);
    Entry actions[] = {{"Workshop Journal", doNothing, nullptr}};
    Tab tab = {"Home", actions, 1, 0};
    Menu menu = {&tab, 1, 0};
    PanelView home = {&menu, &sample, "ZeroM", PANEL_HOME, ZEROM_BUILD_NUMBER, 7, false, false, false};
    assert(panelRender(&home, pixels.data(), pitch, w, h) && !bookNoticeCache);
    std::fill(pixels.begin(), pixels.end(), 0);
    alert();
    assert(networkIconReads == 3 && pixels == expected);
    workshopPublish(&sample, Q_CABLE | Q_CONTROLLER);
    alert();
    assert(networkIconReads == 4 && pixels != expected);
    bookNoticeCache = nullptr;
    puts("PASS  One network icon lookup through 120 changing flight frames, alert survives menu and panel transitions");
}

static void testNotices()
{
    testNoticeCache();
    BookNotice notice = {};
    resetWorkshop();
    publishWorkshop(0,0);
    assert(bookNoticeActive(&notice,&workshopNotices,1));
    assert(notice.pages == WORKSHOP_WELCOME && !workshopNotices);
    assert(!bookNoticeActive(&notice,&workshopNotices,6000001));
    publishWorkshop(0,0);
    assert(!workshopNotices);
    for (int i=0; i<workshopCount; ++i) {
        const auto &q = workshopPages[i];
        resetWorkshop();
        publishWorkshop(q.marks,q.marks); // loaded from a save
        assert(!bookNoticeActive(&notice,&workshopNotices,8000000));
        WorkshopMarks partial = q.marks & (q.marks-1);
        publishWorkshop(0,partial);
        assert(!workshopNotices);
        publishWorkshop(partial,q.marks);
        assert(bookNoticeActive(&notice,&workshopNotices,8000001));
        assert(notice.pages == unsigned(i + 1));
        assert(!bookNoticeActive(&notice,&workshopNotices,11500001));
        for (int w : {720,960}) {
            const int h = w == 720 ? 408 : 544, pitch = w + 16;
            const uint32_t under = 0x000a0b0c;
            std::vector<uint32_t> fb(pitch*h,under);
            bookFlightMeter(fb.data(),pitch,w,h,640);
            auto flight = fb;
            bookNotice(&workshopBook,notice.pages,1,fb.data(),pitch,w,h);
            assert(!bookCache && bookNoticeCache == &workshopBook && bookHudValue == 640);
            for (int y=0; y<h; ++y)
                for (int x=0; x<pitch; ++x)
                    assert((fb[pitch*y+x]!=flight[pitch*y+x]) ==
                           (y>=70 && y<128 && x>=w-320 && x<w-8));
            bookFlightMeter(fb.data(),pitch,w,h,640);
            assert(std::equal(fb.begin(),fb.begin()+pitch*70,flight.begin()));
            assert(bookRender(&workshopBook, nullptr, i,1,fb.data(),pitch,w,h));
        }
    }
    publishWorkshop(0,WORKSHOP_ALL);
    assert(workshopNotices == unsigned(goalPage(Q_FLIGHT)+1));
    publishWorkshop(Q_FLIGHT,Q_FLIGHT|Q_WIRELESS);
    assert(workshopNotices == unsigned(goalPage(Q_WIRELESS)+1));
    resetWorkshop();
    assert(!bookNoticeActive(&notice,&workshopNotices,0));
    printf("PASS  Workshop first visit and %d completion notices, no repeats on reload, partial kit, simultaneous flight\n", workshopCount);
}

static const WorkshopMarks progressSamples[] = {
    0, 0x1fffffu, 0x7fffffffu, UINT32_MAX, Q_CABLE | Q_GRID,
    UINT64_C(0x5555555555555555), UINT64_C(0xaaaaaaaaaaaaaaaa), WORKSHOP_ALL
};

static void testRender(int w, int h)
{
    constexpr uint32_t sentinel = 0x00ff00ffu;
    const int pitch = w + 16;
    std::vector<uint32_t> pixels(pitch * (h + 2), sentinel);
    auto *base = pixels.data() + pitch;
    for (page = 0; page < bookPages(&workshopBook); ++page) {
        for (WorkshopMarks marks : progressSamples) {
            workshopPublish(&workshopBook, marks);
            for (int view : {0, int(BOOK_DETAIL)}) {
                int cursor = page | view | (page & 1 ? BOOK_CIRCLE_OK : 0);
                assert(bookRender(&workshopBook, nullptr, cursor, 1, base, pitch, w, h));
                // A repaint with the same state must reuse the page.
                assert(bookRender(&workshopBook, nullptr, cursor, 1, base, pitch, w, h));
                assert(bookCachedCursor == (BookCursor)cursor && bookCachedMarks == marks);
            }
        }
    }
    for (int y = 0; y < h + 2; ++y)
        for (int x = 0; x < pitch; ++x)
            assert((pixels[y * pitch + x] == sentinel) == (x >= w || !y || y == h + 1));
    assert(!bookRender(&workshopBook, nullptr, 0, 0, base, pitch, 640, 360));
    assert(!bookRender(&workshopBook, nullptr, 0, 0, base, w - 1, w, h));
    assert(!bookRender(nullptr, nullptr, 0, 0, base, pitch, w, h));

    std::fill(pixels.begin(), pixels.end(), sentinel);
    for (int charge : {-1, 641, 1024 + 950})
        bookFlightMeter(base, pitch, w, h, charge);
    assert(std::all_of(pixels.begin(), pixels.end(), [=](uint32_t c) { return c == sentinel; }));
    for (int charge : {0, 20, 21, 59, 60, 61, 640, 1024, 1024 + 640}) {
        bookFlightMeter(base, pitch, w, h, charge);
        int energy = charge & 1023;
        int color = energy <= 20 ? WB_ROSE : energy <= 60 ? WB_AMBER : WB_TEAL;
        assert(bookPixels[3 + (charge & 1024 ? 1 : 0)][4 + (charge & 1024 ? 4 : 5)] == color);
    }
    for (int y = 0; y < h + 2; ++y)
        for (int x = 0; x < pitch; ++x) {
            bool inside = x >= w - 184 && x < w - 8 && y >= 35 && y < 65;
            assert((pixels[y * pitch + x] != sentinel) == inside);
        }
    for (int reserve : {0,1,60,61,640,10240}) {
        std::fill(pixels.begin(),pixels.end(),sentinel);
        bookFlightMeter(base,pitch,w,h,640+1024+((reserve+1)<<11));
        int color = reserve == 0 ? WB_ROSE : reserve <= 60 ? WB_AMBER : WB_TEAL;
        assert(bookPixels[4][94] == color);
        for (int y=0; y<h+2; ++y)
            for (int x=0; x<pitch; ++x)
                assert((pixels[y*pitch+x]!=sentinel) == (x>=w-320 && x<w-8 && y>=35 && y<65));
    }
}

static void testStride(int w, int h, int pitch, int offset)
{
    constexpr uint32_t untouched = 0x12345678;
    std::vector<uint32_t> fb(pitch * h + 64, untouched);
    int start = offset + 16 - ((uintptr_t)fb.data() / 4) % 16;
    uint32_t *base = fb.data() + start;
    assert(((uintptr_t)base & 63) == (unsigned)(offset * 4));
    bool large = w == 960;
    bookPaint(&workshopBook, nullptr, 0x1fffffu, goalPage(Q_WRENCH) | BOOK_DETAIL, 1);
#if defined(WORKSHOP_VECTOR_ROWS) && !defined(__ARM_NEON)
    loads = stores = 0;
#endif
    bookBlit(base, pitch, WB_W, WB_H, large);
    auto source = [=](int x) {
        return large ? (x / 8) * 3 + (x % 8 >= 3) + (x % 8 >= 5) : x / 2;
    };
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < pitch; ++x) {
            uint32_t color = x < w ? bookColors[bookPixels[source(y)][source(x)]] : untouched;
            assert(base[y * pitch + x] == color);
        }
    }
    assert(base[-1] == untouched && base[h * pitch] == untouched);
#if defined(WORKSHOP_VECTOR_ROWS) && !defined(__ARM_NEON)
    const bool aligned = !offset && !(pitch & 15);
    assert(stores == (aligned ? h * w / 4 : 0));
    assert(loads == (aligned ? WB_H * w / 4 : 0));
    if (aligned)
        printf("PASS  %d x %d journal, %d -> %d source vector loads, %d aligned stores, pixels and padding match\n",
               w,h,h*w/4,loads,stores);
#endif
}

#include "workshop_recipes.inc"
#include "../../ZeroM-base/include/devbag.h"
#include "workshop_starter.inc"
#include "workshop_controller.inc"
#include "workshop_load.inc"
#include "../../common/include/pipez_crafting.h"

// Follow the storage chapter as a player would. Feed each selected card's
// actual output back through the server inventory, including the two goals
// which need a successful interaction after the item has been crafted.
static void testStorageJourney()
{
    resetWorkshop();
    persistence::World world = {Q_OVEN | Q_STEEL | Q_HEAT};
    checkWorkshop(&world, -1);
    const auto data = workshop_recipes::catalogue();
    RecipeTrail trail = {};
    // The sample-in-hand and template Grid must charge the same as Quick
    // Craft. Check all shared pipe and storage recipes, not just Item Pipe.
    int matches = 0;
    for (const auto &p : pipez::patterns) {
        if (p.result.id != ZM_BLOCK_PIPEZ) continue;
        int found = 0;
        for (int k = 0; k < data.recipeCount; ++k) {
            const WorkshopRecipe &r = data.recipes[k];
            const auto &out = data.items[r.output];
            if (out.id != p.result.id || out.aux != p.result.aux) continue;
            assert(r.amount == p.result.count);
            pipez::Ingredient grid[9] = {};
            std::map<std::pair<int,int>,int> expected, actual;
            for (const auto &item : p.inputs)
                if (item.count) expected[{item.id,item.aux}] += item.count;
            for (int cell=0; cell<9; ++cell) {
                const auto &item = data.items[r.cells[cell]];
                if (!item.id) continue;
                grid[cell] = {item.id,1,workshopAux(&item)};
                ++actual[{item.id,workshopAux(&item)}];
            }
            assert(expected == actual && pipez::matchGrid(grid) == &p);
            if (out.aux == 8) {
                assert(grid[4].id == 266);  // gold in the controller, diamond in Universal Pipes
                grid[4].id = 264;
                assert(!pipez::matchGrid(grid));
            }
            ++found;
        }
        assert(found == 1);
        matches += found;
    }
    printf("PASS  %d wired Grid templates and costs match Quick Craft, including a gold Storage Controller\n",matches);
    auto takeCard = [&](WorkshopMarks goal) -> const WorkshopRecipe & {
        WorkshopMarks marks = workshopRead(&workshopBook);
        int index = goalPage(goal);
        if (!workshopPages[index].project) assert(bookPage(&workshopBook, marks, BOOK_AUTO) == index);
        assert(!(marks & goal) && !(workshopPages[index].prerequisite & ~marks));
        BookCursor guide = bookMove(&workshopBook, marks, index, BOOK_OPEN);
        BookCursor cursor = workshopMove(&workshopBook, &data, marks, guide, BOOK_RECIPES, &trail);
        int i = recipeIndex(cursor);
        assert(i >= 0 && i < data.recipeCount);
        const auto &card = data.recipes[i];
        assert(card.marks & goal);
        assert(workshopMove(&workshopBook, &data, marks, cursor, BOOK_BACK, &trail) == guide);
        const auto &result = data.items[card.output];
        inventory[0] = {itemById(result.id), result.aux, card.amount};
        checkWorkshop(&world, -1);
        inventory[0] = {};
        assert(bool(world.milestones & goal) == (goal != Q_STORAGE_CRAFT && goal != Q_REMOTE));
        return card;
    };
    takeCard(Q_CONTROLLER);
    assert(takeCard(Q_CABLE).amount == 8);
    takeCard(Q_GRID);
    assert(bookNext(&workshopBook, world.milestones, -1) == goalPage(Q_INFUSER));
    takeCard(Q_DRIVE);
    takeCard(Q_DISK);
    assert(takeCard(Q_IMPORTER).shapeless);
    assert(takeCard(Q_EXPORTER).shapeless);
    takeCard(Q_REMOTE);
    storageDiscovery(&world, WORKSHOP_REMOTE_OPENED);
    const auto &sample = takeCard(Q_STORAGE_CRAFT);
    const auto &out = data.items[sample.output];
    const auto *pattern = pipez::pattern(out.id, out.aux);
    assert(pattern && pattern->result.count == 8 && sample.amount == 8);
    pipez::Ingredient cells[9] = {};
    for (int i = 0; i < 9; ++i) {
        const auto &item = data.items[sample.cells[i]];
        if (item.id) cells[i] = {item.id, 1, item.aux};
    }
    assert(pipez::matchGrid(cells) == pattern);
    int iron = 2, glass = 1, pipes = 0;
    auto stored = [&](pipez::Ingredient item) -> int & {
        assert(item.id == IRON_INGOT || item.id == GLASS);
        return item.id == IRON_INGOT ? iron : glass;
    };
    auto craft = [&]() {
        auto status = pipez::craft(*pattern, stored, [&](pipez::Ingredient in) {
            stored(in) -= in.count;
            return in.count;
        }, [&](pipez::Ingredient in, int count) {
            stored(in) += count;
            return true;
        }, [&](pipez::Ingredient made) {
            assert(made.id == out.id && made.aux == out.aux);
            pipes += made.count;
            return true;
        });
        if (status == pipez::CRAFTED) storageDiscovery(&world, WORKSHOP_GRID_CRAFTED);
        return status;
    };
    assert(craft() == pipez::CRAFTED && !iron && !glass && pipes == 8);
    assert(craft() == pipez::MISSING && pipes == 8);
    int complete = 0;
    for (const auto &q : workshopPages) if (q.chapter == 1 && bookDone(&q, world.milestones)) ++complete;
    assert(complete == 9 && (world.milestones & Q_PIPE));
    assert(bookNext(&workshopBook, world.milestones, -1) == goalPage(Q_INFUSER));
    persistence::active = nullptr;
    resetWorkshop();
    puts("PASS  All 9 Storage goals via recipe outputs and events, both Grid patterns match, 2 iron + 1 glass = 8 pipes");
}

// Export the actual catalogue and each recipe's native menu location.
// The offline guide never needs a copy of the Vita texture sheets.
static void exportCatalogue()
{
    const auto data = workshop_recipes::catalogue();
    for (int i = 1; i < data.itemCount; ++i) {
        const auto &item = data.items[i];
        assert(item.source < data.itemCount);
        printf("I\t%s\t%d\t%d\t%s\t%s\n",item.name,item.id,item.aux,item.hint,data.items[item.source].name);
    }
    for (int i = 0; i < data.recipeCount; ++i) {
        const auto &card = data.recipes[i];
        const auto list = recipeList(&card);
        printf("R\t%s\t%d\t%s\t%d\t%d\t%s\t%s\t",data.items[card.output].name,
               card.amount,data.categories[card.category],i - recipeRange(&data,i).first + 1,
               card.shapeless,card.station,card.note ? card.note : "");
        for (int cell : card.cells) {
            int k = 0;
            while (k < list.size && list.item[k] != cell) ++k;
            assert(!cell || k < list.size);
            putchar(cell ? 'A' + k : '.');
        }
        for (int j = 0; j < list.size; ++j)
            printf("\t%s\t%d\t1",data.items[list.item[j]].name,list.count[j]);
        putchar('\n');
    }
    for (int i = 0; i < data.processCount; ++i) {
        const auto &p = data.processes[i];
        printf("P\t%s\t%d\t%s\t%s\t%s",data.items[p.product].name,p.yield,
               data.items[p.machine].name,p.steps,p.tip);
        for (const auto &s : p.inputs)
            if (s.item) printf("\t%s\t%d\t%d",data.items[s.item].name,s.amount,s.batches);
        putchar('\n');

        // Reuse the actual in-game diagram. Both passes are exported so a
        // second step can refer to an intermediate from the first step.
        const auto machine = workshopMachine(&p);
        printf("D\t%s\t%d\t%s\t%s\t%s",data.items[p.product].name,machine.powered,
               machine.left ? machine.left : "",machine.centre,machine.right);
        for (const auto &pass : machine.pass)
            for (auto slot : {pass.left,pass.centre,pass.right})
                printf("\t%s\t%d\t%d",slot.item ? data.items[slot.item].name : "",slot.count,slot.source);
        for (auto meter : machine.meters)
            printf("\t%s\t%d\t%d",workshopResourceName(meter.kind),meter.source,meter.change);
        printf("\t%d\n",p.layout.guideRuns);
    }
}

static void pageList(FILE *pages)
{
    const auto data = workshop_recipes::catalogue();
    for (const auto &q : workshopPages) {
        fprintf(pages,"%c\t%s\t%s\n",q.project ? 'P' : 'Q',workshopChapters[q.chapter],q.title);
        int index = guideExample(&data,q.marks);
        if (index >= 0) {
            const auto &example = data.processes[index - data.recipeCount];
            fprintf(pages,"E\t%s\t%s\n",q.title,data.items[example.product].name);
        }
    }
    for (const auto &q : workshopTips) fprintf(pages,"%c\t%s\t%s\n",q.project ? 'U' : 'T',workshopChapters[q.chapter],q.title);
    for (int i=0; i<data.itemCount-1; ++i) {
        const WorkshopIndex &lookup = *data.index;
        int item = lookup.byName[i];
        fprintf(pages,"F\t%s",data.items[item].name);
        for (int j=lookup.offsets[item]; j<lookup.offsets[item+1]; ++j)
            fprintf(pages,"\t%s",data.items[lookup.uses[j]].name);
        putc('\n',pages);
    }
    bool linked[256] = {};
    for (int i=0; i<data.recipeCount; ++i) {
        const auto &r = data.recipes[i];
        fprintf(pages,"R\t%s\t%s\n",data.categories[r.category],data.items[r.output].name);
        auto list = recipeList(&r);
        for (int j=0; j<list.size; ++j) {
            const auto *p = recipeProcess(&data, list.item[j]);
            if (!p || linked[p->product]) continue;
            linked[p->product] = true;
            fprintf(pages,"M\t%s\t%d\t%s\t%s\n",data.items[r.output].name,j,
                    data.items[p->product].name,data.items[p->machine].name);
        }
    }
    assert(std::count(linked, linked+256, true) == 15);
    for (int i = 0; i < data.processCount; ++i) {
        const auto &p = data.processes[i];
        const char *product = data.items[p.product].name;
        fprintf(pages,"B\t%s\t%s\n",product,data.items[p.machine].name);
        for (const auto &s : p.inputs) if (s.item) {
            const auto &part = data.items[s.item];
            const char *link = recipeProcess(&data,s.item) ? "-" :
                               part.source ? data.items[part.source].name :
                               recipeSource(&data,0,s.item) >= 0 ? part.name : "-";
            fprintf(pages,"S\t%s\t%s\t%s\n",product,part.name,link);
        }
    }
}

// Replay only display state from a journal report. No controller events or
// inventory operations. Each input line produces exactly one raw RGBA frame.
static int replayFrames()
{
#ifdef _WIN32
    if (_setmode(_fileno(stdout),_O_BINARY) == -1) return 1;
#endif
    if (previewAtlas(getenv("WORKSHOP_ATLAS"),1))
        assert(previewAtlas(getenv("WORKSHOP_ATLAS"),0));
    WorkshopBench bench = {};
    const auto data = workshop_recipes::catalogue(testRecipeIcon,&bench);
    std::vector<uint32_t> pixels(960*544);
    unsigned version, hi, lo, upper, lower, high, reply, direct, free, width;
    int fields;
    while ((fields = scanf("%u %8x%8x %8x%8x %8x%8x %u %8x %u",&version,&hi,&lo,&upper,&lower,&high,&reply,&direct,&free,&width)) != EOF) {
        static_assert(BENCH_MADE_STORAGE == 15, "all four-bit status values are in use");
        const BookCursor cursor = BookCursor(upper) << 32 | lower;
        if (fields != 10 || version != ZEROM_BUILD_NUMBER || direct > 1 ||
            (width != 720 && width != 960) || recipeIndex(cursor) >= bookEntryCount(&data)) return 2;
        unsigned height = width == 720 ? 408 : 544;
        workshopPublish(&workshopBook,(WorkshopMarks(hi) << 32) | lo);
        bench.reply = BenchWord(high) << 32 | reply;
        bench.creative = free & 1;
        bench.taken = free & 0xff02;
        if (!bookRender(&workshopBook,&data,cursor,direct,pixels.data(),width,width,height)) return 3;
        if (fwrite(pixels.data(),4,width*height,stdout) != width*height || fflush(stdout)) return 4;
    }
    return 0;
}

#include "../src/game_recipes.h"
#include "workshop_everything.inc"

int main(int argc, char **argv)
{
    // Every mode draws the same pictures, also a replay in its own process.
    addPagePictures(crops::pictureOfItem);
    addPagePictures(beyond::pictureOf);
    addPagePictures(testRecipeIcon);
    if (argc == 2 && !strcmp(argv[1],"--frames")) return replayFrames();
    if (argc == 5 && (!strcmp(argv[1],"--controls") || !strcmp(argv[1],"--starter")))
        return controller::run(argv[2],argv[3],argv[4],!strcmp(argv[1],"--starter"));
    if (argc == 2 && !strcmp(argv[1],"--pages")) {
        pageList(stdout);
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1],"--catalogue")) {
        exportCatalogue();
        return 0;
    }
    testPalette();
    testInput();
    controller::testVolumes();
    controller::testHolds();
    controller::testPauseSides();
    controller::testCraftChoice();
    controller::testIdeas();
    controller::testLeaving();
    controller::testJobs();
    controller::testPages();
    controller::testLoad();
    everything::run();
    machineLoadTest::run();
    testOrders();
    testSnapshots();
    testTracking();
    testCatalogue();
    testMainRoute();
    testStorageJourney();
    testNotices();
    for (WorkshopMarks marks : progressSamples) testNavigation(marks);
    testRender(720, 408);
    testRender(960, 544);
    testStride(720, 408, 768, 0);
    testStride(720, 408, 768, 1);
    testStride(720, 408, 771, 7);
    testStride(960, 544, 960, 0);
    testStride(960, 544, 1024, 3);
    testStride(960, 544, 1025, 15);
    for (int i = 1; i < 16; ++i) {
        testStride(720,408,720+i,0);
        testStride(960,544,1024,i);
    }
    testCacheTransitions(720, 408);
    testCacheTransitions(960, 544);
    testPanels(argc == 2 ? argv[1] : nullptr);
    testRecipes(argc == 2 ? argv[1] : nullptr);
    testCraftButtons(argc == 2 ? argv[1] : nullptr);
    if (argc == 2) {
        static const auto data = workshop_recipes::catalogue(testRecipeIcon);
        // The hardware walk reads this independent list of expected titles.
        // Never infer a successful page turn just from a changed screenshot.
        char path[1024];
        snprintf(path,sizeof path,"%s/pages.tsv",argv[1]);
        FILE *pages = fopen(path,"wb");
        assert(pages);
        pageList(pages);
        assert(fclose(pages) == 0);
        const WorkshopMarks heat = Q_OVEN | Q_STEEL | Q_HEAT, wired = heat | Q_CONTROLLER | Q_CABLE | Q_GRID;
        auto show = [&](const char *name, WorkshopMarks goal, WorkshopMarks progress, bool guide = true) {
            preview(argv[1], name, 720, 408, goalPage(goal) | (guide ? BOOK_DETAIL : 0), progress, &data);
        };
        for (int i=0; i<IDEA_COUNT; ++i) {
            char name[20];
            snprintf(name,sizeof name,"ideas-%02d",i);
            preview(argv[1],name,720,408,ideaCursor(IDEA_DIRECT,i),i<3 ? 0 : wired,&data);
            preview(argv[1],name,960,544,ideaCursor(BOOK_CIRCLE_OK,i),WORKSHOP_ALL,&data);
        }
        // Every guide and every goal on the map, for a look at all of them.
        for (int i = 0; i < workshopCount + workshopBook.tipCount; ++i) {
            char name[16];
            snprintf(name, sizeof name, "all-%02d", i);
            preview(argv[1], name, 720, 408, uint32_t(i) | BOOK_DETAIL, wired, &data);
            snprintf(name, sizeof name, "map-%02d", i);
            preview(argv[1], name, 720, 408, uint32_t(i), wired, &data);
        }
        show("start", Q_OVEN, 0, false);
        show("recipe", Q_OVEN, 0);
        show("casing", Q_STEEL_CASING, heat);
        show("osmium", Q_OSMIUM_BLOCK, heat);
        show("carbon", Q_POWER_STEEL, wired | Q_INFUSER);
        show("storage", Q_CABLE, heat | Q_CONTROLLER, false);
        show("controller", Q_CONTROLLER, heat);
        show("cable", Q_CABLE, heat | Q_CONTROLLER);
        show("grid", Q_GRID, wired);
        show("storage-projects", Q_STORAGE_CRAFT, wired | Q_DRIVE | Q_DISK, false);
        show("storage-craft", Q_STORAGE_CRAFT, wired);
        show("drive", Q_DRIVE, wired);
        show("disk", Q_DISK, wired | Q_DRIVE);
        show("import", Q_IMPORTER, wired);
        show("export", Q_EXPORTER, wired);
        show("remote", Q_REMOTE, wired);
        show("power", Q_CIRCUIT, wired | Q_INFUSER, false);
        show("cloche-map", Q_CLOCHE, wired | Q_INFUSER | Q_BIO, false);
        show("cloche-guide", Q_CLOCHE, wired | Q_INFUSER | Q_BIO);
        show("circuit-guide", Q_CIRCUIT, wired | Q_INFUSER);
        preview(argv[1], "circuit-guide", 960, 544, goalPage(Q_CIRCUIT) | BOOK_DETAIL, wired | Q_INFUSER, &data);
        show("wiring", Q_INFUSER, wired);
        show("upgrades", Q_ENERGY, wired | Q_ENRICH);
        show("pipes", Q_WRENCH, wired | Q_PIPE);
        show("channels", Q_UNIVERSAL, wired | Q_PIPE | Q_WRENCH);
        show("filter", Q_FILTER, wired | Q_PIPE | Q_EXTRACT);
        show("crops", Q_SEPARATOR, wired | Q_BIO | Q_CIRCUIT, false);
        show("separator", Q_SEPARATOR, wired | Q_BIO | Q_CIRCUIT);
        show("sink", Q_SINK, wired | Q_SEPARATOR);
        show("gas-tank", Q_GAS_TANK, wired | Q_SEPARATOR | Q_SINK);
        show("quarry", Q_BUILDER, 0x2ff0dff | wired, false);
        show("builder", Q_BUILDER, 0x2ff0dff | wired);
        show("crystals", Q_CRYSTAL, 0x2ff0dff | wired | Q_DISSOLVE | Q_WASHER);
        show("reactor", Q_REACTOR, 0x1fff | wired);
        preview(argv[1], "tips", 720, 408, workshopCount, wired, &data);
        preview(argv[1], "tips", 960, 544, workshopCount + 5, WORKSHOP_ALL, &data);
        for (int i = 0; i < workshopBook.tipCount; ++i) {
            char name[16];
            snprintf(name, sizeof name, "tip-%d", i + 1);
            preview(argv[1], name, 720, 408, (workshopCount + i) | BOOK_DETAIL, wired, &data);
        }
        preview(argv[1], "flight", 960, 544, goalPage(Q_GRAVITY), 0x1fffffff, &data);
        show("module", Q_GRAVITY, 0x1fffffff);
        show("kit", Q_SUIT, 0x7fe2ffff);
        show("pilot", Q_FLIGHT, 0x3fffffff);
        show("complete", Q_FLIGHT, WORKSHOP_ALL, false);
        show("wireless", Q_WIRELESS, WORKSHOP_ALL & ~WorkshopMarks(Q_WIRELESS));
        preview(argv[1], "storage", 960, 544, goalPage(Q_REMOTE), WORKSHOP_ALL, &data);
    }
    printf("PASS  %d quest pages, %d milestones, save isolation, controls, 720x408 and 960x544, flight HUD\n",
           workshopCount, __builtin_popcountll(WORKSHOP_ALL));
    return 0;
}
