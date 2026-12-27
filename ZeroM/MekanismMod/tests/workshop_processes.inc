// A machine example launched from a quest keeps the quest's batch size,
// prior list tier and button layout. It must never trigger crafting.
static void testGuideShortcuts(const char *dir, const WorkshopRecipes &data)
{
    using namespace workshop_recipes::data;
    struct Example { WorkshopMarks marks; Item product; int total; };
    const Example examples[] = {
        {Q_OVEN,Coke,1}, {Q_STEEL,Steel,3}, {Q_POWER_STEEL,SteelDust,2},
        {Q_INFUSER|Q_CIRCUIT,Basic,2}, {Q_ADV_CIRCUIT,Alloy,2}, {Q_ENRICH,Carbon,1},
        {Q_DOUBLE,IronDust,2}, {Q_ENERGY,GoldDust,2}, {Q_SPEED,OsDust,2},
        {Q_SEPARATOR,Hydrogen,2}, {Q_BIO,BioFuel,8}, {Q_CLOCHE,Wheat,2}, {Q_REACTION|Q_SUBSTRATE,Substrate,4},
        {Q_CLUMP,Clump,3}, {Q_SHARD,Shard,4}, {Q_DISSOLVE,OsSlurry,5},
        {Q_WASHER,OsClean,5}, {Q_CRYSTAL,Crystal,5}, {Q_REACTOR|Q_BURN,Waste,6}, {Q_CORE,Core,1}
    };
    int visited=0;
    WorkshopMarks covered = 0;
    for (const auto &example : examples) {
        assert(!(example.marks & covered));
        covered |= example.marks;
    }
    for (int confirm : {0,int(BOOK_CIRCLE_OK)}) {
        RecipeTrail trail = {};
        auto move = [&](BookCursor cursor, BookAction action) {
            return workshopMove(&workshopBook,&data,0,cursor,action,&trail);
        };
        for (int q=0; q<workshopBook.count; ++q) {
            WorkshopMarks goal = workshopBook.quests[q].marks;
            BookCursor map = confirm|q, guide = map|BOOK_DETAIL;
            assert(move(map,BOOK_NEXT) == bookMove(&workshopBook,0,map,BOOK_NEXT));
            if (!(covered & goal)) {
                assert(guideExample(&data,goal) < 0);
                assert(move(guide,BOOK_NEXT) == bookMove(&workshopBook,0,guide,BOOK_NEXT));
                continue;
            }
            auto page = move(guide,BOOK_NEXT);
            assert(processFromGuide(&data,page) && (page & RECIPE_PROCESS));
            assert(!recipeCanCraft(page) && !recipeBrowsing(page));
            auto v = processView(&data,page,nullptr,-1);
            assert(v.step && !v.focus && v.have == -1 && (v.step->layout.guides & goal));
            for (const auto &example : examples) if (example.marks & goal) {
                assert(v.step->product == example.product && v.needed == example.total);
                ++visited;
            }
            bookPaint(&workshopBook,&data,0,page,1);
            assert(move(page,BOOK_NEXT) == page && move(page,BOOK_BACK) == guide);
            assert(move(page,BOOK_RECIPES) == guide && move(page,BOOK_LEFT) == page);
            auto tip = move(page,BOOK_R);
            auto station = move(tip,BOOK_OPEN);
            assert(recipeCanCraft(station) && move(station,BOOK_BACK) == tip);
            assert(move(tip,BOOK_BACK) == guide);
            auto source = move(move(page,BOOK_DOWN),BOOK_OPEN);
            if (source & RECIPE_PROCESS) assert(move(source,BOOK_RECIPES) == guide);
            if (goal == Q_BIO || goal == Q_CLOCHE) {
                // Follow the same two-wheat example directly and via the
                // Crusher. A seed is gathered once. Water links to one Sink.
                const auto crop = goal == Q_BIO ? source : page;
                const auto view = processView(&data,crop,nullptr,-1);
                assert(view.step && view.step->machine == Cloche && view.step->product == Wheat);
                assert(view.needed == 2 && !view.focus && !recipeCanCraft(crop));
                const auto *inputs = view.step->inputs;
                assert(inputs[0].item == WheatSeeds && processCost(inputs,view.needed) == 1);
                assert(inputs[1].item == Water && processCost(inputs+1,view.needed) == 200);
                const auto seed = move(crop,BOOK_DOWN);
                assert(move(seed,BOOK_OPEN) == seed);
                const auto water = move(seed,BOOK_DOWN);
                const auto sink = move(water,BOOK_OPEN);
                assert(recipeCanCraft(sink) && data.recipes[recipeIndex(sink)].output == Sink);
                assert(move(sink,BOOK_BACK) == water && move(water,BOOK_RECIPES) == guide);
            }
            if (dir && !confirm) {
                const char *name;
                switch (goal) {
                case Q_CLOCHE: name = "guide-cloche-slots"; break;
                case Q_STEEL: name = "guide-steel-slots"; break;
                case Q_CIRCUIT: name = "guide-circuit-slots"; break;
                case Q_SEPARATOR: name = "guide-separator-slots"; break;
                case Q_CRYSTAL: name = "guide-crystal-slots"; break;
                case Q_SUBSTRATE: name = "guide-substrate-slots"; break;
                default: continue;
                }
                preview(dir,name,720,408,page,0,&data);
                preview(dir,name,960,544,page,0,&data);
            }
        }
        for (int i=0; i<data.recipeCount; ++i) {
            auto row = recipeCursor(confirm|RECIPE_BROWSE,i,RECIPE_LIST,0,-1);
            auto guide = move(row,BOOK_RECIPES);
            if (!(guide & BOOK_DETAIL) || recipeIndex(guide)>=0) continue;
            auto page = move(guide,BOOK_NEXT);
            if (!(page & RECIPE_PROCESS)) continue;
            assert(processFromGuide(&data,page) && move(page,BOOK_BACK) == guide);
            assert(recipeIndex(move(guide,BOOK_RECIPES))==i && recipeBrowsing(move(guide,BOOK_BACK)));
        }
    }
    assert(visited == 46);
    puts("PASS  Bio Fuel and Cloche shortcuts, 2 wheat from 1 retained seed and 200 mB, one Sink and back");
    printf("PASS  %d direct quest examples, exact quantities, links, original guide and list tier restored\n",visited);
}

