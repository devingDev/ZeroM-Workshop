// Render the same block-name plate as the display hook, with guarded rows.
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>
#include "../../common/include/block_labels.h"
#include "../include/version.h"

static void copyRow(void *dst, const void *src, size_t bytes);
#define WORKSHOP_PORTABLE_BLIT
#define BOOK_ASSERT assert
#define sceClibSnprintf snprintf
#define sceClibMemset memset
#define sceClibMemcpy copyRow
#include "../src/workshop_view.inc"
#include "../src/workshop_hud.inc"
enum { SCE_CTRL_LEFT = 0x80, SCE_CTRL_RIGHT = 0x20 };
#undef sceClibMemcpy
#define sceClibMemcpy memcpy
#include "../src/hand_hud.inc"

static const uint32_t guard = 0x6a15c021;
static uint32_t *base;
static int pitch, left, span, written[32];
static void copyRow(void *dst, const void *src, size_t bytes)
{
    assert(src == bookRow);
    if (span) {
        auto offset = static_cast<uint32_t *>(dst) - base;
        int y = offset / pitch;
        assert(y >= 4 && y < 32 && !written[y]);
        written[y] = 1;
        int corner = y < 6 || y >= 30 ? 2 : 0;
        assert(offset % pitch == left + corner);
        assert(bytes == (span - 2 * corner) * sizeof(uint32_t));
    }
    memcpy(dst, src, bytes);
}

static void checkName(const char *name, int width, int height)
{
    std::fill(base, base + 33 * pitch, guard);
    memset(written, 0, sizeof written);
    span = 24 + bookWidth(name) * 2;
    assert(span <= width);
    left = (width - span) / 2;
    hudNameplate(name, 0, 0, base, pitch, width, height);
    for (int y = 4; y < 32; ++y) {
        assert(written[y]);
        const uint32_t *row = base + y * pitch + left;
        assert(row[-1] == guard && row[span] == guard);
        if (!(y & 1)) assert(!memcmp(row, row + pitch, span * sizeof(*row)));
        if (y < 8 || y >= 28) continue;
        int x = 12;
        for (const char *p = name; *p; ++p) {
            assert(*p >= ' ' && *p <= '~');
            unsigned bits = font[*p * 10 + (y - 8) / 2];
            for (int col = 0; col < (*p == ' ' ? 4 : 6); ++col) {
                auto color = bookColors[(bits & (128u >> col)) ? WB_WHITE : WB_INK];
                assert(row[x] == color && row[x + 1] == color);
                x += 2;
            }
        }
        assert(x == span - 12);
    }
    span = 0;
}

// Two lines under the minimap, flush with its right edge at every width.
static void checkMapInfo(int width, int height)
{
    for (const char *where : {"0 5 0","-29999999 255 -29999999"}) for (const char *when : {"0:00  ","23:59  Deep Frozen Ocean","6:05  Plains"})
        for (int night : {0,1}) {
            std::fill(base, base + 70 * pitch, guard);
            hudMapInfo(where,when,night,base,pitch,width,height);
            int left[2] = {width,width}, right[2] = {-1,-1};
            for (int y = 0; y < 70; ++y) for (int x = 0; x < pitch; ++x)
                if (base[y * pitch + x] != guard) {
                    assert(y >= 4 && y < HUD_MAP_ROWS && x < width);
                    const int line = (y - 4) / HUD_DETAIL_ROWS;
                    left[line] = std::min(left[line],x);
                    right[line] = std::max(right[line],x);
                }
            for (int line = 0; line < 2; ++line) assert(right[line] == width - 17 && left[line] > width / 2 + 30);
        }
    std::fill(base, base + 70 * pitch, guard);
    hudMapInfo("1 2 3","6:00  Plains",0,base,pitch,width,HUD_MAP_ROWS - 1);
    hudMapInfo("1 2 3","6:00  Plains",0,base,pitch,599,height);
    assert(std::all_of(base,base + 70 * pitch,[](uint32_t px){return px == guard;}));
}

