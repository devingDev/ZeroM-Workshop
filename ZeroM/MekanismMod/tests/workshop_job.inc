// Leaving a menu must never cost the player their place, and the world must
// say what the current craft needs, or nothing.
static void hold(uint32_t key, int ms)
{
    for (int t = 0; t <= ms; t += 20) poll(key,20000,2);
    poll(0);
}
static int recipeNamed(const char *name)
{
    for (int i=0; i<data.recipeCount; ++i)
        if (!strcmp(data.items[data.recipes[i].output].name,name)) return i;
    assert(!"no such recipe");
    return -1;
}

static void testLeaving()
{
    const WorkshopMarks original = workshopRead(&workshopBook);
    int places = 0;
    for (bool circle : {false,true}) {
        // Every ingredient of every card, and every machine page behind it.
        for (int index=0; index<data.recipeCount; ++index) {
            RecipeList parts = recipeList(&data.recipes[index]);
            for (int r=0; r<parts.size; ++r) for (bool inside : {false,true}) for (bool held : {false,true}) {
                start(circle,0,index);
                press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
                press(btnConfirm);
                for (int i=0; i<r; ++i) press(SCE_CTRL_DOWN);
                if (inside) press(btnConfirm);
                BookCursor page = workshopCursor;
                RecipeTrail trail = workshopTrail;
                int depth = recipeDepth(page), card = jobCard(&data,page);
                if (held) hold(btnAbort,600);
                else for (int i=0; i<12 && activeMenu; ++i) press(btnAbort);
                assert(!activeMenu && !crafts && !bench.reply && !craftChoiceActive());
                assert(card >= 0 && bench.job == unsigned(card+1));
                // The bookmark survives a restart. Two taps on Square go back.
                CraftBookmark mark = savedMark;
                start(circle,0,0);
                craftBookmark = mark;
                poll(0);
                assert(bench.job == unsigned(card+1));
                press(SCE_CTRL_SQUARE);
                press(SCE_CTRL_SQUARE);
                assert(activeMenu && workshopCursor == page && !crafts);
                assert(!memcmp(trail.back,workshopTrail.back,depth*sizeof *trail.back));
                ++places;
            }
        }
        // A short tap goes back one page and stays there.
        int steel = recipeNamed("Steel Casing");
        start(circle,0,steel);
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
        press(btnConfirm);
        BookCursor card = workshopCursor;
        press(btnConfirm);
        assert(workshopCursor != card);
        hold(btnAbort,300);
        assert(activeMenu && workshopCursor == card);
        // Moving on after a step back leaves from the new page.
        press(SCE_CTRL_DOWN);
        BookCursor moved = workshopCursor;
        hold(btnAbort,600);
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
        assert(workshopCursor == moved);
        // A finished craft is not a place to come back to, nor a job.
        press(SCE_CTRL_SQUARE);
        assert(crafts == 1);
        hold(btnAbort,600);
        assert(!activeMenu && !bench.job);
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
        assert(recipeBrowsing(workshopCursor) && recipeIndex(workshopCursor) == steel);
        // Leaving from the list drops the job.
        press(btnConfirm);
        press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);
        assert(bench.job == unsigned(steel+1));
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
        press(btnAbort);
        assert(!activeMenu && !bench.job);
        // Left on the steel diagram, and now everything is there: the card
        // itself opens, whatever was chosen last. Three taps craft it.
        start(circle,0,steel);
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
        press(btnConfirm);
        press(btnConfirm);
        assert(workshopCursor & RECIPE_PROCESS);
        hold(btnAbort,600);
        craftBookmark.choice = CRAFT_VANILLA;
        bench.jobReply = benchResult(steel,BENCH_STORAGE);
        press(SCE_CTRL_SQUARE);
        assert(craftChoiceActive() == CRAFT_QUICK && int(craftSelection >> 8) == data.recipes[steel].output);
        press(SCE_CTRL_SQUARE);
        assert(recipeCanCraft(workshopCursor) && recipeIndex(workshopCursor) == steel && !crafts);
        press(SCE_CTRL_SQUARE);
        assert(crafts == 1);
        press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);
        assert(!activeMenu && !bench.job);
        bench.jobReply = 0;
        craftBookmark = {bookmarkVersion(&data),CRAFT_QUICK,recipeCursor(RECIPE_BROWSE,steel,RECIPE_LIST,0,-1),{{0}}};
        // Holding also leaves Home, Extras and the chooser. A held button
        // from the game never closes a menu that opens under it.
        press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);
        press(btnConfirm);
        assert(activeMenu && currentMenu);
        hold(btnAbort,600);
        assert(!activeMenu && !currentMenu);
        poll(btnAbort | SCE_CTRL_SELECT | SCE_CTRL_TRIANGLE);
        for (int i=0; i<60; ++i) {
            SceCtrlData pad = {btnAbort,127,127,127,127};
            applyInput(&pad,1,now += 20000);
        }
        poll(0);
        assert(activeMenu);
        hold(btnAbort,600);

        // The journal keeps an unfinished guide and moves on from a done one.
        start(circle,0,0);
        press(SCE_CTRL_SQUARE);
        press(SCE_CTRL_RIGHT);
        assert(craftChoiceActive() == CRAFT_JOURNAL);
        press(btnConfirm);
        assert(activeMenu && directPanel() && !craftChoiceActive() && !recipeBrowsing(workshopCursor));
        press(btnConfirm);
        BookCursor guide = workshopCursor;
        assert(guide & BOOK_DETAIL);
        hold(btnAbort,600);
        press(SCE_CTRL_SQUARE);
        press(SCE_CTRL_SQUARE);
        assert(activeMenu && workshopCursor == guide);
        press(SCE_CTRL_TRIANGLE);
        BookCursor linked = workshopCursor;
        assert(recipeCanCraft(linked));
        hold(btnAbort,600);
        assert(bench.job == unsigned(recipeIndex(linked)+1) && craftBookmark.choice == CRAFT_QUICK);
        press(SCE_CTRL_SELECT|SCE_CTRL_RTRIGGER);
        assert(workshopCursor == linked);
        hold(btnAbort,600);
        press(SCE_CTRL_SQUARE);
        press(SCE_CTRL_SQUARE);
        assert(recipeIndex(workshopCursor) == recipeIndex(linked) && (workshopCursor & RECIPE_BROWSE));
        hold(btnAbort,600);
        workshopPublish(&workshopBook,bookAt(&workshopBook,guide & BOOK_PAGE_MASK)->marks);
        press(SCE_CTRL_SELECT|SCE_CTRL_RTRIGGER);
        assert(!(workshopCursor & BOOK_DETAIL) && recipeIndex(workshopCursor) < 0);
        assert((workshopCursor & BOOK_PAGE_MASK) != (guide & BOOK_PAGE_MASK));
        press(btnAbort);
        assert(!activeMenu);
    }
    workshopPublish(&workshopBook,original);
    printf("PASS  Hold or tap Back from %d pages, two taps on Square return to the same page, journal guides and finished crafts\n",places);
}

