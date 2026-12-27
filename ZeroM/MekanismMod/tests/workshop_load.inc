// Play every machine job to the end by pressing Square only. The machine is
// simulated with the amounts of the catalogue. Nothing may be lost or doubled.
#include "../src/machine_load.h"
#include "../src/machines.h"
namespace machineLoadTest {
using namespace machineLoad;
using controller::jobSay;
using controller::loadLine;
static void put(Cell &c, int item, int n)
{
    if (!n) return;
    assert(!c.count || c.item == item);
    c = {item,c.count+n};
    assert(c.count <= STACK);
}
static void use(Cell &c, int n) { assert(c.count >= n); if (!(c.count -= n)) c.item = 0; }

// Run until it stops. Infusion points live in m.charged, as batches.
static void work(const WorkshopRecipes &data, const WorkshopProcess *p, Machine &m)
{
    int extra = p->layout.extra, first = p->inputs[0].item, second = p->inputs[1].item;
    auto room = [&](int item) { return !m.out.count || (m.out.item == item && m.out.count < STACK); };
    for (;;) {
        if (p->layout.face == FACE_COKE && extra) {
            if (m.in.item == first && room(extra)) { use(m.in,1); put(m.out,extra,1); }
            else if (m.in.item == second && m.left.item == extra && room(p->product)) { use(m.in,1); use(m.left,1); put(m.out,p->product,1); }
            else return;
            continue;
        }
        bool infused = second && data.items[second].id;
        bool half = p->layout.face == FACE_CARBON && extra;
        int next = half && m.in.item == first ? extra : p->product;
        int cost = first && p->inputs[0].batches ? p->inputs[0].amount : 0;
        if (!m.in.count || m.in.count < cost || !room(next)) return;
        if (infused && !m.charged) {
            if (!m.left.count) return;
            use(m.left,1);
            m.charged = p->inputs[1].batches * (half ? 2 : 1);
        }
        if (infused) --m.charged;
        use(m.in,cost);
        put(m.out,next,next == p->product ? p->yield : 1);
        if (!cost) return;   // the Cloche keeps its plant
    }
}

static void run()
{
    static const WorkshopRecipes data = workshop_recipes::catalogue();
    int jobs = 0, presses = 0, longest = 0, wide = 0, most = 0;
    for (int i=0; i<data.recipeCount; ++i) {
        RecipeList list = recipeList(&data.recipes[i]);
        Supplies s = {};
        for (int r=0; r<list.size; ++r) collect(data,list.item[r],DEPTH,s);
        assert(s.size < KEYS);
        most = std::max(most,s.size);
    }
    for (int k=0; k<data.processCount; ++k) {
        const WorkshopProcess *p = &data.processes[k];
        if (!data.items[p->product].id || p->layout.face == FACE_REACTOR) continue;
        for (int need=1; need<=9; ++need) for (int early : {0,1}) {
            Supplies s = {};
            collect(data,p->product,0,s);
            // Exactly enough of each input, so any waste shows at the end.
            int batches = processBatches(p,need,0);
            for (int i=0; i<processRows(&data,p); ++i)
                if (data.items[p->inputs[i].item].id) *s.find(p->inputs[i].item) = processCost(&p->inputs[i],batches);
            Machine m = {p->machine,{0,0},{0,0},{0,0},0,false};
            int steps = 0;
            while (s.have(p->product) < need) {
                Step step = next(data,p->product,need-s.have(p->product),p->machine,DEPTH,s);
                assert(step.p == p);
                uint32_t word = offer(data,step,m,s,2304);
                if (!word) {                         // wait for the machine
                    Machine before = m;
                    work(data,p,m);
                    assert(memcmp(&before,&m,sizeof m));
                    continue;
                }
                assert(++steps < 40);
                char line[JOB_LINE];
                int brief;
                assert(loadLine(&data,word,line,&brief) == controller::STATUS_GOOD && brief <= int(strlen(line)));
                longest = std::max(longest,int(strlen(line)));
                wide = std::max(wide,brief);
                if (loadKind(word) == LOAD_TAKE) {
                    int item = loadItem(word,0), n = loadCount(word,0);
                    assert(item == p->product && n == m.out.count);
                    use(m.out,n);
                    *s.find(item) += n;
                } else for (int side : {1,0}) {
                    int n = loadCount(word,side), item = loadItem(word,side);
                    if (!n) continue;
                    int moved = m.out.item == item ? std::min(n,m.out.count) : 0;
                    if (moved) use(m.out,moved);
                    int *stock = s.find(item);
                    assert(stock && *stock >= n-moved);
                    *stock -= n-moved;
                    put(side ? m.left : m.in,item,n);
                }
                // A second press before anything changed must not add more.
                step = next(data,p->product,need-s.have(p->product),p->machine,DEPTH,s);
                if (step.p && loadKind(word) == LOAD_ADD) assert(!offer(data,step,m,s,2304));
                if (early) work(data,p,m);
            }
            for (int i=0; i<processRows(&data,p); ++i)
                if (data.items[p->inputs[i].item].id) assert(!s.have(p->inputs[i].item));
            presses += steps;
            ++jobs;
        }
        // No room in the bag, somebody else's item, nothing to give.
        Supplies s = {};
        collect(data,p->product,0,s);
        Step step = {p,4};
        assert(!offer(data,step,{p->machine,{0,0},{0,0},{p->product,3},0,false},s,0));
        assert(loadCount(offer(data,step,{p->machine,{0,0},{0,0},{p->product,3},0,false},s,2),0) == 2);
        assert(!offer(data,step,{p->machine,{0,0},{0,0},{0,0},0,false},s,99));
        // A running machine finishes the batch first. A full or stopped one gives what it has.
        assert(!offer(data,step,{p->machine,{OTHER,1},{0,0},{p->product,3},0,true},s,99));
        assert(offer(data,step,{p->machine,{OTHER,1},{0,0},{p->product,3},0,false},s,99));
        assert(offer(data,step,{p->machine,{OTHER,1},{0,0},{p->product,4},0,true},s,99));
        for (int i=0; i<s.size; ++i) s.count[i] = 64;
        assert(!offer(data,step,{p->machine,{OTHER,1},{OTHER,1},{0,0},0,false},s,99));
        assert(!offer(data,step,{p->machine,{0,0},{0,0},{OTHER,1},0,false},s,99) || p->layout.face == FACE_COKE);
    }
    // The whole way for one casing, seen from the oven.
    int casing = 0;
    while (strcmp(data.items[data.recipes[casing].output].name,"Steel Casing")) ++casing;
    RecipeList list = recipeList(&data.recipes[casing]);
    Supplies s = {};
    for (int r=0; r<list.size; ++r) collect(data,list.item[r],DEPTH,s);
    for (int i=0; i<s.size; ++i) s.count[i] = strcmp(data.items[s.item[i]].name,"Coal") && strcmp(data.items[s.item[i]].name,"Iron Ingot") ? 0 : 10;
    int steel = list.item[0], oven = recipeProcess(&data,steel)->machine;
    Machine m = {oven,{0,0},{0,0},{0,0},0,false};
    for (int press=0; press<3; ++press) {
        uint32_t word = offer(data,next(data,steel,4-s.have(steel),oven,DEPTH,s),m,s,2304);
        char line[JOB_LINE];
        int brief;
        static const char *const want[] = {"Square: add 4 Coal","Square: add 4 Coal Coke + 4 Iron Ingot","Square: take 4 Steel Ingot"};
        assert(loadLine(&data,word,line,&brief) && !strcmp(line,want[press]));
        for (int side : {1,0}) if (int n = loadKind(word) == LOAD_ADD ? loadCount(word,side) : 0) {
            if (m.out.item == loadItem(word,side)) use(m.out,n);
            put(side ? m.left : m.in,loadItem(word,side),n);
        }
        work(data,recipeProcess(&data,steel),m);
        // The line replaces "Make ..." at the oven only.
        uint32_t todo = word;
        BenchWord none = benchResult(casing,BENCH_MISSING);
        assert(jobSay(&data,casing,none,"Coke Oven",&todo,0,line,&brief) == controller::STATUS_GOOD && todo == word);
        for (const char *block : {"Crafting Table","Stone","Crusher"}) {
            todo = word;
            jobSay(&data,casing,none,block,&todo,0,line,&brief);
            assert(!todo && strncmp(line,"Square",6));
        }
        todo = 0;
        assert(jobSay(&data,casing,none,"Coke Oven",&todo,0,line,&brief) == controller::STATUS_WAIT && !strncmp(line,"Make ",5));
    }
    printf("PASS  %d machine jobs with Square alone, %d presses, nothing left over, %d item kinds at most, lines up to %d and %d characters\n",
           jobs,presses,most,longest,wide);
}
}
// What an order can say has to fit on every card.
static void testOrders()
{
    using controller::jobSay;
    char longest[JOB_LINE] = "", say[JOB_LINE];
    WorkshopBench bench = {};
    auto data = workshop_recipes::catalogue(testRecipeIcon,&bench);
    bench.status = [](int) -> const char * { return "Needs water source"; };   // the longest a machine says
    int pages = 0, unpack = 0;
    for (int card = 0; card < data.recipeCount; ++card) if (!recipeOrders(&data,card)) {
        ++unpack;
        assert(recipeList(&data.recipes[card]).size == 1 && data.recipes[card].amount == 9);
    }
    assert(unpack >= 1 && unpack <= 6);
    for (int card = 0; card < data.recipeCount; ++card) {
        page = 0;
        bench.reply = benchResult(card,card % 2 ? BENCH_MISSING : BENCH_MISSING_STORAGE);
        for (int kind = ORDER_NONE; kind <= ORDER_READY; ++kind) {
            const bool item = kind == ORDER_MAKING || kind == ORDER_NEEDS || kind == ORDER_MACHINE || kind == ORDER_STUCK;
            for (int i = 0; i < (item ? data.itemCount : 1); ++i) {
                if (card && i && i % 9 != card % 9) continue;        // every text once, then samples
                const bool machine = i && data.items[i].id >= MACHINE_ITEM_ID && data.items[i].id <= MACHINE_ITEM_ID + 2;
                if ((kind == ORDER_MACHINE || kind == ORDER_STUCK) && i && !machine) continue;
                for (int n : {1, 64, 999}) for (int status : {1}) {
                    bench.order = kind ? orderWord(OrderKind(kind),card,i,kind == ORDER_STUCK ? status : n) : 0;
                    if (kind && !orderSay(&data,bench.order,say)) assert(!"nothing to say");
                    if (kind && strlen(say) > strlen(longest)) strcpy(longest,say);
                    bookPaint(&workshopBook,&data,0,recipeCursor(0,card,0,0,-1),1);
                    ++pages;
                }
            }
        }
        // The order belongs to its own card only, and the line in the world follows it.
        const int other = (card+1) % data.recipeCount;
        assert(!orderKind(bench.order,other) && orderKind(bench.order,card) == ORDER_READY);
        char line[JOB_LINE];
        int brief;
        uint32_t todo = 0;
        assert(jobSay(&data,card,bench.reply,"Storage Controller",&todo,bench.order,line,&brief) == controller::STATUS_GOOD && strstr(line,"parts are ready"));
        assert(jobSay(&data,card,bench.reply,"Storage Controller",&todo,orderWord(ORDER_NEEDS,card,1,12),line,&brief) == controller::STATUS_WAIT && !strncmp(line,"Bring 12 ",9));
        assert(jobSay(&data,card,bench.reply,"Storage Controller",&todo,orderWord(ORDER_NEEDS,other,1,12),line,&brief) == controller::STATUS_WAIT && strncmp(line,"Bring",5));
        assert(!jobSay(&data,card,bench.reply,"Stone",&todo,orderWord(ORDER_NEEDS,card,1,12),line,&brief));
    }
    bookOrder = 0;
    printf("PASS  %d order pages on %d cards, %d only unpack, longest: %s\n",pages,data.recipeCount,unpack,longest);
}