// The second line keeps clear of the name above and of whatever the corner
// holds: 184 px compact meter, 320 px linked meter or quest notice.
static void checkDetails(int width, int height)
{
    const std::string widest(31,'W'), usual = "Working 45%   20 FE/t";
    for (int corner : {0,184,320})
        for (const auto &text : {widest,usual,std::string("Full")})
            for (int tone : {1,2,3}) {
                std::fill(base, base + 70 * pitch, guard);
                hudDetails(text.c_str(),tone,corner,base,pitch,width,height);
                int left = width, right = -1;
                for (int y = 0; y < 70; ++y) for (int x = 0; x < pitch; ++x)
                    if (base[y * pitch + x] != guard) {
                        assert(y >= 34 && y < 58);
                        left = std::min(left,x);
                        right = std::max(right,x);
                    }
                int w = 20;
                for (char c : text) w += c == ' ' ? 8 : 12;
                assert(right - left + 1 == w && right < width - corner);
                if (!corner) assert(left == (width - w) / 2);
            }
    std::fill(base, base + 70 * pitch, guard);
    hudDetails(nullptr,1,0,base,pitch,width,height);
    hudDetails("",1,0,base,pitch,width,height);
    hudDetails("Off",0,0,base,pitch,width,height);
    hudDetails("Low",1,0,base,pitch,width,57);
    assert(std::all_of(base,base + 70 * pitch,[](uint32_t px){return px == guard;}));
}

// The craft line stays on its own row, off the corner, and shortens whole.
static void checkJobLine(int width, int height)
{
    const std::string brief = "Make Steel Ingot 0/4", whole = brief + " from Coal + Iron Ingot";
    for (int corner : {0,148,320}) for (int below : {0,1}) for (const std::string &text : {brief,whole,std::string(95,'W')}) {
        std::fill(base, base + 90 * pitch, guard);
        hudJob(text.c_str(),20,3,below,corner,base,pitch,width,height);
        int top = below ? 60 : 34, left = width, right = -1;
        for (int y = 0; y < 90; ++y) for (int x = 0; x < pitch; ++x)
            if (base[y * pitch + x] != guard) {
                assert(y >= top && y < top + 24);
                left = std::min(left,x);
                right = std::max(right,x);
            }
        auto span = [](const std::string &s) { int w = 20; for (char c : s) w += c == ' ' ? 8 : 12; return w; };
        int w = span(text) <= width - corner ? span(text) : span(text.substr(0,20));
        assert(right - left + 1 == w && right < width - corner && left >= 0);
    }
    std::fill(base, base + 90 * pitch, guard);
    hudJob("",0,3,0,0,base,pitch,width,height);
    hudJob(whole.c_str(),20,0,0,0,base,pitch,width,height);
    hudJob(whole.c_str(),20,3,1,0,base,pitch,width,83);
    assert(std::all_of(base,base + 90 * pitch,[](uint32_t px){return px == guard;}));
}

// A hunger bar as the game draws it, over any background. Only its dark
// outline matters for finding it.
static void drawBar(uint32_t background, uint32_t outline, int shake, int width, int height)
{
    std::fill(base, base + height * pitch, background);
    for (int i = 0; i < 10; ++i) for (int y = 0; y < 9; ++y) for (int x = 0; x < 9; ++x)
        if (foodShape[y][x] != '.') {
            uint32_t *cell = base + (283 + 2 * y + (i & 1 ? shake : 0)) * pitch + 524 - 16 * i + 2 * x;
            uint32_t color = isdigit((unsigned char)foodShape[y][x]) ? outline : 0xff556677;
            cell[0] = cell[1] = cell[pitch] = cell[pitch + 1] = color;
        }
}

