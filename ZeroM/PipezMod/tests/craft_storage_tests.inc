// Included by storage.cpp to exercise the exact production server paths.
struct BagReply { int result, calls; };
static int finishCraft(void *context)
{
    BagReply &reply = *static_cast<BagReply *>(context);
    ++reply.calls;
    return reply.result;
}

static void craftSearchTests()
{
    reset();
    world.clear();
    int ctrl[3] = {};
    PipeCraftItem iron = {IRON,0,9};
    assert(!apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && !iron.count);
    unsigned cold = searchStats.reads;
    assert(cold == 2109 && searchStats.probes == 4); // exact integer points in a radius-eight ball
    for (int i = 0; i < 32; ++i)
        assert(!apiCraftStock(&level,0,Y,0,ctrl,&iron,1));
    assert(searchStats.reads == cold && searchStats.hits == 32);
    block(6,Y,6,V_CONTROLLER); // within the box, outside the sphere
    assert(!apiCraftStock(&level,0,Y,0,ctrl,&iron,1));
    block(-8,Y,0,V_CONTROLLER);
    assert(apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && ctrl[0] == -8 && !iron.count);
    cold = searchStats.reads;
    for (int i = 0; i < 32; ++i) {
        edited({100+i,Y,100});
        assert(apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && ctrl[0] == -8);
    }
    assert(searchStats.reads == cold + 32);
    block(4,Y+3,0,V_CONTROLLER);
    assert(apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && ctrl[0] == 4);
    block(-5,Y,0,V_CONTROLLER); // equal distance on a later shell
    assert(apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && ctrl[0] == -5);
    unloaded.insert({-1,0});
    assert(apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && ctrl[0] == 4);
    unloaded.clear();
    assert(apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && ctrl[0] == -5);
    world.erase({-5,Y,0}); // no notification: still validate the selected controller
    assert(apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && ctrl[0] == 4);
    world[{0,Y,0}] = {{},(PIPE_ID<<4)|V_CONTROLLER,nullptr};
    tick += 40;
    assert(apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && ctrl[0] == 0);
    world.erase({0,Y,0});
    networkLeave(nullptr);
    assert(apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && ctrl[0] == 4);
    haveSource = false;
    unsigned reads = blockReads;
    assert(!apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && blockReads == reads);
    haveSource = true;
    haveClock = false;
    assert(!apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && blockReads == reads);

    reset();
    world.clear();
    block(-17,0,-1,V_CONTROLLER);
    block(-17,255,-1,V_CONTROLLER);
    assert(apiCraftStock(&level,-9,0,-1,ctrl,nullptr,0) && ctrl[0] == -17 && ctrl[1] == 0);
    assert(apiCraftStock(&level,-17,263,-1,ctrl,nullptr,0) && ctrl[1] == 255);
    assert(apiCraftStock(&level,-17,-8,-1,ctrl,nullptr,0) && ctrl[1] == 0);
    assert(!apiCraftStock(&level,-17,264,-1,ctrl,nullptr,0));
    assert(!apiCraftStock(&level,-17,-9,-1,ctrl,nullptr,0));
    unloaded.insert({-2,-1});
    assert(!apiCraftStock(&level,-9,0,-1,ctrl,&iron,1));
    unloaded.clear();
    assert(apiCraftStock(&level,-9,0,-1,ctrl,&iron,1));

    reset();
    block(1,Y,0,V_CONTROLLER); // two on the closest network, one valid network farther away
    block(5,Y,0,V_CONTROLLER);
    iron.count = 9;
    assert(!apiCraftStock(&level,0,Y,0,ctrl,&iron,1) && !iron.count);
    assert(apiOpen(&level,0,Y,0,ctrl) == 2);
    reset();
    world.clear();
    block(0,Y,0,V_CONTROLLER);
    for (int i = 1; i < MAX_NODES; ++i)
        block(i,Y,0,V_CABLE);
    assert(apiCraftStock(&level,0,Y,0,ctrl,&iron,1));
    block(MAX_NODES,Y,0,V_CONTROLLER);
    assert(!apiCraftStock(&level,0,Y,0,ctrl,&iron,1));
    std::puts("PASS  Quick Craft 8-block sphere, 2109 -> 0 empty / 1 occupied search reads, ties, negative chunks, ambiguity");
}

