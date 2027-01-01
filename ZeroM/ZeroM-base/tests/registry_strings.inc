// Check the loader against the text the mods passed at startup. Retain a
// separate copy so an overwrite of an earlier entry also fails the test.
static uint32_t registeredIds[MAX_STRINGS];
static uint16_t expectedText[MAX_STRINGS][MAX_STRING_LEN];

static void rememberString(int index, uint32_t id, const uint16_t *text)
{
    registeredIds[index] = id;
    for (int i = 0; text[i]; ++i) expectedText[index][i] = text[i];
}

static int comparisons(uint32_t id)
{
    using namespace loader;
    int n = 0;
    for (unsigned slot = stringBucket(id); stringTable[slot].text; slot = (slot+1) % STRING_BUCKETS) {
        ++n;
        if (stringTable[slot].id == id) break;
    }
    return n;
}

static void checkStrings(const char *group)
{
    using namespace loader;
    int words = 0, hits = 0, misses = 0, worst = 0;
    for (int i = 0; i < stringCount; ++i) {
        const uint16_t *text = lookupModString(registeredIds[i]);
        assert(text && inStringPool(text));
        int pos = 0;
        do { assert(expectedText[i][pos] == text[pos]); } while (text[pos++]);
        words += pos;
        hits += comparisons(registeredIds[i]);
    }
    assert(stringWords == words && hits < 2 * stringCount);
    for (unsigned id = 0; id < 65536u; ++id) {
        assert(!lookupModString(id));
        int n = comparisons(id);
        if (n > worst) worst = n;
        misses += n;
    }
    assert(misses < 65536 && worst < 16);
    std::printf("PASS  %s %d string copies, %d/%d UTF-16 units, zero heap buffers. "
                "ID comparisons for all hits %d -> %d, 65536 absent IDs %d -> %d (worst %d)\n",
                group,stringCount,words,STRING_POOL_WORDS,stringCount*(stringCount+1)/2,hits,
                65536*stringCount,misses,worst);
}

static void stressStrings()
{
    using namespace loader;
    clearModStrings();
    uint16_t a[] = {0x00e9,0x6c34,0xd83c,0xdf3f,0}, empty[] = {0};
    assert(!lookupModString(0) && !registerString(0,empty) && !*lookupModString(0));
    assert(registerString(0,nullptr) == -1 && !*lookupModString(0));
    assert(!registerString(UINT32_MAX,a));
    const uint16_t *copy = lookupModString(UINT32_MAX);
    assert(copy && copy != a && !std::memcmp(copy,a,sizeof a));
    failAllocation = true;
    assert(!registerString(UINT32_MAX,a));
    a[0] = 'x';
    assert(registerString(UINT32_MAX,a) == -1 && lookupModString(UINT32_MAX) == copy);
    assert(copy[0] == 0x00e9 && stringCount == 2);
    failAllocation = false;
    assert(!registerString(UINT32_MAX,a));
    assert(lookupModString(UINT32_MAX)[0] == 'x' && copy[0] == 0x00e9);
    clearModStrings();

    // Force every key through the end of the table. Fill the pool with
    // maximum-sized values and check that a failed overflow leaves no hole.
    uint32_t ids[MAX_STRINGS+1];
    int found = 0;
    for (uint32_t id = 0; found <= MAX_STRINGS; ++id) {
        // Fail promptly if the hash no longer covers the entire table.
        assert(id < uint32_t(4 * STRING_BUCKETS * MAX_STRINGS));
        if (stringBucket(id) == STRING_BUCKETS-1) ids[found++] = id;
    }
    uint16_t text[MAX_STRING_LEN+7];
    for (auto &c : text) c = 'Q'; // deliberately unterminated
    for (int i = 0; i < MAX_STRINGS; ++i) {
        if (stringWords + MAX_STRING_LEN > STRING_POOL_WORDS &&
            (!labels || labels->used + MAX_STRING_LEN > LABEL_WORDS)) {
            failAllocation = true;
            assert(registerString(ids[i],text) == -1 && !lookupModString(ids[i]) && stringCount == i);
            failAllocation = false;
        }
        text[0] = uint16_t(i+1);
        assert(!registerString(ids[i],text));
    }
    assert(!lookupModString(ids[MAX_STRINGS]) && registerString(ids[MAX_STRINGS],a) == -1);
    for (int i = MAX_STRINGS-1; i >= 0; --i) {
        const uint16_t *s = lookupModString(ids[i]);
        assert(s && s[0] == i+1 && s[MAX_STRING_LEN-2] == 'Q' && s[MAX_STRING_LEN-1] == 0);
        assert(!registerString(ids[i],a) && !std::memcmp(lookupModString(ids[i]),a,sizeof a));
    }
    failAllocation = true;
    for (int i = 0; i < 10000; ++i)
        assert(!registerString(ids[i % MAX_STRINGS], i & 1 ? a : text));
    assert(stringCount == MAX_STRINGS && stringWords == (STRING_POOL_WORDS / MAX_STRING_LEN) * MAX_STRING_LEN);
    clearModStrings();
    failAllocation = false;
    for (auto id : ids) assert(!lookupModString(id));
    assert(!stringCount && !stringWords && !labels);
    // Workshop plus 5,008 independent Studio titles at their full limit.
    uint16_t title[25] = {};
    for (int i=0;i<24;++i) title[i]='a'+i;
    for (int i=0;i<5800;++i) {
        title[0]=uint16_t(i+1);
        assert(!registerString(0x6b010000u+i,title));
    }
    int pages=0;
    for (auto p=labels;p;p=p->previous) {
        assert(p->used<=LABEL_WORDS);
        ++pages;
    }
    assert(pages==56);
    for (int i=0;i<5800;++i) {
        auto p=lookupModString(0x6b010000u+i);
        assert(p && inStringPool(p) && p[0]==i+1 && p[23]=='x' && !p[24]);
    }
    clearModStrings();
    assert(!labels);
    std::puts("PASS  5800 long titles, 56 additional pages, original text intact, all pages returned");
    std::printf("PASS  %d colliding strings, full-length values, replacements, allocation failure, unload and reuse\n", MAX_STRINGS);

    // Readers are allowed during initial registration. A label is either
    // missing or complete. Every registration copies the same stack array.
    std::atomic<bool> go(false);
    auto read = [&] {
        while (!go.load()) std::this_thread::yield();
        for (int n = 0; n < 100000; ++n) {
            uint32_t id = (uint32_t)n % MAX_STRINGS;
            const uint16_t *v = lookupModString(id);
            if (v) assert(v[0] == id+1 && v[1] == 0x6c34 && v[3] == 0xdf3f && !v[4]);
        }
    };
    std::thread r1(read), r2(read);
    go = true;
    for (int i = 0; i < MAX_STRINGS; ++i) {
        a[0] = uint16_t(i+1);
        assert(!registerString(i,a));
    }
    r1.join();
    r2.join();
    for (int i = 0; i < MAX_STRINGS; ++i) assert(lookupModString(i)[0] == i+1);
    clearModStrings();
    std::puts("PASS  200000 concurrent lookups during Unicode string publication");
}