// Follow the standalone processing list using the actual recipe cursor and
// renderer. Repeat with reversed confirm and back. A stale craft reply must
// never turn a read-only example into a recipe that can spend inventory.
static void testProcessIndex(const char *dir, const WorkshopRecipes &data)
{
    using namespace workshop_recipes::data;
    assert(data.recipeCount == 120 && data.processCount == 39);
    const int first = data.recipeCount, end = bookEntryCount(&data);
    assert(end == 159 && !bookEntryProcess(&data,first-1) && !bookEntryProcess(&data,end));
    int inputs = 0, chains = 0, machines = 0, highlights = 0, tips = 0;
    for (int confirm : {0,int(BOOK_CIRCLE_OK)}) {
        RecipeTrail trail = {};
        auto move = [&](BookCursor cursor, BookAction action) {
            return workshopMove(&workshopBook,&data,0,cursor,action,&trail);
        };
        auto shot = [&](const char *name, BookCursor cursor) {
            if (confirm || !dir) return;
            preview(dir,name,720,408,cursor,0,&data);
            preview(dir,name,960,544,cursor,0,&data);
        };
        BookCursor start = recipeCursor(confirm | RECIPE_BROWSE,0,RECIPE_LIST,0,-1);
        BookCursor group = move(start,BOOK_L);
        assert(recipeIndex(group) == first && move(move(move(start,BOOK_LEFT),BOOK_UP),BOOK_RIGHT) == group);
        BookCursor aside = move(group,BOOK_LEFT);
        assert(recipeGrouping(aside) && move(aside,BOOK_NEXT) == aside && recipeIndex(move(aside,BOOK_DOWN)) == 0);
        assert(move(start,BOOK_L) == group && move(group,BOOK_R) == start);
        assert(recipeIndex(move(group,BOOK_UP)) == end-1);
        BookCursor row = group;
        for (int i = first; i < end; ++i) {
            const auto *p = bookEntryProcess(&data,i);
            assert(p && recipeIndex(row) == i && recipeBrowsing(row));
            const auto &product = data.items[p->product];
            assert((recipeArt(&data,p->product) || workshopSprite(product.id) || !product.id) && recipeArt(&data,p->machine));
            int nextPage = first + ((i - first)/7 + 1)*7;
            auto jump = move(row,BOOK_NEXT);
            assert(recipeIndex(jump) == (nextPage >= end ? first : nextPage));
            assert(recipeBrowsing(jump) && !recipeCanCraft(row) && !recipeCanCraft(jump));
            data.bench->reply = benchResult(0,BENCH_READY);
            bookPaint(&workshopBook,&data,0,row,1);
            assert(!bookCachedReply);
            BookCursor page = move(row,BOOK_OPEN);
            auto view = processView(&data,page,nullptr,-1);
            assert(view.step == p && !view.forItem && !view.focus && view.needed == p->yield);
            assert(!recipeCanCraft(page) && move(page,BOOK_NEXT) == page);
            assert(move(page,BOOK_BACK) == row && move(page,BOOK_RECIPES) == row);
            assert(move(move(page,BOOK_LEFT),BOOK_RIGHT) == page);
            assert(recipeIndex(move(page,BOOK_RIGHT)) == (i+1 == end ? first : i+1));
            bookPaint(&workshopBook,&data,0,page,1);
            auto checkTip = [&](BookCursor at) {
                auto tip = move(at,BOOK_R);
                assert(at != tip && (tip & RECIPE_TIP) && !recipeCanCraft(tip));
                assert(move(tip,BOOK_R) == at && move(tip,BOOK_L) == at);
                assert(move(tip,BOOK_NEXT) == tip && move(tip,BOOK_BACK) == row);
                assert(processPath(tip) == processPath(at));
                bookPaint(&workshopBook,&data,0,tip,1);
                ++tips;
            };
            checkTip(page);
            bookPaint(&workshopBook,&data,0,page,1);
            uint8_t plain[81][186];
            for (int y=0; y<81; ++y) memcpy(plain[y],&bookPixels[66+y][168],186);
            if (p->product == Steel) shot("process-steel",page);
            if (p->product == Hydrogen) {
                shot("process-gases",row);
                shot("process-separator",page);
                shot("process-refill",move(page,BOOK_DOWN));
            }
            if (p->product == SteelDust) shot("process-steel-dust",page);
            if (p->product == Strong) shot("process-reinforce",page);
            if (p->product == Core) shot("process-core",page);
            if (p->product == Basic) {
                shot("process-circuit",page);
                shot("process-circuit-tip",move(page,BOOK_R));
            }
            if (p->product == Substrate) shot("process-substrate",page);
            if (p->product == Wheat) {
                shot("process-wheat",page);
                shot("process-wheat-tip",move(page,BOOK_R));
                shot("process-seed",move(page,BOOK_DOWN));
                shot("process-water-cloche",move(move(page,BOOK_DOWN),BOOK_DOWN));
            }
            if (p->product == Fuel) {
                shot("process-list",row);
                shot("process-fuel",page);
            }
            if (p->product == Carbon) shot("process-carbon",page);
            if (p->product == IronDust) shot("process-iron",page);
            if (p->product == Waste) shot("process-waste",page);
            if (p->product == OsSlurry) shot("process-dissolve",page);
            if (p->product == AuClean) shot("process-wash",page);
            for (auto origin : {row,page}) {
                auto machine = move(origin,origin == row ? BOOK_RECIPES : BOOK_OPEN);
                assert(recipeCanCraft(machine) && recipeIndex(machine) < first);
                assert(bookEntryProcess(&data,recipeParent(machine)) == p);
                assert(data.recipes[recipeIndex(machine)].output == p->machine);
                assert(move(machine,BOOK_BACK) == origin);
                bookPaint(&workshopBook,&data,0,machine,1);
                ++machines;
            }
            BookCursor focus = page;
            for (int j = 0; j < processRows(&data,p); ++j) {
                auto next = move(focus,BOOK_DOWN);
                assert(move(next,BOOK_UP) == focus);
                focus = next;
                auto input = processView(&data,focus,nullptr,-1);
                assert(input.step == p && input.focus == j+1);
                assert(move(focus,BOOK_NEXT) == focus && move(focus,BOOK_BACK) == row);
                checkTip(focus);
                bookPaint(&workshopBook,&data,0,focus,1);
                // The selected supply must affect the diagram itself, even
                // when it is a gas or water without a physical item slot.
                int changed = 0;
                for (int y=0; y<81; ++y) for (int x=0; x<186; ++x)
                    changed += plain[y][x] != bookPixels[66+y][168+x];
                assert(changed > 60);
                ++highlights;
                if (p->product == Basic && j == 1) shot("process-redstone",focus);
                if (p->product == Substrate && j == 2) shot("process-water",focus);
                if (p->product == Substrate && j == 1) shot("process-hydrogen",focus);
                if (p->product == Steel && j == 1) shot("process-iron-slot",focus);
                const auto &s = p->inputs[j];
                auto child = move(focus,BOOK_OPEN);
                if (auto *step = recipeProcess(&data,s.item)) {
                    auto sub = processView(&data,child,nullptr,-1);
                    assert(sub.step == step && sub.needed == processCost(&s,1));
                    assert(move(child,BOOK_BACK) == focus && move(child,BOOK_RECIPES) == row);
                    auto station = move(child,BOOK_OPEN);
                    assert(bookEntryProcess(&data,recipeParent(station)) == step);
                    assert(move(station,BOOK_BACK) == child);
                    assert(!recipeCanCraft(child));
                    bookPaint(&workshopBook,&data,0,child,1);
                    ++chains;
                    if (p->product == Core || p->product == Crystal) {
                        auto selected = move(child,BOOK_DOWN);
                        auto deep = move(selected,BOOK_OPEN);
                        auto last = processView(&data,deep,nullptr,-1);
                        assert(last.step && last.step->product == (p->product == Core ? Fuel : OsSlurry));
                        assert(move(deep,BOOK_BACK) == selected && move(deep,BOOK_RECIPES) == row);
                        assert(!recipeCanCraft(deep) && move(deep,BOOK_NEXT) == deep);
                        bookPaint(&workshopBook,&data,0,deep,1);
                        auto firstInput = move(deep,BOOK_DOWN);
                        auto found = move(firstInput,BOOK_OPEN);
                        if (p->product == Core) {
                            assert(recipeCanCraft(found) && data.recipes[recipeIndex(found)].output == Uranium);
                            assert(bookEntryProcess(&data,recipeParent(found)) == last.step);
                            assert(move(found,BOOK_BACK) == firstInput);
                            shot("process-uranium",firstInput);
                        } else {
                            assert(found == firstInput);
                            for (int supply : {1,2}) {
                                auto link = move(firstInput,BOOK_DOWN);
                                if (supply == 2) link = move(link,BOOK_DOWN);
                                auto gas = move(link,BOOK_OPEN);
                                auto v = processView(&data,gas,nullptr,-1);
                                assert(v.step && v.step->product == (supply == 1 ? Hydrogen : Oxygen));
                                assert(v.needed == (supply == 1 ? 80 : 40));
                                assert(move(gas,BOOK_BACK) == link && move(gas,BOOK_RECIPES) == row);
                                auto water = move(gas,BOOK_DOWN);
                                assert(move(water,BOOK_BACK) == link);
                                auto sink = move(water,BOOK_OPEN);
                                assert(recipeCanCraft(sink) && data.recipes[recipeIndex(sink)].output == Sink);
                                assert(move(sink,BOOK_BACK) == water);
                                bookPaint(&workshopBook,&data,0,water,1);
                                if (supply == 2) shot("process-deep-gas",gas);
                            }
                        }
                    }
                } else if (child != focus) {
                    assert(recipeCanCraft(child) && move(child,BOOK_BACK) == focus);
                    assert(data.recipes[recipeIndex(child)].output == processStation(&data,&input));
                } else assert(*data.items[s.item].hint);
                ++inputs;
            }
            assert(move(focus,BOOK_DOWN) == page);
            row = move(row,BOOK_DOWN);
        }
        assert(row == group);
    }
    assert(inputs == 128 && machines == 156 && chains == 58);
    assert(tips == 206 && highlights == 128);
    printf("PASS  39 machine diagrams, %d tip toggles and %d highlighted supply links, both layouts\n",tips,highlights);
    printf("PASS  39 standalone machine guides, %d input selections, %d nested links and %d machine returns\n",
           inputs,chains,machines);
}

