// Full chests and missing items. The code before Workshop 55 asked the native insert for every slot of every
// chest. Copies of it stand here as the reference: the results must be the same, slot by slot.
#include <random>
static Container boxes[5];
static bool oldHas(void *c, void *item, int aux)
{
    for (unsigned i = 0; i < size(c); ++i) {
        const Stack &s = at(c,i);
        if (s.item == item && s.count > 0 && !s.tag && s.aux == aux) return true;
    }
    return false;
}
static int oldInsert(void *stack, int count)
{
    void *item = field<void *>(stack,II_ITEM);
    if (!item || count <= 0 || field<void *>(stack,II_TAG)) return 0;
    int aux = auxOfStack(stack), left = count, most = limit(item);
    for (int pass = snet.nStores == 1 ? 1 : 0; pass < 2 && left > 0; pass++)
        for (int s = 0; s < snet.nStores && left > 0; s++) {
            SharedPtr dst = containerAt(&level,snet.stores[s].x,snet.stores[s].y,snet.stores[s].z);
            while (dst.ptr && left > 0 && (pass == 1 || oldHas(dst.ptr,item,aux))) {
                int chunk = left < most ? left : most;
                int accepted = offerStack(dst.ptr,dst.ptr,stack,chunk,snet.stores[s].face);
                left -= accepted;
                if (accepted < chunk) break;
            }
        }
    return count - left;
}
static bool oldMove(void *src, int first, int last, int &next)
{
    for (int slot = first; slot <= last; ++slot) {
        Stack item = at(src,slot);
        if (!item.item || item.count <= 0) continue;
        for (int t = 0; t < net.nDests; ++t) {
            Dest &d = net.dests[(next + t) % net.nDests];
            SharedPtr dst = containerAt(&level,d.x,d.y,d.z);
            if (!dst.ptr || dst.ptr == src || !offerStack(src,dst.ptr,&item,1,d.face)) continue;
            SharedPtr removed = {};
            removeItems(&removed,src,slot,1);
            next = (next + t + 1) % net.nDests;
            return true;
        }
    }
    return false;
}
static bool sameBoxes(const Container *a, const Container *b, int n)
{
    for (int k = 0; k < n; ++k)
        for (int i = 0; i < a[k].size; ++i) {
            const Stack &x = a[k].slots[i], &y = b[k].slots[i];
            const bool ex = !x.item || x.count <= 0, ey = !y.item || y.count <= 0;
            if (ex != ey || (!ex && (x.item != y.item || x.count != y.count || x.aux != y.aux || x.tag != y.tag))) return false;
        }
    return true;
}
static void fullStorage()
{
    std::mt19937 rng(55);
    static int payload;
    auto pick = [&](unsigned n) { return int(rng() % n); };
    auto some = [&](int fullness) {
        if (pick(100) >= fullness) return Stack{};
        const int id = 300 + pick(12), most = limit(itemById(id));
        return stack(id,pick(3) ? most : 1 + pick(most),pick(3) ? 0 : 1,pick(12) ? nullptr : &payload);
    };
    items[303] = 1; items[304] = 16;
    reset();
    world.clear();
    block(0,Y,0,V_CONTROLLER);
    for (int k = 0; k < 5; ++k) block(k+1,Y,0,V_CABLE);
    for (int k = 0; k < 5; ++k) {
        boxes[k].size = k == 2 ? 5 : 27;
        world[{k+1,Y+1,0}] = {{},(54 << 4) | 2,&boxes[k]};
    }
    BlockPos all = {1,Y,0};
    layoutChanged(&level,&all);
    storageWalk(&level,0,Y,0);
    assert(snet.controllers == 1 && snet.nStores == 5 && !nDisks);

    static Container start[5], expected[5];
    int moved = 0, refused = 0;
    for (int run = 0; run < 6000; ++run) {
        temporary.clear();
        const int fullness = run % 3 ? 100 : 80 + pick(21);
        for (auto &b : boxes) for (int i = 0; i < b.size; ++i) b.slots[i] = some(fullness);
        std::copy(boxes,boxes+5,start);
        Stack in = stack(300 + pick(14),1,pick(3) ? 0 : 1);
        const int n = 1 + pick(100);
        const int want = oldInsert(&in,n);
        std::copy(boxes,boxes+5,expected);
        std::copy(start,start+5,boxes);
        const int got = storageInsert(&level,&in,n);
        assert(got == want && sameBoxes(boxes,expected,5));
        want ? ++moved : ++refused;

        // A pull pipe from box 0 into the others.
        std::copy(start,start+5,boxes);
        net.nDests = 4;
        for (int k = 0; k < 4; ++k) net.dests[k] = {k+2,0,uint8_t(Y+1),0};
        int a = pick(4), b = a;
        const bool went = oldMove(&boxes[0],0,26,a);
        std::copy(boxes,boxes+5,expected);
        std::copy(start,start+5,boxes);
        assert(moveOne(&level,&boxes[0],0,26,b,nullptr) == went && (!went || a == b) && sameBoxes(boxes,expected,5));
    }
    assert(moved > 500 && refused > 500);

    // The memory of failures. With only our own traffic every answer is the real one.
    int skipped = 0, skippedPuts = 0, failures = 0;
    for (int run = 0; run < 300; ++run) {
        temporary.clear();
        for (auto &b : boxes) for (int i = 0; i < b.size; ++i) b.slots[i] = some(100);
        tick += 100;
        for (int step = 0; step < 80; ++step) {
            tick += pick(3);
            const int id = 300 + pick(14), aux = pick(3) ? 0 : 1, n = 1 + pick(20);
            const bool put = pick(2);
            if (step % 20 == 19) {      // a player opens a chest. Seen at the latest ten ticks later
                boxes[pick(5)].slots[pick(5)] = some(60);
                tick += StockView::VIEW_TICKS;
            }
            assert(apiOpen(&level,0,Y,0,nullptr) == 1 && storageReady(&level));
            const bool known = put ? knownFull(&level,itemById(id)) : knownMissing(&level,itemById(id),aux);
            skipped += known;
            skippedPuts += known && put;
            std::copy(boxes,boxes+5,start);
            StockView saved[3];
            std::copy(views,views+3,saved);
            const int want = put ? apiInsert(&level,id,aux,n) : apiExtract(&level,id,aux,n);
            failures += !want;
            std::copy(boxes,boxes+5,expected);
            std::copy(start,start+5,boxes);
            std::copy(saved,saved+3,views);
            const int got = put ? machineInsert(&level,id,aux,n) : machineExtract(&level,id,aux,n);
            assert(got == want && (!known || !want) && sameBoxes(boxes,expected,5));
        }
    }
    // Calls are up to two ticks apart here and pulls clear the memory of what is full, so most are first failures.
    assert(skippedPuts > 100 && skipped - skippedPuts > 300);

    // Cost of the worst case: a full chest of one item, 27 slots, against four full chests.
    for (auto &b : boxes) for (int i = 0; i < b.size; ++i) b.slots[i] = stack(3,64);
    for (int i = 0; i < 27; ++i) boxes[0].slots[i] = stack(4,64);
    int next = 0;
    getCalls = cloneCalls = 0;
    assert(!moveOne(&level,&boxes[0],0,26,next,nullptr) && !cloneCalls && getCalls <= 27 + 4*27);
    // Sixteen machines in one tick: only the first failure of each sort looks at the chests.
    tick += 100;
    assert(apiOpen(&level,0,Y,0,nullptr) == 1);
    assert(!machineInsert(&level,5,0,8) && !machineExtract(&level,6,0,1));
    // The memory is a small table hashed by address, and a collision costs a real look. Addresses change on every start.
    int looked = 0;
    for (int m = 0; m < 16; ++m) {
        const bool sure = knownFull(&level,itemById(7+m)) && knownMissing(&level,itemById(7+m),0);
        getCalls = cloneCalls = 0;
        assert(!machineInsert(&level,7+m,0,8) && !machineExtract(&level,7+m,0,1));
        assert(!sure || (!getCalls && !cloneCalls));
        looked += !sure;
    }
    assert(looked <= 3);
    assert(machineExtract(&level,3,0,5) == 5 && machineInsert(&level,3,0,8) == 5 && !machineInsert(&level,3,0,8));
    assert(!machineExtract(&level,9,0,1) && !apiExtract(&level,9,0,1));
    items[303] = items[304] = 0;
    std::printf("PASS  full storage: 12,000 moves as before (%d refused), %d of %d failures answered from memory\n",refused,skipped,failures);
}