static void checkFood(int width, int height)
{
    const uint64_t bright = 128 << 12, faded = 0;
    std::vector<uint32_t> before;
    auto run = [&](int value, uint64_t now) {
        before.assign(base, base + height * pitch);
        hudFood(value,now,base,pitch,width,height);
        int changed = 0;
        for (int i = 0; i < height * pitch; ++i) if (before[i] != base[i]) {
            int x = i % pitch, y = i / pitch;
            assert(x >= 380 && x < 542 && y >= 281 && y < 303);
            ++changed;
        }
        return changed;
    };
    auto gold = [&] { return int(std::count(base, base + height * pitch, uint32_t(FOOD_GOLD))); };
    enum { OUTLINE = 21 * 4, CELLS = 41 * 4 };
    int full = 20 << 8;
    if (width != 720) {
        std::fill(base, base + height * pitch, 0xff000000u);
        assert(!run(200 | full,bright));
        return;
    }
    for (uint32_t background : {0xfffcfcf6u,0xff000000u,0xff3c5b4cu})
        for (int shake : {0,-2,2}) {
            uint32_t outline = background == 0xfffcfcf6u ? 0xff454544u : 0xff151515u;
            auto fresh = [&] { drawBar(background,outline,shake,width,height); };
            fresh(); assert(!run(-1,bright));
            fresh(); assert(!run(full,bright));                       // no saturation
            fresh(); assert(run(200 | full,bright) == 10 * OUTLINE && gold() == 10 * OUTLINE);
            fresh(); assert(run(50 | full,faded) == 2 * OUTLINE + 12 * 4);
            int last = 0;
            for (int s = 0; s <= 200; ++s) {
                fresh(); run(s | full,bright);
                assert(gold() >= last && (gold() > last || s % 5 != 1));
                last = gold();
            }
            // Food in hand. Four drumsticks are missing, it adds three.
            int held = 100 | 12 << 8 | 6 << 13 | 60 << 18 | 1 << 26;
            fresh(); assert(run(held,faded) == 5 * OUTLINE);          // only what is there now
            fresh(); assert(run(held,bright) == 5 * OUTLINE + 3 * OUTLINE + 3 * (CELLS - OUTLINE));
            fresh(); run(held & ~(1 << 26),bright); assert(gold() == 5 * OUTLINE);
            // Half a drumstick lights only the half with the bone.
            fresh(); int half = run(18 << 8 | 1 << 13 | 1 << 26,bright);
            fresh(); assert(half > 0 && run(19 << 8 | 1 << 13 | 1 << 26,bright) == CELLS - OUTLINE && half < CELLS - OUTLINE);
            fresh(); assert(!run(full | 1 << 26,bright));
        }
    // No hunger bar there, such as while riding: draw nothing.
    std::fill(base, base + height * pitch, 0xff3c8b7cu);
    assert(!run(200 | full,bright));
}

