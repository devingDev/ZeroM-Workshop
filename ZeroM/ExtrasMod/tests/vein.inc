// Included by tree.cpp. Same world, same hook, a pickaxe and D-pad Down.
static constexpr int IRON = 15*16, REDSTONE = 73*16, LIT = 74*16;
static void drainVein()
{
    int budget = vein::MAX_ORES;
    while (pending) {
        assert(budget-- > 0 && vein::job.queued && !tree::job.queued);
        Task fn = pending;
        pending = nullptr;
        ++tick;
        int before = calls;
        reads = 0;
        fn(nullptr);
        assert(calls - before <= vein::CUTS_PER_TICK && reads <= vein::SURVEY_PER_TICK*26 + 3*vein::CUTS_PER_TICK);
    }
    assert(!vein::job.queued);
}
static void beginVein(int key = IRON, int x = 0)
{
    start(257,x);
    buttons = SCE_CTRL_DOWN | 0x200;  // with the mine button
    block(0,0,0) = key;
}
static void expectVein(int n)
{
    gathered = 0;
    chop(); drainVein();
    assert(gathered == n && !vein::Gather::on);
    assert(drops == n && calls == n && uses == 1000 - n && lastResult == tree::Complete);
}
static void testVeins()
{
    int shapes = 0;
    for (int key : {14*16,IRON,16*16,21*16,56*16,129*16,153*16,REDSTONE,LIT,253*16,280*16,280*16+3})
        for (int x : {-17,-1,0,15}) {
            beginVein(key,x);
            block(1,0,0) = block(2,1,1) = block(2,2,2) = block(-1,-1,-1) = key;  // corners touch
            block(4,0,0) = key;                                                   // a separate vein
            block(0,1,0) = key == IRON ? 14*16 : IRON;                            // another ore
            expectVein(5);
            assert(block(4,0,0) == key && block(0,1,0));
            ++shapes;
        }
    beginVein(LIT);
    block(1,0,0) = REDSTONE; block(2,0,0) = LIT;
    expectVein(3);
    beginVein();
    for (int y = -9; y <= 9; ++y) for (int x = -2; x <= 2; ++x) for (int z = -2; z <= 2; ++z) block(x,y,z) = IRON;
    expectVein(vein::MAX_ORES);
    beginVein();
    for (int x = 0; x <= 12; ++x) block(x,0,0) = IRON;
    expectVein(vein::RADIUS + 1);

    auto only = [](int n) { chop(); drainVein(); assert(calls == n && drops == n); };
    auto pair = [] { beginVein(); block(1,0,0) = block(2,0,0) = IRON; };
    pair(); buttons = 0x200; only(1);
    pair(); buttons = 0x200; player.sneak = true; only(1);  // sneak left on is not a request
    pair(); player.sneak = true; expectVein(3);              // Down also toggles sneak
    pair(); loader.apiVersion = 6; only(1); loader.apiVersion = 9;
    pair(); enabled = false; only(1);
    pair(); harvestable = false; only(1);
    pair(); gameType = &creative; only(1);
    pair(); level.list.push_back(&otherPlayer); only(1);
    pair(); rejectQueue = true; only(1);
    pair(); missingSource = true; only(1);
    beginVein(16); block(1,0,0) = 16; only(1);          // plain stone
    beginVein(280*16+1); block(1,0,0) = 280*16+1; only(1);  // Block of Osmium
    pair(); denied.insert(cell(at(1,0,0))); chop(); drainVein(); assert(drops == 1 && lastResult == tree::Denied);
    pair(); chop(); buttons = 0; drainVein(); assert(drops == 1 && lastResult == tree::Interrupted);
    pair(); chop(); selected = 1; drainVein(); assert(drops == 1);
    pair(); chop(); player.x += 9; drainVein(); assert(drops == 1);
    // A block swapped after the survey is read again and left alone.
    beginVein();
    for (int z = 0; z <= 6; ++z) for (int x = 0; x < 3; ++x) block(x,0,z) = IRON;
    chop();
    for (int i = 0; i < 3; ++i) { Task fn = pending; pending = nullptr; ++tick; fn(nullptr); }
    assert(vein::job.plan.count == 21 && calls < 21);
    block(2,0,6) = 16;
    drainVein();
    assert(drops == 20 && block(2,0,6) == 16 && lastResult == tree::Complete);
    pair(); chop(); tick += 5; drainVein(); assert(drops == 1);
    pair(); maxDamage = 100; damage = 100; chop(); drainVein(); assert(drops == 1 && quantity == 1);
    pair(); maxDamage = 100; damage = 99; expectVein(3);
    buttons = 0;
    printf("PASS  %d ore veins, corners, chunk borders, lit redstone, 64 ore and range limits\n",shapes);
    puts("PASS  vein needs Down held, stops for release, tool, last use, distance, permission, stalls, Creative and guests");
}
