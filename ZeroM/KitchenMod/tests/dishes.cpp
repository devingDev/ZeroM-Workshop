// Recipes, the pantry, who pays, page texts, pizza slices and shapes.
#include "../src/pantry.h"
#include "../src/trays.h"
#include "../../common/include/block_labels.h"
#include <assert.h>
#include <array>
#include <map>
#include <random>
#include <set>
#include <string>
#include <string.h>
using namespace dish;

static int rich(const char *s)           // as panelRichWidth
{
    int w = 0, side = 0;
    for (; *s; ++s) {
        if (*s == '\t') { w += 8; side = w; }
        else if (*s == PAGE_FAINT) continue;
        else if (*s == PAGE_PICTURE || *s == PAGE_LACKING) { assert(s[1] && s[2] && s[3]); w += 18 + (w > side ? 5 : 0); s += 3; }
        else w += *s == ' ' ? 4 : 6;
    }
    return w;
}
// What lies ready in the stations: against a plain map, and through the save.
static void testTrays()
{
    static Trays t, u;
    t.clear();
    std::map<std::array<int,4>,std::pair<int,int>> want;
    std::mt19937 rng(88);
    const int items[] = {itemAt(0),PIZZA,itemAt(COUNT - 1),tinker::partOf(3,tinker::PICK)};
    long added = 0, refused = 0;
    for (int k = 0; k < 200000; ++k) {
        const std::array<int,4> at = {int(rng() % 6) - 700,int(rng() % 2) * 255,int(rng() % 3) - 1000000,int(rng() % 3) - 1};
        const auto it = want.find(at);
        if (rng() % 5 == 0) {                                   // somebody takes some or all
            Tray *f = t.at(at[0],at[1],at[2],at[3]);
            assert(!f == (it == want.end()));
            if (!f) continue;
            assert(f->item == it->second.first && f->count == it->second.second);
            const int n = 1 + int(rng() % f->count);
            f->count -= n;
            if (!(it->second.second -= n)) want.erase(it);
            continue;
        }
        const int item = items[rng() % 4], n = 1 + int(rng() % 16);
        const int room = it == want.end() ? int(want.size()) < Trays::MOST_TRAYS ? int(Trays::FULL) : 0 : it->second.first == item ? Trays::FULL - it->second.second : 0;
        assert(t.room(at[0],at[1],at[2],at[3],item) == room);
        const bool ok = t.add(at[0],at[1],at[2],at[3],item,n);
        assert(ok == (n <= room));
        if (ok) { auto &w = want[at]; w.first = item; w.second += n; ++added; } else ++refused;
        if (k % 50) continue;
        int words[Trays::MOST_TRAYS * Trays::WORDS];
        const int size = t.pack(words);
        assert(size == int(want.size()) * Trays::WORDS);
        u.unpack(words,size);
        for (const auto &w : want) { const Tray *f = u.at(w.first[0],w.first[1],w.first[2],w.first[3]); assert(f && f->item == w.second.first && f->count == w.second.second); }
        if (size) { words[3] = 1; words[2] |= 255 << 16; u.unpack(words,size); assert(u.pack(words) == size - Trays::WORDS); }       // nonsense in a save is left out
    }
    u.unpack(nullptr,0);
    assert(!u.at(0,0,0,0));
    printf("PASS  output slots: %ld added, %ld refused, saved and read back\n",added,refused);
}
static int width(const std::string &s) { int w = 0; for (char c : s) w += c == ' ' ? 4 : 6; return w; }     // as panelWidth
int main()
{
    testTrays();
    std::set<std::string> ids, names;
    static Pantry p;
    p.fill();
    assert(p.size > 20 && p.size <= Pantry::KEYS);
    std::set<int> crops;
    for (int d = 0; d < COUNT; ++d) {
        const Dish &e = LIST[d];
        assert(ids.insert(e.id).second && names.insert(e.name).second && strlen(e.id) < 24);
        int units = 0, kinds = 0;
        std::set<int> seen;
        for (int i = 0; i < MOST; ++i) {
            const Part &q = e.in[i];
            assert(!q.count == !q.item);
            if (!q.count) continue;
            assert(i == kinds);                                             // no gaps, no doubles
            ++kinds; units += q.count;
            assert(seen.insert(q.item).second && *partName(q.item));
            assert(q.item < FIRST || q.item == TITANIUM || q.item == EMBER || (indexOf(q.item) >= 0 && indexOf(q.item) < d));                   // only dishes made before it, so no circles
            if (q.item >= farm::FIRST_PRODUCE && q.item < farm::FIRST_PRODUCE + farm::CROPS) crops.insert(q.item);
        }
        assert(units <= UNITS && (e.station == NONE) == !kinds && (e.station == NONE) == !e.makes);
        assert((e.effect == 0) == (e.seconds == 0) && (!e.effect || (effectName(e.effect) && e.hunger)));
        assert(e.hunger >= 0 && e.hunger <= 16 && e.saturation <= 1);
        char line[128];
        effectRow(d,line,sizeof line,snprintf);
        assert(rich(line) <= 336 - 22 || (puts(line),false));
        effectText(d,line,sizeof line,snprintf);
        assert(width(line) <= 336 - 35 || (puts(line),false));
    }
    assert(crops.size() == farm::CROPS);                                    // every crop is good for a dish
    assert(std::string(LIST[PIZZA_SLICE].id) == "pizza_slice" && std::string(LIST[PINEAPPLE_SLICE].id) == "pineapple_slice");
    assert(std::string(LIST[PIZZA - FIRST].id) == "pizza" && std::string(LIST[PINEAPPLE_PIZZA - FIRST].id) == "pineapple_pizza");
    assert(std::string(partName(CHEESE)) == "Cheese" && std::string(partName(SAUCE)) == "Tomato Sauce" && std::string(partName(MINCED)) == "Minced Meat" &&
           std::string(partName(DOUGH)) == "Dough" && std::string(partName(PASTA)) == "Raw Pasta" && std::string(partName(PEPPER)) == "Bell Pepper" &&
           std::string(partName(PINEAPPLE)) == "Pineapple" && std::string(partName(CHILI)) == "Chili");
    for (const char *wish : {"Spaghetti and Meatballs","Pizza","Burger"}) assert(names.count(wish));

    // A small world with a bag and a storage. Nothing may be lost, doubled or paid from the wrong place.
    std::mt19937 rng(3);
    long served = 0, refused = 0;
    for (int round = 0; round < 20000; ++round) {
        p.fill();
        for (int i = 0; i < p.size; ++i) { p.stock[i].bag = rng() % 3 ? rng() % 4 : 0; p.stock[i].stored = rng() % 3 ? rng() % 4 : 0; }
        const int d = rng() % COUNT;
        Pay pay[MOST * 5];
        const int lines = p.pay(d,pay), first = p.missing(d,nullptr);
        assert((lines > 0) == (LIST[d].station != NONE && !first) && (p.times(d) > 0) == (lines > 0));
        if (!lines) { ++refused; continue; }
        ++served;
        int stored = 0;
        Pantry after = p;
        for (int l = 0; l < lines; ++l) {
            assert(pay[l].bag >= 0 && pay[l].stored >= 0 && pay[l].bag + pay[l].stored > 0);
            for (int m = 0; m < l; ++m) assert(pay[m].key.id != pay[l].key.id || pay[m].key.aux != pay[l].key.aux);
            stored += pay[l].stored;
            for (int i = 0; i < after.size; ++i) if (after.stock[i].key.id == pay[l].key.id && after.stock[i].key.aux == pay[l].key.aux) {
                after.stock[i].bag -= pay[l].bag; after.stock[i].stored -= pay[l].stored;
                assert(after.stock[i].bag >= 0 && after.stock[i].stored >= 0);
            }
        }
        assert(stored <= UNITS);
        for (const Part &q : LIST[d].in) if (q.count) {
            assert(p.have(q.item) - after.have(q.item) == q.count);
            Key k[5]; int bag = 0, used = 0;
            for (int i = 0, n = choices(q.item,k); i < n; ++i) for (int j = 0; j < p.size; ++j)
                if (p.stock[j].key.id == k[i].id && p.stock[j].key.aux == k[i].aux) { bag += p.stock[j].bag; used += p.stock[j].stored - after.stock[j].stored; }
            assert(used == (q.count > bag ? q.count - bag : 0));            // the storage only fills the gap
        }
        int times = 0;
        for (Pantry left = p; left.pay(d,pay); ++times)
            for (int l = 0; pay[l].key.id && l < MOST * 5; ++l) {
                for (int i = 0; i < left.size; ++i) if (left.stock[i].key.id == pay[l].key.id && left.stock[i].key.aux == pay[l].key.aux) {
                    left.stock[i].bag -= pay[l].bag; left.stock[i].stored -= pay[l].stored;
                }
                pay[l] = {{0,0},0,0};
            }
        assert(times == p.times(d));
        for (int station = NONE; station <= SMELTERY; ++station) {
            int out[COUNT];
            const int n = order(p,station,out);
            std::set<int> all;
            for (int i = 0; i < n; ++i) {
                assert(all.insert(out[i]).second && (!station || LIST[out[i]].station == station));
                assert(!i || p.missing(out[i-1],nullptr) <= p.missing(out[i],nullptr));
                char row[64];
                rowText(p,out[i],row,sizeof row,snprintf);
                assert(strchr(row,'\t') && strlen(row) < 95 && (rich(row) <= 336 - 22 || (printf("%s: %d\n",LIST[out[i]].name,rich(row)),false)));     // the page grows for long rows
            }
            int want = 0;
            for (const Dish &e : LIST) want += e.station != NONE && (station ? e.station == station : e.station <= STOVE);
            assert(n == want);
        }
    }

    assert(slicesOf(V_PIZZA) == 4 && slicesOf(V_PIZZA + 3) == 1 && slicesOf(V_PINEAPPLE) == 4 && slicesOf(V_PINEAPPLE + 3) == 1 && !slicesOf(V_POT));
    for (int data = 0; data < V_COUNT; ++data) {
        Box b[8];
        const int n = boxesOf(data,b);
        const Box all = hull(data);
        assert(n > 0 && n <= 8 && wholeOf(wholeOf(data)) == wholeOf(data) && blockLabel(BLOCK << 4 | data));
        for (int i = 0; i < n; ++i) {
            assert(b[i].x0 >= 0 && b[i].y0 >= 0 && b[i].z0 >= 0 && b[i].x1 <= 16 && b[i].y1 <= 16 && b[i].z1 <= 16);
            assert(b[i].x0 < b[i].x1 && b[i].y0 < b[i].y1 && b[i].z0 < b[i].z1);
            for (int j = 0; j < i; ++j)                                     // boxes never share space, so nothing flickers
                assert(b[i].x0 >= b[j].x1 || b[j].x0 >= b[i].x1 || b[i].y0 >= b[j].y1 || b[j].y0 >= b[i].y1 || b[i].z0 >= b[j].z1 || b[j].z0 >= b[i].z1);
        }
        assert(all.x1 > all.x0 && all.y1 > all.y0);
        for (int f = 0; f < 6; ++f) assert(pictureOf(data,f) >= 0 && pictureOf(data,f) < PICTURES);
        if (stationOf(data)) assert(std::string(stationName(stationOf(data))) == blockLabel(BLOCK << 4 | data));
        else assert(isPizza(data) && sliceItem(data) == FIRST + (data < V_PINEAPPLE ? PIZZA_SLICE : PINEAPPLE_SLICE));
    }
    int fronts = 0;
    for (int f = 2; f < 6; ++f) for (int s = 0; s < 4; ++s) fronts += pictureOf(V_STOVE + s,f) == P_STOVE_FRONT;
    assert(fronts == 4 && hotBelow(BLOCK,V_STOVE + 2) && !hotBelow(BLOCK,V_POT) && !hotBelow(1,0));
    // Looking south (0) the front must face north, and so on, for any number of turns.
    for (int turn = -3; turn <= 3; ++turn)
        for (float off : {-40.0f,0.0f,40.0f}) {
            assert(stoveFacing(360.0f * turn + off) == V_STOVE && stoveFacing(360.0f * turn + 90 + off) == V_STOVE + 3);
            assert(stoveFacing(360.0f * turn + 180 + off) == V_STOVE + 1 && stoveFacing(360.0f * turn + 270 + off) == V_STOVE + 2);
        }
    printf("PASS  %d dishes from %d ingredients, %ld cooked and paid, %ld refused\n",int(COUNT),(p.fill(),p.size),served,refused);
}
