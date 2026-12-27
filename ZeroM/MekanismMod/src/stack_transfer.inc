// Plain stacks can merge by item and aux. Named stacks, enchanted items,
// linked Grids and filled disks must keep their original ItemInstance data.
static bool roomFor(const Slot &s, void *item, int aux, int n)
{
    return !s.item || (!s.tagged && s.item == item && s.aux == aux && s.count + n <= maxStackOf(item));
}

static int transferMachineStack(void *src, int si, void *dst, int di, int limit, bool toPlayer = false)
{
    if (!src || !dst || (src == dst && si == di))
        return 0;
    Slot s = readSlot(src, si), d = readSlot(dst, di);
    if (!s.item || d.tagged || (d.item && (d.item != s.item || d.aux != s.aux)))
        return 0;
    int max = maxStackOf(s.item);
    int room = (limit < max ? limit : max) - d.count;
    int n = s.count < room ? s.count : room;
    if (n <= 0)
        return 0;
    if (s.tagged) {
        // Older machines can already contain a tagged stack. Allow it out
        // whole to an empty inventory slot, never into a machine or a merge.
        if (!toPlayer || d.item || n != s.count || !copyTaggedStack(src, si, dst, di))
            return 0;
    } else {
        addToSlot(dst, di, s.item, s.aux, n);
    }
    // Leave the source intact if the destination rejected the transfer.
    Slot result = readSlot(dst, di);
    if (result.item != s.item || result.aux != s.aux || result.tagged != s.tagged || result.count <= d.count)
        return 0;
    if (n > result.count - d.count)
        n = result.count - d.count;
    takeFromSlot(src, si, n);
    return n;
}