static void checkFrame(int width, int height, int padding, const std::set<std::string> &names)
{
    pitch = width + padding;
    std::vector<uint32_t> screen(pitch * height + 2, guard);
    base = screen.data() + 1;  // also exercise a non-vector-aligned start
    static const WorkshopQuest quest = {1, 0, 0, 0, BOOK_ICON, nullptr, "Heat", "First fire", "", "", ""};
    static WorkshopBook book = {&quest, nullptr, 1, nullptr, 0, {}};
    workshopPublish(&book, quest.marks);
    bookCache = &book;
    bookNoticeCache = nullptr;
    bookHudValue = 720;
    memset(bookPixels, 0x3a, sizeof bookPixels);
    for (const auto &name : names) checkName(name.c_str(), width, height);
    checkDetails(width,height);
    checkJobLine(width,height);
    checkMapInfo(width,height);
    checkFood(width,height);
    assert(bookCache == &book && bookHudValue == 720);
    for (auto &row : bookPixels) for (auto value : row) assert(value == 0x3a);

    // Same time gives the same colors over different backgrounds. Turning
    // rainbow off restores white, even after the colored run.
    const char *name = "Advanced Enriching Factory";
    auto draw = [&](bool rainbow, uint64_t time, uint32_t background) {
        std::fill(base, base + 33 * pitch, background);
        hudNameplate(name, rainbow, time, base, pitch, width, height);
        std::vector<uint32_t> ink;
        for (int i = 0; i < 33 * pitch; ++i)
            if (base[i] != background) ink.push_back(base[i]);
        return ink;
    };
    auto plain = draw(false, 0, guard);
    auto rainbow = draw(true, 0, guard);
    assert(plain != rainbow && rainbow == draw(true, 0, ~guard));
    assert(rainbow != draw(true, 1000000, guard));
    assert(plain == draw(false, 1000000, guard));
    std::vector<uint32_t> top(base, base + 34 * pitch);
    bookFlightMeter(base, pitch, width, height, 640 | 1024);
    bookNotice(&book, 1, true, base, pitch, width, height);
    assert(base[70*pitch+width-315] == bookColors[WB_LINE]);
    assert(bookNoticeCache == &book && bookHudValue == (640 | 1024));
    assert(std::equal(top.begin(), top.end(), base));
    auto withAlerts = screen;
    hudNameplate("Stone", 1, 0, base, pitch, width, height);
    assert(std::equal(withAlerts.begin() + 1 + 32 * pitch, withAlerts.end(), base + 32 * pitch));
    assert(screen.front() == guard && screen.back() == guard);

    auto before = screen;
    hudNameplate(nullptr, 0, 0, base, pitch, width, height);
    hudNameplate("", 0, 0, base, pitch, width, height);
    hudNameplate(name, 0, 0, nullptr, pitch, width, height);
    hudNameplate(name, 0, 0, base, width - 1, width, height);
    hudNameplate(name, 0, 0, base, pitch, width, 31);
    assert(screen == before);
    assert(hudBossInset(-1,width,height) == 0 && hudBossInset(6,width,height) == 0);
    for (int bosses = 0; bosses <= 5; ++bosses) {
        const int rows = hudBossInset(bosses,width,height);
        assert(rows == bosses * (width >= 900 ? 40 : 30));
        assert(rows + 32 < height / 2 - 8);
        std::fill(screen.begin(),screen.end(),guard);
        uint32_t *start = base + rows * pitch;
        hudNameplate("End Stone",0,0,start,pitch,width,height-rows);
        bookFlightMeter(start,pitch,width,height-rows,640 | ((511+1)<<11));
        bookNotice(&book,1,true,start,pitch,width,height-rows);
        assert(std::all_of(base,start+4*pitch,[](uint32_t px){return px == guard;}));
        assert(start[5*pitch+width/2] != guard);
        assert(base[(height/2)*pitch+width/2] == guard);
        assert(screen.front() == guard && screen.back() == guard);
    }
}