static void craftStockTests()
{
    reset(true);
    chest.slots[0] = stack(IRON,3);
    chest.slots[1] = stack(IRON,5,1);
    chest.slots[2] = stack(IRON,35,0,&level); // tagged
    second.slots[0] = stack(IRON,2);
    world[{1,Y,0}] = {{},54<<4,&second};
    endpoint.slots[0] = stack(IRON,55); // importer endpoint
    inventory.slots[0] = stack(IRON,56);
    world[{4,Y,0}] = {{},54<<4,&inventory};
    block(5,Y,0,V_CONTROLLER);
    DiskData d = {};
    d.n = 2;
    d.id[0] = d.id[1] = IRON;
    d.count[0] = 8;
    d.count[1] = 4;
    d.aux[1] = 2;
    assert(diskWrite(&diskItem,d));
    int ctrl[3];
    PipeCraftItem keys[PIPE_CRAFT_KEYS];
    for (int i = 0; i < PIPE_CRAFT_KEYS; ++i)
        keys[i] = {IRON,i,999};
    assert(apiCraftStock(&level,0,Y,0,ctrl,keys,PIPE_CRAFT_KEYS));
    assert(getCalls == 18 && diskReads == 1 && ctrl[0] == 0);
    assert(keys[0].count == 13 && keys[1].count == 5 && keys[2].count == 4);
    for (int i = 3; i < PIPE_CRAFT_KEYS; ++i) assert(!keys[i].count);
    driveOpen = true;
    chest.slots[0].count = 9;
    assert(apiCraftStock(&level,0,Y,0,ctrl,keys,PIPE_CRAFT_KEYS));
    assert(keys[0].count == 11 && !keys[2].count && getCalls == 36 && diskReads == 1);
    assert(apiCraftStock(&level,5,Y,0,ctrl,keys,PIPE_CRAFT_KEYS));
    assert(keys[0].count == 56 && ctrl[0] == 5 && getCalls == 72);
    assert(!apiCraftStock(nullptr,5,Y,0,ctrl,keys,PIPE_CRAFT_KEYS) && !keys[0].count);
    assert(!apiCraftStock(&level,5,Y,0,nullptr,keys,1));
    assert(!apiCraftStock(&level,5,Y,0,ctrl,nullptr,1));
    assert(!apiCraftStock(&level,5,Y,0,ctrl,keys,-1));
    assert(!apiCraftStock(&level,5,Y,0,ctrl,keys,PIPE_CRAFT_KEYS+1));
    for (int id : {-1,0,1200}) {
        PipeCraftItem bad[] = {{IRON,0,10},{id,1,7}};
        assert(!apiCraftStock(&level,5,Y,0,ctrl,bad,2) && !bad[0].count && !bad[1].count);
    }
    PipeCraftItem bad = {IRON,-1,9};
    assert(!apiCraftStock(&level,5,Y,0,ctrl,&bad,1) && !bad.count);

    // The requested kind occurs after 647 unrelated kinds. One inventory
    // pass must find it despite the Grid's 512-kind display limit.
    reset();
    world.clear();
    std::vector<Container> many(12);
    for (int i = 0; i < 12; ++i) {
        block(i,Y,0,i ? V_CABLE : V_CONTROLLER);
        world[{i,Y-1,0}] = {{},54<<4,&many[i]};
        many[i].size = 54;
        for (int j = 0; j < 54; ++j)
            many[i].slots[j] = stack(IRON,2,54*i+j);
    }
    PipeCraftItem wanted = {IRON,647,0};
    assert(apiCraftStock(&level,0,Y,0,ctrl,&wanted,1));
    assert(getCalls == 648 && wanted.count == 2);
    BagReply success = {1,0};
    assert(apiCraftSpend(&level,ctrl,&wanted,1,finishCraft,&success) == 1);
    assert(success.calls == 1 && !many[11].slots[53].item);
    std::puts("PASS  Quick Craft 112 keys in 18 slot reads + 1 disk read, live contents, requested kind 648 of 648");
}