// Vary the buttons after following a link. Checking only shortest paths
// misses cases like switching a category inside a machine recipe and then
// using an earlier card as an ingredient. Exercise both enter layouts.
static void testMixedRecipePaths(const WorkshopRecipes &data)
{
    unsigned seed = 709381;
    auto next = [&] {
        seed = seed*1664525u + 1013904223u;
        return seed >> 8;
    };
    const BookAction actions[] = { BOOK_OPEN, BOOK_DOWN, BOOK_OPEN, BOOK_UP, BOOK_LEFT,
        BOOK_RIGHT, BOOK_L, BOOK_R, BOOK_OPEN, BOOK_OPEN, BOOK_BACK, BOOK_RECIPES, BOOK_NEXT, BOOK_FIND };
    int pages = 0, nested = 0, returns = 0, cycles = 0;
    for (int buttons : {0,int(BOOK_CIRCLE_OK)}) {
        RecipeTrail trail = {};
        BookCursor cursor = buttons;
        for (int t = 0; t < 100000; ++t) {
            if ((t % 149) == 0)
                cursor = recipeCursor(buttons | RECIPE_BROWSE,next()%bookEntryCount(&data),RECIPE_LIST,0,-1);
            BookAction action = actions[next() % (sizeof actions/sizeof *actions)];
            BookCursor previous = cursor;
            cursor = workshopMove(&workshopBook,&data,0,cursor,action,&trail);
            assert((cursor & BOOK_CIRCLE_OK) == unsigned(buttons));
            if (!(t % 503)) bookPaint(&workshopBook,&data,0,cursor,1);
            int i = recipeIndex(cursor), depth = recipeDepth(cursor);
            if (i < 0) {
                int page = bookPage(&workshopBook,0,cursor);
                assert(page >= 0 && page < bookPages(&workshopBook) && !recipeCanCraft(cursor) && !depth);
                continue;
            }
            assert(i < bookEntryCount(&data) && depth <= RECIPE_DEPTH);
            if (recipeFinding(cursor)) {
                auto results = finderPage(&data,cursor);
                assert(results.selected >= 0 && depth > 0 && depth < RECIPE_DEPTH);
                assert(!recipeCanCraft(cursor) && !(cursor & RECIPE_PROCESS));
                assert(workshopMove(&workshopBook,&data,0,cursor,BOOK_BACK,&trail)==trail.back[depth-1]);
                continue;
            }
            if (recipeBrowsing(cursor)) {
                assert(!depth && recipeParent(cursor) == -1 && !recipeCanCraft(cursor));
                continue;
            }
            if (cursor & RECIPE_PROCESS) {
                ++pages;
                RecipeList list;
                if (i < data.recipeCount) list = recipeList(data.recipes+i);
                auto view = processView(&data,cursor,i < data.recipeCount ? &list : nullptr,-1);
                assert(view.step && view.focus <= processRows(&data,view.step));
                assert(view.needed > 0 && !recipeCanCraft(cursor));
                assert(bookEntryProcess(&data,recipeOrigin(&data,cursor)) == view.step);
                if (processPath(cursor) >= 4) ++nested;
                assert(workshopMove(&workshopBook,&data,0,cursor,BOOK_NEXT,&trail) == cursor);
                continue;
            }
            assert(i < data.recipeCount && recipeCanCraft(cursor));
            assert(recipeRow(cursor) < recipeList(data.recipes+i).size);
            if (action == BOOK_OPEN && recipeDepth(previous) > depth) ++cycles;
            if (depth) {
                BookCursor parent = trail.back[depth-1];
                assert(recipeParent(cursor) == recipeOrigin(&data,parent));
                assert(workshopMove(&workshopBook,&data,0,cursor,BOOK_BACK,&trail) == parent);
                ++returns;
            } else assert(recipeParent(cursor) < 0);
        }
    }
    assert(pages > 1000 && nested > 10 && returns > 1000 && cycles > 0);
    printf("PASS  200000 mixed button moves, %d process views, %d nested, %d exact returns, %d cycles\n",
           pages,nested,returns,cycles);
}
