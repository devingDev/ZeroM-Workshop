// Pipez service clients use the IDs returned by zerom.packs.v1. Keep
// conversions out of the hot route cache and the internal processing loop.
static int publicCount(void *l, int id, int aux) { return apiCount(l,wsids::localItem(id),aux); }
static int publicExtract(void *l, int id, int aux, int n) { return timedExtract(l,wsids::localItem(id),aux,n); }
static int publicInsert(void *l, int id, int aux, int n) { return timedInsert(l,wsids::localItem(id),aux,n); }
static void publicExclude(int id) { apiExcludeBlock(wsids::localBlock(id)); }
static const uint8_t *publicIcon(int id, int aux) { return recipeIcon(wsids::localItem(id),aux); }
static int publicStock(void *l, int x, int y, int z, int *ctrl, PipeCraftItem *items, int n)
{
    if (!items || n < 1 || n > PIPE_CRAFT_KEYS) return apiCraftStock(l,x,y,z,ctrl,items,n);
    PipeCraftItem local[PIPE_CRAFT_KEYS];
    for (int i = 0; i < n; ++i) local[i] = {wsids::localItem(items[i].id),items[i].aux,0};
    const int result = apiCraftStock(l,x,y,z,ctrl,local,n);
    for (int i = 0; i < n; ++i) items[i].count = local[i].count;
    return result;
}
static int publicSpend(void *l, const int *ctrl, const PipeCraftItem *items, int n,
                       int (*deliver)(void *), void *context)
{
    if (!items || n < 1 || n > CraftDebit::LIMIT)
        return apiCraftSpend(l,ctrl,items,n,deliver,context);
    PipeCraftItem local[CraftDebit::LIMIT];
    for (int i = 0; i < n; ++i) local[i] = {wsids::localItem(items[i].id),items[i].aux,items[i].count};
    return apiCraftSpend(l,ctrl,local,n,deliver,context);
}
static PipezStorageApi publicStorage = {7, apiIsNetworkBlock, apiOpen, publicCount, publicExtract,
    publicInsert, publicExclude, apiRoute, apiRouteSides, apiRouteResources, publicStock, publicSpend};