static void craftDiskTests()
{
    for (int result : {0,-1,1}) {
        reset(true);
        driveSlots = 2;
        Compound extra = {nullptr,68};
        tags.other = 87;
        otherDisk.tag = &extra;
        DiskData d = {};
        d.n = 3;
        d.id[0] = d.id[1] = d.id[2] = IRON;
        d.aux[0] = 1;
        d.aux[2] = 2;
        d.count[0] = 3;
        d.count[1] = 1;
        d.count[2] = 4;
        assert(diskWrite(&diskItem,d));
        d.count[0] = 1;
        d.count[1] = 2;
        d.count[2] = 1;
        assert(diskWrite(&otherDisk,d));
        int *first = tags.contents->values, *last = extra.contents->values;
        int original[20];
        std::memcpy(original,first,10*sizeof(int));
        std::memcpy(original+10,last,10*sizeof(int));
        chest.slots[8] = stack(IRON,1);
        chest.slots[8].marker = 125;
        chest.slots[2] = stack(IRON,5,0,&level);
        second.slots[3] = stack(IRON,1,1);
        world[{1,Y,0}] = {{},54<<4,&second};
        int ctrl[3];
        PipeCraftItem request[] = {{IRON,0,0},{IRON,1,0},{IRON,2,0}};
        assert(apiCraftStock(&level,0,Y,0,ctrl,request,3));
        assert(request[0].count == 4 && request[1].count == 5 && request[2].count == 5);
        request[1].count = 3;
        request[2].count = 2;
        failWrite = true; // no fresh allocation is permitted for a disk debit
        BagReply reply = {result,0};
        assert(apiCraftSpend(&level,ctrl,request,3,finishCraft,&reply) == result);
        assert(reply.calls == 1 && allocations == 2 && tags.other == 87 && extra.other == 68);
        assert(first == tags.contents->values && last == extra.contents->values);
        assert(chest.slots[2].tag == &level && chest.slots[2].count == 5);
        if (result == 1) {
            assert(!second.slots[3].item && !chest.slots[8].item && diskWrites == 2);
            assert(tags.contents->length == 7 && extra.contents->length == 1 && !last[0]);
            assert(first[0] == 2 && first[2] == 1 && first[3] == 2 && first[5] == 2 && first[6] == 3);
        } else {
            assert(second.slots[3].count == 1 && chest.slots[8].count == 1 && chest.slots[8].marker == 125);
            assert(!diskWrites && tags.contents->length == 10 && extra.contents->length == 10);
            assert(!std::memcmp(original,first,10*sizeof(int)) && !std::memcmp(original+10,last,10*sizeof(int)));
        }
        assert(!apiCraftSpend(&level,ctrl,request,3,finishCraft,&reply) && reply.calls == 1);
    }
    std::puts("PASS  Quick Craft two chests + two disks, nine units, exact slot and byte-for-byte NBT rollback, no allocation");
}

static void craftStaleTests()
{
    for (int which = 0; which < 28; ++which) {
        reset(true);
        chest.slots[5] = stack(IRON,1);
        chest.slots[4] = stack(IRON,4,1);
        DiskData d = {};
        d.n = 1;
        d.id[0] = IRON;
        d.count[0] = 2;
        assert(diskWrite(&diskItem,d));
        int ctrl[3];
        PipeCraftItem request[2] = {{IRON,0,0},{IRON,0,1}};
        assert(apiCraftStock(&level,0,Y,0,ctrl,request,1) && request[0].count == 3);
        int n = 1;
        void *l = &level;
        int (*callback)(void *) = finishCraft;
        switch (which) {
        case 0: ++tick; break;
        case 1: ++ctrl[0]; break;
        case 2: l = &otherLevel; break;
        case 3: networkLeave(nullptr); break;
        case 4: block(1,Y,0,V_CONTROLLER); break;
        case 5: world.erase({0,Y,0}); break;
        case 6: world.erase({0,Y-1,0}); break;
        case 7: driveOpen = true; break;
        case 8: otherDisk = diskItem; swappedDisks = true; break;
        case 9: tags.contents->length = 1; break;
        case 10: chest.slots[5].tag = &level; break;
        case 11: haveClock = false; break;
        case 12: haveSource = false; break;
        case 13: unloaded.insert({0,0}); break;
        case 14: apiOpen(&level,0,Y,0,nullptr); break;
        case 15: n = 10; break;
        case 16: n = 0; break;
        case 17: request[0].count = -1; break;
        case 18: request[0].count = 4; break;
        case 19: request[0].count = 10; break;
        case 20: request[0].aux = 1; break; // counted on the network but never quoted
        case 21: request[0].id = -1; break;
        case 22: n = 2; request[0].count = 1; break;
        case 23: callback = nullptr; break;
        case 24: tags.contents->values[3] = 1; break;
        case 25: unloaded.insert({-1,0}); break; // a network boundary chunk
        case 26: second = chest; world[{0,Y-1,0}].container = &second; break;
        case 27: world[{0,Y-1,0}].code = 146 << 4; break;
        }
        BagReply reply = {1,0};
        assert(!apiCraftSpend(l,ctrl,request,n,callback,&reply));
        assert(!reply.calls && !removeCalls && !setCalls && !diskWrites && !changeCalls);
        assert(!apiCraftSpend(&level,ctrl,request,1,finishCraft,&reply) && !reply.calls);
    }
    reset();
    world.clear();
    block(0,Y,0,V_CONTROLLER);
    block(1,Y,0,V_CABLE);
    block(2,Y,0,V_CABLE);
    chest.slots[0] = stack(IRON,4);
    world[{3,Y,0}] = {{},54<<4,&chest};
    second.slots[0] = stack(IRON,6);
    world[{0,Y-1,0}] = {{},54<<4,&second};
    PipeCraftItem request = {IRON,0,0};
    BagReply reply = {1,0};
    int ctrl[3];
    assert(apiCraftStock(&level,0,Y,0,ctrl,&request,1) && request.count == 10);
    request.count = 4; // either chest could supply it, but the selected network changed
    world.erase({1,Y,0}); // no change callback for an interior cable
    assert(!apiCraftSpend(&level,ctrl,&request,1,finishCraft,&reply));
    assert(!removeCalls && !reply.calls && chest.slots[0].count == 4 && second.slots[0].count == 6);
    std::puts("PASS  Quick Craft rejected 29 bad or stale withdrawals without a write or bag callback");
}

