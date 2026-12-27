// Reproduce the original filtered insertion sort for an exact comparison.
static int referenceOrder(int n, uint16_t *order)
{
    int size = 0;
    for (int k = 0; k < n; ++k) {
        if (types[k].count <= 0 || !pipez::contains(gridKeys[k].name,grid.query)) continue;
        int i = size++;
        while (i && kindBefore(k,order[i - 1])) {
            order[i] = order[i - 1];
            --i;
        }
        order[i] = (uint16_t)k;
    }
    return size;
}

static void gridScale()
{
    reset();
    uint16_t expected[MAX_TYPES];
    grid.sort = 0;
    visibleKinds(0);
    for (int i = 0; i < MAX_TYPES; ++i)
        types[i] = {itemById(i+1),i % 16,i+1};
    gridComparisons = 0;
    assert(visibleKinds(MAX_TYPES) == MAX_TYPES);
    unsigned changed = gridComparisons;
    gridComparisons = 0;
    assert(referenceOrder(MAX_TYPES,expected) == MAX_TYPES);
    unsigned old = gridComparisons;
    assert(old == MAX_TYPES*(MAX_TYPES-1)/2 && changed <= MAX_TYPES*10);
    assert(!std::memcmp(expected,typeScratch,sizeof expected));
    gridComparisons = 0;
    assert(visibleKinds(MAX_TYPES) == MAX_TYPES);
    unsigned steady = gridComparisons;
    assert(steady == MAX_TYPES-1 && !std::memcmp(expected,typeScratch,sizeof expected));
    unsigned seed = 911, matches = 0;
    for (int round=0; round<2048; ++round) {
        int n = (round/2)*577 % (MAX_TYPES+1);
        std::memset(typeScratch,0,sizeof typeScratch);
        int added = 0;
        grid.sort = round % 3;
        grid.query[0] = round % 5 == 1 ? u'I' : round % 5 == 2 ? u'd' : round % 5 == 3 ? u'x' : 0;
        for (int i=0; i<n; ++i) {
            seed = seed * 1664525u + 1013904223u;
            int id = 1 + (i*173 + round/23) % 512;
            countStock(itemById(id), i%32, (seed>>12)%17, added);
        }
        assert(added == n);
        for (int i=0; i<n; ++i)
            assert(stockKind(types[i].item,types[i].aux) == &types[i]);
        assert(!stockKind(itemById(1199),0));
        int got = visibleKinds(n);
        assert(got == referenceOrder(n,expected));
        assert(!std::memcmp(expected,typeScratch,sizeof(*expected)*got));
        matches += got;
    }
    std::printf("PASS  Grid order, 2048 catalogues (%u ranked entries), 512 reversed kinds %u -> %u comparisons, stable %u\n",
                matches,old,changed,steady);
}