// The wheel shows the hotbar's own pictures, inside the screen, apart from each other, and numbers when there is no hotbar.
static void checkWheel()
{
    const int pitch = 736;
    std::vector<uint32_t> screen(pitch * 408,guard);
    auto at = [&](int x, int y) -> uint32_t & { return screen[y * pitch + x]; };
    auto bar = [&](bool there) {
        std::fill(screen.begin(),screen.end(),guard);
        for (int y = 319; there && y < 363; ++y) for (int x = 178; x < 542; ++x) at(x,y) = y < 321 ? 0xff101010 : 0xffb0b0b0;
        for (int i = 0; there && i < WHEEL_SLOTS; ++i) for (int y = 0; y < TILE; ++y) for (int x = 0; x < TILE; ++x) at(TILE_X + 40 * i + x,TILE_Y + y) = 0xff000000u | (i + 1) << 16 | y << 8 | x;
        if (there) for (int y = 319; y < 325; ++y) for (int x = 178; x < 226; ++x) at(x,y) = 0xffffffff;       // the chosen slot's frame
    };
    Wheel w = {0,0,-1,true,0};
    for (bool there : {true,false}) for (int slot = -1; slot < WHEEL_SLOTS; ++slot) {
        w.open = false; wheelDraw(&w,screen.data(),pitch,720,408);
        bar(there);
        const std::vector<uint32_t> old = screen;
        w.open = true; w.slot = slot;
        wheelDraw(&w,screen.data(),pitch,720,408);
        std::vector<int> owner(screen.size(),-1);
        size_t changed = 0;
        for (int i = 0; i < WHEEL_SLOTS; ++i) {
            const int cx = WHEEL_X + WHEEL_R * wheelSpot[i][0] / 100, cy = WHEEL_Y + WHEEL_R * wheelSpot[i][1] / 100, rim = i == slot ? 4 : 2, half = TILE / 2 + rim;
            assert(cx - half >= 0 && cx + half <= 720 && cy - half >= 34 && cy + half < 319);
            for (int y = -half; y < half; ++y) for (int x = -half; x < half; ++x) {
                int &o = owner[(cy + y) * pitch + cx + x]; assert(o < 0); o = i; ++changed;
                const int tx = x + TILE / 2, ty = y + TILE / 2;
                const bool in = tx >= 0 && ty >= 0 && tx < TILE && ty < TILE;
                const uint32_t px = at(cx + x,cy + y);
                if (!in) assert(px == bookColors[i == slot ? WB_TEAL : WB_LINE]);
                else if (there && (i > 1 || ty >= 2)) assert(px == (0xff000000u | (i + 1) << 16 | ty << 8 | tx));
                else if (!there) assert(px == bookColors[WB_INK] || (px == bookColors[WB_WHITE] && tx >= 12 && tx < 24));
            }
        }
        for (size_t i = 0; i < screen.size(); ++i) assert(owner[i] >= 0 || screen[i] == old[i]);
        // Only the first frame is read: the same picture stays when the hotbar changes.
        const uint32_t was = at(WHEEL_X,WHEEL_Y - WHEEL_R);
        for (int x = 182; x < 540; ++x) at(x,340) = guard;
        wheelDraw(&w,screen.data(),pitch,720,408); assert(at(WHEEL_X,WHEEL_Y - WHEEL_R) == was);
        assert(changed);
    }
    w.open = false; wheelDraw(&w,screen.data(),pitch,720,408);
    for (int width : {0,480,719}) { bar(true); const auto old = screen; w.open = true; wheelDraw(&w,screen.data(),pitch,width,408); assert(screen == old); }
    assert(handNoteRead(1u << 24 | NOTE_TOOL << 16 | 7 << 12 | 25,1000) && !strcmp(handNote.text,"Tool: 25 uses left") && handNote.slot == 7 && handNote.until == 3501000);
    assert(!handNoteRead(1u << 24 | NOTE_TOOL << 16 | 7 << 12 | 25,2000));
    assert(handNoteRead(2u << 24 | NOTE_BOOTS << 16 | 1,2000) && !strcmp(handNote.text,"Boots: 1 use left") && handNote.slot < 0);
    assert(handNoteRead(3u << 24 | NOTE_NO_FOOD << 16,2000) && !strcmp(handNote.text,"No food in your bag"));
    assert(handNoteRead(4u << 24 | NOTE_NOT_HUNGRY << 16,2000) && !strcmp(handNote.text,"Not hungry") && !handNoteRead(5u << 24,2000));
    puts("PASS  item wheel: hotbar pictures or numbers, no overlap, nothing else touched, notes");
}

int main()
{
    checkWheel();
    std::set<std::string> names;
    for (int code = 1; code < (319 << 4); ++code)
        if (const char *label = blockLabel(code)) names.insert(label);
    assert(names.count("Granite") && names.count("Coke Oven"));
    const auto version = "ZeroM v" + std::to_string(ZEROM_BUILD_NUMBER);
    names.insert(version + "    Square for crafting    Select + L for mods");
    names.insert(version + "    Select + L for mods");
    names.insert("Spawn check on");
    names.insert("Spawn check off");
    names.insert("Crafting Table   Crouch, empty hand: vanilla");
    checkFrame(720, 408, 0, names);
    checkFrame(720, 408, 16, names);
    checkFrame(960, 544, 13, names);
    printf("PASS  %zu HUD labels and hints, 720/960 widths, exact glyphs, RGB, alerts, 0-5 boss bars and padded rows\n", names.size());
}
