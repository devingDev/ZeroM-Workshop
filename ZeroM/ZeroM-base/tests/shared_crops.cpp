#include "../include/plant_book.h"
#include <cassert>
#include <initializer_list>
#include <cstdio>
#include <cstring>
using namespace zgrow;
static const uint16_t art[] = {'s',0};

int main()
{
    plants::Book book = {};
    plants::Family a = {}, b = {};
    for (int i = 0; i < 4; ++i) {
        a.plants[i] = {16*670+i*4,8100+i,i ? 8100+i : 8110,"Pearl",{art,art,art,art},defaults(!i)};
    }
    assert(!book.check(670,a.plants,672));
    assert(book.check(670,a.plants,319));
    assert(book.check(-1,a.plants,672));
    assert(book.check(672,a.plants,700));
    assert(!book.at(-1) && !book.at(672*16) && !book.at(0) && !book.at(671*16));
    auto &q = a.plants[2];
    q.plant = 8103;
    assert(book.check(670,a.plants,672));
    q.plant = 8102;
    q.growth.flags &= ~ZC_GRASS;
    book.add(670,&a);
    assert(book.wild == 3 && !book.grass(-1) && !book.grass(3) && book.grass(2) == &a.plants[3]);
    assert(book.check(670,a.plants,672));
    for (int i=0;i<4;i++) for (int j=0;j<4;j++) {
        const int s = 16*670 + 4*i + j;
        const auto *p = book.at(s);
        assert(p == &a.plants[i] && p == book.seed(p->plant) && canPick(p,s) == (j == 3));
    }
    b.plants[0] = q;
    b.plants[0].state = 284*16;
    assert(book.check(284,b.plants,672));
    b.plants[0].plant = b.plants[0].produce = 0;
    b.plants[0].growth.flags = ZC_MISSING;
    assert(!book.check(284,b.plants,672));
    book.add(284,&b);
    assert(book.at(284*16+3) && !book.at(284*16+4));
    assert(!book.seed(0) && !book.seed(-1) && !book.seed(8192) && !book.seed(8110));
    auto high = [](int n){assert(n>0);return n-1;};
    auto low = [](int n){assert(n>0);return 0;};
    for (bool seeds : {false,true}) {
        auto g = defaults(seeds);
        assert(!check(g,seeds) && !growing(g,3,15,true) && !growing(g,1,8,true));
        assert(growing(g,0,9,false));
        g.flags |= ZC_WET;
        assert(!growing(g,0,9,false) && growing(g,0,9,true));
        auto e = drops(g,seeds,ZC_EARLY,3,high);
        assert(e.seeds == seeds && e.produce == !seeds);
        auto b = drops(g,seeds,ZC_RIPE,3,high);
        assert(b.produce == (seeds ? 5 : 7) && b.seeds == (seeds ? 2 : 0));
        auto h = drops(g,seeds,ZC_USE,0,low);
        assert(h.produce == 1 && !h.seeds);
        g.flags &= ~ZC_FORTUNE;
        g.drops[ZC_USE] = seeds ? ZeroMYield{3,6,2,2} : ZeroMYield{4,7,0,0};
        g.cost = 2;
        assert(!check(g,seeds));
        auto paid = drops(g,seeds,ZC_USE,99,high);
        assert(paid.produce == (seeds ? 6 : 5) && !paid.seeds);
        g.cost = 4;
        assert(check(g,seeds));
        g.cost = 0;
        g.drops[ZC_EARLY] = {2,2,0,0};
        assert(check(g,seeds));
        g.drops[ZC_EARLY] = {};
        assert(!check(g,seeds));
        g.drops[ZC_RIPE] = {1,3,0,0};
        assert(check(g,seeds));
    }
    puts("PASS  Shared crops, high states and items, mixed families, light, wet soil, cost, Fortune, duplicate rejection and missing plants");
}