static void craftRollbackTests()
{
    int ctrl[3];
    for (int failed = 1; failed <= 9; ++failed) {
        for (int mode = 0; mode < 4; ++mode) {
            reset();
            PipeCraftItem request[9];
            for (int i = 0; i < 9; ++i) {
                chest.slots[i] = stack(IRON,1+i,i);
                chest.slots[i].marker = 900+i;
                request[i] = {IRON,i,0};
            }
            assert(apiCraftStock(&level,0,Y,0,ctrl,request,9));
            for (auto &r : request) r.count = 1;
            if (mode == 0) refuseClone = failed;
            if (mode == 1) refuseRemove = failed;
            if (mode == 2) mutateRemove = failed;
            if (mode == 3) refuseSet = failed;
            BagReply reply = {0,0};
            int result = apiCraftSpend(&level,ctrl,request,9,finishCraft,&reply);
            assert(result == (mode == 3 ? -1 : 0));
            assert(reply.calls == (mode == 3 ? 1 : 0));
            if (!mode) assert(!removeCalls && !setCalls && !changeCalls);
            for (int i = 0; i < 9; ++i) {
                const Stack &s = chest.slots[i];
                if (mode == 3 && i+1 == failed) {
                    assert(s.count == i);
                    continue;
                }
                assert(s.item == itemById(IRON) && s.count == 1+i && s.aux == i && s.marker == 900+i);
            }
        }
    }
    int trials = 0;
    for (int fromChest = 0; fromChest <= 9; ++fromChest)
        for (int fromDisk = 0; fromDisk <= 9; ++fromDisk)
            for (int want = 1; want <= 9; ++want)
                for (int accept : {-1,0,1}) {
                    reset(true);
                    if (fromChest) chest.slots[3] = stack(IRON,fromChest,7);
                    DiskData d = {};
                    d.n = fromDisk ? 1 : 0;
                    d.id[0] = IRON;
                    d.aux[0] = 7;
                    d.count[0] = fromDisk;
                    assert(diskWrite(&diskItem,d));
                    PipeCraftItem r = {IRON,7,0};
                    assert(apiCraftStock(&level,0,Y,0,ctrl,&r,1) && r.count == fromChest+fromDisk);
                    r.count = want;
                    bool possible = fromChest+fromDisk >= want;
                    BagReply reply = {accept,0};
                    int result = apiCraftSpend(&level,ctrl,&r,1,finishCraft,&reply);
                    assert(result == (possible ? accept : 0) && reply.calls == (possible ? 1 : 0));
                    int spent = result == 1 ? want : 0;
                    assert(chest.slots[3].count == (spent > fromChest ? 0 : fromChest-spent));
                    assert(diskRead(&diskItem,d) && d.total == fromDisk - (spent > fromChest ? spent-fromChest : 0));
                    assert(diskWrites == (spent > fromChest ? 1 : 0));
                    ++trials;
                }
    std::printf("PASS  Quick Craft %d chest/disk splits and 36 injected native failures, including failed restore reporting\n",trials);
}

static void quickCraftTests()
{
    craftSearchTests();
    craftStockTests();
    craftDiskTests();
    craftStaleTests();
    craftRollbackTests();
}