// The kitchen goes from its list to a dish and back without closing in between.
static int pageRuns;
static Tab pageOne, pageTwo;
static void toTwo(void *) { ++pageRuns; openPanel(&pageTwo); }
static void toOne(void *) { ++pageRuns; openPanel(&pageOne); }
static void testPages()
{
    static Entry one[] = {{(char *)"First",toTwo,nullptr,false,false},{(char *)"Second",toTwo,nullptr,false,false}};
    static Entry two[] = {{(char *)"Back",toOne,nullptr,false,false}};
    for (bool circle : {false,true}) {
        start(circle,0,0);
        pageOne = {(char *)"List",one,2,1};
        pageTwo = {(char *)"Dish",two,1,0};
        pageRuns = 0;
        openPanel(&pageOne);
        assert(activeMenu && shownTab(GetActiveMenu()) == &pageOne);
        press(btnConfirm);
        assert(pageRuns == 1 && activeMenu && directPanel() && shownTab(GetActiveMenu()) == &pageTwo);
        press(btnConfirm);
        assert(pageRuns == 2 && shownTab(GetActiveMenu()) == &pageOne && pageOne.current_selected_entry == 1);
        press(btnAbort);
        assert(!activeMenu && !directPanel());
        openJournal();                                  // a late page never covers the journal
        assert(activeMenu && directPanel());
        Tab *journal = shownTab(GetActiveMenu());
        openPanel(&pageOne);
        assert(shownTab(GetActiveMenu()) == journal);
        hold(btnAbort,600);
        assert(!activeMenu);
    }
}
static void testJobs()
{
    int lines = 0, longest = 0, shortest = 0;
    char line[JOB_LINE];
    int brief;
    for (int job=0; job<data.recipeCount; ++job) {
        RecipeList list = recipeList(&data.recipes[job]);
        BenchWord none = benchResult(job,BENCH_MISSING);
        for (const char *block : {"Stone","Grass","Chest","Furnace","Oak Log"})
            assert(!jobLine(&data,job,none,block,line,&brief) && !line[0]);
        assert(!jobLine(&data,job,none,nullptr,line,&brief) && !jobLine(&data,job,0,"Crafting Table",line,&brief));
        assert(!jobLine(&data,job,benchResult(job,BENCH_GAME),"Crafting Table",line,&brief));
        assert(!jobLine(&data,-1,none,"Crafting Table",line,&brief));
        assert(jobLine(&data,job,none,"Crafting Table",line,&brief) == STATUS_WAIT && strstr(line," needs ") && strstr(line," 0/"));
        assert(jobLine(&data,job,benchResult(job,BENCH_STORAGE),"Storage Grid",line,&brief) == STATUS_GOOD && strstr(line,"press Square"));
        assert(!jobLine(&data,job,benchResult(job,BENCH_READY),"Crusher",line,&brief));
        for (int r=0; r<list.size; ++r) {
            const WorkshopProcess *p = recipeProcess(&data,list.item[r]);
            if (!p) continue;
            const char *machine = data.items[p->machine].name;
            // Everything else is there, one of this part is missing.
            BenchWord reply = none;
            for (int k=0; k<list.size; ++k) reply |= benchSupply(&list,k,list.count[k] - (k == r),0);
            assert(jobLine(&data,job,reply,machine,line,&brief) == STATUS_WAIT);
            char want[JOB_LINE];
            snprintf(want,sizeof want,"Make %s %d/%d",workshopItemTitle(&data.items[p->product]),list.count[r]-1,list.count[r]);
            assert(!strncmp(line,want,strlen(want)) && brief == int(strlen(want)) && !strncmp(line+brief," from ",6));
            longest = std::max(longest,int(strlen(line)));
            shortest = std::max(shortest,brief);
            ++lines;
        }
    }
    // Steel comes from the oven, and so does what it is made of.
    int casing = recipeNamed("Steel Casing");
    RecipeList list = recipeList(&data.recipes[casing]);
    BenchWord reply = benchResult(casing,BENCH_MISSING);
    assert(jobLine(&data,casing,reply,"Coke Oven",line,&brief) == STATUS_WAIT);
    puts(line);
    assert(jobLine(&data,casing,reply,"Crafting Table",line,&brief) == STATUS_WAIT);
    puts(line);
    int infuser = recipeNamed("Quarry Card");
    assert(jobLine(&data,infuser,benchResult(infuser,BENCH_MISSING),"Metallurgic Infuser",line,&brief) == STATUS_WAIT);
    puts(line);
    assert(jobMachine("Elite Crushing Factory","Crusher") && !jobMachine("Elite Crushing Factory","Enrichment Chamber") && !jobMachine("Crushed","Crusher"));
    // One announcement when the last part arrives, however often the player
    // then walks in and out of reach of the storage.
    JobNotice n = {-1,0,0};
    uint64_t t = 1;
    assert(!jobNotice(&n,casing,BENCH_READY,t) && !jobNotice(&n,casing,BENCH_MISSING,t));
    assert(jobNotice(&n,casing,BENCH_STORAGE,t) && jobNotice(&n,casing,BENCH_READY,t+JOB_NOTICE_US-1));
    assert(!jobNotice(&n,casing,BENCH_READY,t+JOB_NOTICE_US));
    t += 2*JOB_NOTICE_US;
    assert(!jobNotice(&n,casing,BENCH_MISSING,t) && !jobNotice(&n,casing,BENCH_READY,t));
    assert(!jobNotice(&n,-1,BENCH_NONE,t));
    (void)list;
    printf("PASS  %d machine lines, at most %d characters, %d when short, silent on other blocks, one notice per craft\n",lines,longest,shortest);
}

