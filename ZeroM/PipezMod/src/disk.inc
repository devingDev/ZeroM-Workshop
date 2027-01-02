// EU IntArrayTag: vtable, int* data, unsigned length. An optional writable
// view is borrowed only between diskOpen and diskClose on the server thread.
struct DiskPayload {
    int *data;
    unsigned *length;
};

// Validate the writable view independently. A craft can reserve a few
// counts in place without materializing another DiskData.
static bool readDiskPayload(void *ii, DiskPayload &payload)
{
    payload = {};
    void *tag = field<void *>(ii, II_TAG);
    if (!tag)
        return true;
    GameString key(u"zd");
    void *t = gameFn<void *(*)(void *, GameWString *)>(FN_TAG_GET)(tag, &key.s);
    if (!t)
        return true;
    if (*static_cast<void **>(t) != gameText(INTARRAY_VT))
        return false;
    int *a = field<int *>(t, sizeof(void *));
    unsigned &len = field<unsigned>(t, 2 * sizeof(void *));
    if (!a || len < 1)
        return true;
    int n = a[0];
    if (n < 0 || n > DISK_MAX_KINDS || len < 1u + 3u * (unsigned)n)
        return false;
    payload = {a, &len};
    return true;
}

// Totals only, for the hover text. It runs on the client thread.
static bool diskSummary(void *ii, int &kinds, int &total)
{
    kinds = total = 0;
    DiskPayload view;
    if (!readDiskPayload(ii, view))
        return false;
    for (int k = 0; view.data && k < view.data[0]; ++k)
        if (view.data[3 + 3 * k] > 0)
            ++kinds, total += view.data[3 + 3 * k];
    return true;
}

// false: the disk holds something we don't understand (then it's left alone)
static bool diskRead(void *ii, DiskData &d, DiskPayload *payload = nullptr)
{
    d.n = d.total = 0;
    DiskPayload view;
    bool ok = readDiskPayload(ii,view);
    if (payload)
        *payload = view;
    int *a = view.data;
    if (!ok || !a)
        return ok;
    // The tag travels with the stack. Keep the live game ID on disk
    // and translate only in the temporary server-side view.
    for (int k = 0; k < a[0]; k++) {
        int c = a[3 + 3 * k];
        if (c <= 0)
            continue;
        d.id[d.n] = wsids::localItem(a[1 + 3 * k]), d.aux[d.n] = a[2 + 3 * k], d.count[d.n] = c;
        d.total += c;
        d.n++;
    }
    return true;
}

static void writePayload(int *a, const DiskData &d)
{
    a[0] = d.n;
    for (int k = 0; k < d.n; k++)
        a[1 + 3 * k] = wsids::gameItem(d.id[k]), a[2 + 3 * k] = d.aux[k], a[3 + 3 * k] = d.count[k];
}

static bool diskWrite(void *ii, const DiskData &d, DiskPayload payload = {})
{
    if (d.n < 0 || d.n > DISK_MAX_KINDS)
        return false;
    unsigned len = 1u + 3u * (unsigned)d.n;
    if (payload.data && payload.length && *payload.length >= len) {
        // Every debit fits. Keep the original allocation and tag, including
        // any unrelated metadata. Only the live prefix is serialized.
        writePayload(payload.data,d);
        *payload.length = len;
        return true;
    }
    int *a = static_cast<int *>(gameFn<void *(*)(size_t)>(FN_NEW_ARRAY, false)(len * sizeof(int)));
    if (!a)
        return false;
    void *t = gameNew(0xC);
    if (!t)
        return false;
    gameFn<void *(*)(void *)>(FN_INTARRAY_CTOR)(t);
    writePayload(a,d);
    field<int *>(t, sizeof(void *)) = a;
    field<unsigned>(t, 2 * sizeof(void *)) = len;
    if (!field<void *>(ii, II_TAG)) {
        void *tag = gameNew(0x30);
        if (!tag)
            return false;
        gameFn<void *(*)(void *)>(FN_COMPOUND_CTOR)(tag);
        gameFn<void (*)(void *, void *)>(FN_II_SET_TAG)(ii, tag);
    }
    GameString key(u"zd");
    gameFn<void (*)(void *, GameWString *, void *)>(FN_TAG_PUT)(field<void *>(ii, II_TAG), &key.s, t);
    return true;
}

static int diskFind(const DiskData &d, int id, int aux)
{
    for (int k = 0; k < d.n; k++)
        if (d.id[k] == id && d.aux[k] == aux)
            return k;
    return -1;
}
