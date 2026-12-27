// Worst case for storage (Pipez menu "Build full storage test"): 20 full double chests, three importers whose
// goods find no room, three exporters whose item is missing and eight pull pipes into four full chests.
static void fullChest(void *level, int x, int y, int z, int id)
{
    SharedPtr c = containerAtAny(level,x,y,z);
    for (int i = 0, n = c.ptr ? containerSize(c.ptr) : 0; i < n; ++i) fillSlot(c.ptr,i,id,64);
    release(c);
}
static void fullBuildTask(void *)
{
    int x, y, z;
    void *level = playerLevel(x,y,z);
    if (!level || !pipeBlock || !clearSite(level,x+1,y-1,z,26,3,13)) return;
    void *chest = stateById(CHEST_ID,2);
    const int X = x+2, Y = y, Z = z+2;
    auto pipe = [&](int px, int pz, int variant) { place(level,px,Y,pz,stateById(PIPE_ID,variant)); };
    static const int8_t side[4][2] = {{0,-1},{0,1},{-1,0},{1,0}};
    for (int k = 0; k < 5; ++k) for (auto &s : side) for (int half = 0; half < 2; ++half)
        place(level,X+1+3*k+half,Y+s[0],Z+s[1],chest);
    for (int k = 0; k < 5; ++k) for (auto &s : side) for (int half = 0; half < 2; ++half)
        fullChest(level,X+1+3*k+half,Y+s[0],Z+s[1],DIRT_ID);
    for (int k = 0; k < 3; ++k) {
        const int cx = X+16+2*k;
        place(level,cx,Y,Z+2,chest);
        place(level,cx,Y,Z-2,chest);
        fullChest(level,cx,Y,Z+2,SAND_ID);
        SharedPtr c = containerAtAny(level,cx,Y,Z-2);
        fillSlot(c.ptr,0,264,1);    // a diamond, none in storage
        release(c);
    }
    pipe(X,Z,V_CONTROLLER);
    for (int i = 1; i <= 21; ++i) pipe(X+i,Z,V_CABLE);
    for (int k = 0; k < 3; ++k) {
        pipe(X+16+2*k,Z+1,V_IMPORTER);
        pipe(X+16+2*k,Z-1,V_EXPORTER);
    }
    for (int k = 0; k < 8; ++k) {
        const int cx = X+2*k;
        place(level,cx,Y,Z+5,chest);
        fullChest(level,cx,Y,Z+5,COBBLESTONE_ID);
        if (k < 4) {
            place(level,cx+1,Y,Z+8,chest);
            fullChest(level,cx+1,Y,Z+8,DIRT_ID);
        }
    }
    for (int i = 0; i <= 15; ++i) pipe(X+i,Z+7,V_PIPE);
    for (int k = 0; k < 8; ++k) pipe(X+2*k,Z+6,V_EXTRACT);
    stX = X, stY = Y, stZ = Z;
    logWork();
    LOG("full storage test built at %d %d %d",X,Y,Z);
}
static void fullBuild(void *) { zm->runOnServerTick(fullBuildTask,nullptr); }