// Square does what the line says, once, and opens the menu everywhere else.
static void testLoad()
{
    for (bool circle : {false,true}) {
        start(circle,0,0);
        loads = 0;
        menuOffer(loadOffer(LOAD_ADD,5,4,0,0));
        SceCtrlData pad = {SCE_CTRL_SQUARE,127,127,127,127};
        for (int i=0; i<20; ++i) {
            pad.buttons = SCE_CTRL_SQUARE;
            applyInput(&pad,1,now += 20000);
            assert(!pad.buttons && !craftChoiceActive() && !activeMenu);
        }
        assert(loads == 1 && loaded == loadOffer(LOAD_ADD,5,4,0,0));
        poll(0);
        press(SCE_CTRL_SQUARE);
        assert(loads == 1 && craftChoiceActive());
        menuOffer(loadOffer(LOAD_TAKE,5,4,0,0));
        press(SCE_CTRL_SQUARE);                  // inside a menu it chooses
        assert(loads == 1);
        hold(btnAbort,600);
        hud = false;                             // and in a chest it is Minecraft's
        poll(0);
        pad = {SCE_CTRL_SQUARE,127,127,127,127};
        applyInput(&pad,1,now += 33000);
        assert(loads == 1 && pad.buttons == SCE_CTRL_SQUARE && !activeMenu);
        poll(0);
        hud = true;
        menuOffer(0);
    }
    puts("PASS  Square loads a machine once per press, never from a menu or another screen");
}
