// This path also checks the samples that actually reach Minecraft.
static void nativePoll(uint32_t raw, uint32_t expected, int delay = 16667)
{
    SceCtrlData pads[4];
    for (auto &pad : pads) pad = {raw,24,49,146,207};
    applyInput(pads,4,now += delay);
    for (const auto &pad : pads) assert(pad.buttons == expected);
}

// Beside the pause menu: right opens our menu on top, left goes back to the
// game and opens the journal there.
static void testPauseSides()
{
    for (bool circle : {false,true}) {
        start(circle,0,0);
        hud = false, paused = true;
        poll(SCE_CTRL_RIGHT);
        assert(activeMenu && !currentMenu && !directPanel());
        for (int i=0; i<4; ++i) poll(SCE_CTRL_RIGHT);       // holding it turns no page
        assert(menu.current_shown_tab == PANEL_HOME);
        poll(0); press(btnAbort);
        assert(!activeMenu && !input.journalUntil);
        nativePoll(SCE_CTRL_UP,SCE_CTRL_UP); nativePoll(0,0);  // the game keeps its own keys
        nativePoll(SCE_CTRL_LEFT,btnAbort);
        nativePoll(SCE_CTRL_LEFT,btnAbort);
        paused = false;                                     // closing, the HUD is not back yet
        nativePoll(0,0); nativePoll(btnConfirm,0); nativePoll(0,0);
        assert(!activeMenu);
        hud = true;
        nativePoll(0,0);
        assert(activeMenu && directPanel() && workshopFor(shownTab(GetActiveMenu())) && !input.journalUntil);
        menuLeave(); poll(0);
        hud = false, paused = true;                         // the game does not let go: give up
        nativePoll(SCE_CTRL_LEFT,btnAbort);
        for (int i=0; i<100; ++i) nativePoll(0,i < 5 ? btnAbort : 0);
        assert(!input.journalUntil && !activeMenu);
        paused = false;
        nativePoll(SCE_CTRL_LEFT,SCE_CTRL_LEFT); nativePoll(0,0);   // any other screen
        nativePoll(SCE_CTRL_RIGHT,SCE_CTRL_RIGHT); nativePoll(0,0);
        assert(!activeMenu);
        hud = true;
    }
    puts("PASS  Pause menu: ZeroM menu on top, journal after closing it, both button layouts");
}

static void testIdeas()
{
    static_assert(IDEA_COUNT == IDEAS_ACROSS * IDEA_THEMES && IDEA_COUNT <= 16,"cursor size");
    const WorkshopMarks original = workshopRead(&workshopBook);
    using namespace workshop_recipes::data;
    const int products[] = {StoneWand,OvenBricks,Board,Controller,Backpack,Waystone,Enrich,Cloche,Builder,
                            Rocket,Oven,RocketFuel,Helmet,Unit,Cube4};
    const char *titles[] = {"Build","Oven","Seeds","Controller","Bag","Travel","Chamber","Cloche",
                            "Builder","Rocket","Oven","Warden","MekaSuit","Flight","Wireless"};
    for (bool circle : {false,true}) {
        start(circle,0,0);
        const unsigned int ok = circle ? BOOK_CIRCLE_OK : 0;
        press(SCE_CTRL_SQUARE);
        for (int j=0; j<45; ++j) poll(SCE_CTRL_TRIANGLE);
        poll(0);
        assert(activeMenu && !craftChoiceActive() && ideaShown(workshopCursor));
        assert(!previews && !groups && !crafts && !saves);
        for (int n=0; n<IDEA_COUNT; n++) {
            const BookCursor board = workshopCursor;
            assert(ideaShown(board) && ideaAt(board) == n && (board & BOOK_CIRCLE_OK) == ok);
            assert(!recipeCanCraft(board));
            press(btnConfirm);
            int page = bookPage(&workshopBook,0,workshopCursor);
            assert(!ideaShown(workshopCursor) && (workshopCursor & BOOK_DETAIL));
            assert(!strcmp(bookAt(&workshopBook,page)->label,titles[n]));
            assert(page == ideaPage(&workshopBook,n) && !recipeCanCraft(workshopCursor));
            press(btnAbort);
            assert(ideaShown(workshopCursor) && ideaAt(workshopCursor) == n);
            press(SCE_CTRL_TRIANGLE);
            const int index = recipeIndex(workshopCursor);
            assert(index >= 0 && index < data.recipeCount && data.recipes[index].output == products[n]);
            assert(recipeCanCraft(workshopCursor) && (workshopCursor & BOOK_CIRCLE_OK) == ok);
            press(btnAbort);
            assert(ideaShown(workshopCursor) && ideaAt(workshopCursor) == n);
            press(SCE_CTRL_RIGHT);
            if (n%3 == 2) press(SCE_CTRL_RTRIGGER);
        }
        assert(ideaAt(workshopCursor) == 0 && !crafts && !saves);
        press(SCE_CTRL_LEFT); press(SCE_CTRL_UP);
        assert(ideaAt(workshopCursor) == IDEA_COUNT-1);
        press(SCE_CTRL_RIGHT); press(SCE_CTRL_DOWN);
        assert(ideaAt(workshopCursor) == 0);
        press(SCE_CTRL_SQUARE);
        assert((workshopCursor & BOOK_DETAIL) && !ideaShown(workshopCursor) && !crafts);
        assert(bookAt(&workshopBook,bookPage(&workshopBook,0,workshopCursor))->marks == Q_OVEN);
        press(btnAbort);
        BookCursor map = workshopCursor;
        press(SCE_CTRL_START); assert(ideaShown(workshopCursor));
        press(btnAbort); assert(activeMenu && workshopCursor == map);
        press(btnAbort); assert(!activeMenu && !crafts);

        // Browsing inspiration never replaces a saved card or issues a craft.
        start(circle,Q_STEEL,0);
        craftBookmark.cursor = recipeCursor(RECIPE_BROWSE,7,0,0,-1);
        press(SCE_CTRL_SQUARE); press(SCE_CTRL_TRIANGLE);
        assert(ideaAt(workshopCursor) == IDEA_HOME);
        press(btnAbort); assert(!activeMenu && !saves && !crafts);
        press(SCE_CTRL_SQUARE); press(btnConfirm);
        assert(recipeIndex(workshopCursor) == 7 && !crafts);
        menuLeave(); poll(0);

        start(circle,Q_CORE,0);
        press(SCE_CTRL_SELECT|SCE_CTRL_RTRIGGER);
        workshopCursor = goalPage(Q_GRAVITY) | BOOK_DETAIL | ok;
        press(SCE_CTRL_START);
        assert(ideaShown(workshopCursor) && ideaAt(workshopCursor) == IDEA_SPACE);
        press(btnAbort);
        assert(workshopCursor == (goalPage(Q_GRAVITY) | BOOK_DETAIL | ok));
        menuLeave(); poll(0);
    }
    assert(ideaStart(Q_CIRCUIT) == IDEA_WORKS && ideaStart(Q_SUBSTRATE) == IDEA_SPACE);
    assert(ideaStart(Q_CORE) == IDEA_FLIGHT && ideaStart(WORKSHOP_ALL) == IDEA_FLIGHT+2);
    workshopPublish(&workshopBook,original);
    puts("PASS  15 Ideas, 15 direct crafts and guides, retained bookmark, both button layouts, zero accidental purchases");
}

// Generate the previous on-disk representation independently from the reader.
static BookCursor oldPageBits(BookCursor wide)
{
    BookCursor out = uint32_t(wide) | (BookCursor(recipeIndex(wide)+1) << 32) |
                     (BookCursor(recipeParent(wide)+1) << 44);
    if (recipeFinding(wide)) out = (out & ~(UINT64_C(63)<<24)) | (BookCursor(finderItem(wide)>>8)<<56);
    return out;
}
static void testWideChoice()
{
    unsigned cases = 0;
    for (unsigned circle : {0u, unsigned(BOOK_CIRCLE_OK)}) {
        for(int i=0;i<BOOK_ENTRIES;++i) {
            int parent=BOOK_ENTRIES-1-i, depth=i%7+1;
            auto page=recipeCursor(RECIPE_BROWSE|circle,i,i%9,depth,parent);
            assert(recipeIndex(page)==i && recipeParent(page)==parent && recipeDepth(page)==depth && recipeRow(page)==i%9);
            auto leaf=processCursor(page,unsigned(i%64));
            assert(recipeParent(leaf)==-1 && recipeIndex(leaf)==i && processPath(leaf)==unsigned(i%64));
            int item=i+1,filter=parent;
            auto search=finderCursor(page,item,filter,depth);
            assert(recipeFinding(search) && recipeIndex(search)==i && finderItem(search)==item && finderFilter(search)==filter);
            assert((search&BOOK_CIRCLE_OK)==circle && !(search&RECIPE_PROCESS));
            assert(!recipeGrouping(search));
            auto response=benchResult(i,BENCH_MADE);
            assert(benchStatus(response,i)==BENCH_MADE && benchStatus(response,i^4096)==BENCH_NONE);
            uint64_t offers=UINT64_C(1)<<(BENCH_GROUP_SLOTS-1);
            assert(benchOffers(benchResult(i,BENCH_LISTED)|(offers<<BENCH_SUPPLY),i)==offers);
            CraftBookmark write = {uint32_t(CRAFT_LAYOUT | 5600u<<16),CRAFT_QUICK,search,{{page}}}, read={};
            adoptCraftPreference(&read,&write);
            assert(read.cursor==search && read.trail.back[0]==page && read.version==write.version);
            if (i<3999) {
                auto old=finderCursor(page,item,i/2,depth);
                auto back=recipeCursor(circle|RECIPE_BROWSE,3998-i,0,0,i);
                CraftBookmark before={uint32_t(ZEROM_BUILD_NUMBER|3800u<<16),CRAFT_QUICK,oldPageBits(old),{{oldPageBits(back)}}};
                adoptCraftPreference(&read,&before);
                assert(read.cursor==old && read.trail.back[0]==back);
            }
            ++cases;
        }
    }
    printf("PASS  %u wide menu, Finder, quick craft and bookmark combinations\n",cases);
}

// A 92 save can contain a recipe, a machine, Find and the complete route
// back. The update must never turn a bookmarked Control Circuit into a wand.
static void testSavedChoice()
{
    if (ZEROM_BUILD_NUMBER != 93) return;
    assert(data.recipes[11].output == 186 && data.items[186].id == 1018);
    assert(data.recipeCount == 120 && data.itemCount == 187);
    start(false,0,0);
    for (int i = 0; i < 119 + data.processCount; ++i) {
        const int to = i < 11 ? i : i + 1;
        CraftBookmark old = {92 | 119u << 16,CRAFT_QUICK,recipeCursor(RECIPE_BROWSE,i,RECIPE_LIST,0,-1),{{0}}};
        CraftBookmark read = {};
        adoptCraftPreference(&read,&old);
        assert(validCraftBookmark(&read,&data) && recipeIndex(read.cursor) == to);
        assert(craftPageItem(&data,read.cursor) != 186);
        old.version = 92 | 600u << 16;
        old.trail.back[0] = old.cursor;
        old.trail.back[1] = recipeCursor(RECIPE_BROWSE,119,0,1,i);
        old.cursor = oldPageBits(finderCursor(old.trail.back[1],256,186,2));
        old.trail.back[1] = oldPageBits(old.trail.back[1]);
        adoptCraftPreference(&read,&old);
        assert(recipeParent(read.trail.back[1]) == to && recipeIndex(read.cursor) == 120);
        assert(finderItem(read.cursor) == 257 && finderFilter(read.cursor) == 187);
        assert(read.version == (CRAFT_LAYOUT | 601u << 16) && !validCraftBookmark(&read,&data));
    }
    for (unsigned choice : {CRAFT_QUICK,CRAFT_JOURNAL,CRAFT_VANILLA,CRAFT_ITEMS}) {
        CraftBookmark old = {92,choice,0,{{0}}}, read = {};
        adoptCraftPreference(&read,&old);
        assert(read.choice == choice && !validCraftBookmark(&read,&data));
    }
    assert(!crafts && !groups && !saves);
    puts("PASS  Workshop 92 upgrade, 119 cards, 39 processes, all 4 menu choices, nested Find and no purchases");
}

static void testCraftChoice()
{
    const WorkshopMarks original = workshopRead(&workshopBook);
    testWideChoice();
    testSavedChoice();
    int pages = 0, rows = 0, trips = 0;
    for (bool circle : {false,true}) {
        start(circle,0,0);
        hud = false;
        nativePoll(SCE_CTRL_SQUARE,SCE_CTRL_SQUARE);
        nativePoll(0,0);
        hud = true;
        auto catalogue = data;
        data.recipes = nullptr;
        nativePoll(SCE_CTRL_SQUARE,SCE_CTRL_SQUARE);
        nativePoll(0,0);
        data = catalogue;
        for (int i=0; i<100; ++i) poll(SCE_CTRL_SQUARE,16667,4);
        assert(craftChoiceActive() == CRAFT_QUICK && !groups && !previews && !crafts);
        poll(0);
        press(SCE_CTRL_RIGHT);
        press(SCE_CTRL_RIGHT);
        assert(craftChoiceActive() == CRAFT_VANILLA);
        press(btnAbort);
        assert(!activeMenu && !saves && !craftChoiceActive());
        press(SCE_CTRL_SQUARE);
        assert(craftChoiceActive() == CRAFT_QUICK);
        hud = false;
        poll(btnConfirm);
        assert(!activeMenu && !saves && !craftChoiceActive());
        poll(0);
        hud = true;
        // A sustained 5 FPS can leave every poll 150..350 ms after the
        // latest HUD. Keep browsing and reading, never spend or replay.
        hud = false; slowHud = true;
        press(SCE_CTRL_SQUARE);
        for (int i=0; i<10; ++i) poll(0,200000);
        assert(craftChoiceActive() == CRAFT_QUICK);
        press(SCE_CTRL_RIGHT); press(SCE_CTRL_RIGHT); press(btnConfirm);
        assert(craftChoiceActive() == CRAFT_VANILLA && !input.vanillaUntil);
        press(SCE_CTRL_TRIANGLE);
        assert(ideaShown(workshopCursor) && !craftChoiceActive() && !crafts);
        press(SCE_CTRL_TRIANGLE);
        assert(!previewPending && previews == 1 && !crafts);
        int wand = recipeIndex(workshopCursor);
        bench.reply = benchResult(wand,BENCH_READY);
        press(SCE_CTRL_SQUARE);
        assert(!crafts && !groups && !saves && !previewPending);    // no new frame
        ++frameStamp;
        bench.reply = benchResult(wand+1,BENCH_READY);
        press(SCE_CTRL_SQUARE);
        assert(!crafts);                                            // another card
        ++frameStamp;
        bench.reply = benchResult(wand,BENCH_READY);
        poll(SCE_CTRL_SQUARE);
        for (int i=0; i<5; ++i) { ++frameStamp; poll(SCE_CTRL_SQUARE,200000); }
        poll(0);
        assert(crafts == 1 && !groups && !saves && !previewPending);
        hud = true; slowHud = false; poll(0);
        assert(crafts == 1 && !groups && !saves && !previewPending);
        menuLeave();
        start(circle,0,0);
        // A missing HUD report when a recipe opens must not strand it on
        // "Close menus". Only an unspent preview can run after recovery.
        start(circle,0,0);
        press(SCE_CTRL_SQUARE); press(SCE_CTRL_TRIANGLE);
        hud = false; hitch = true; press(SCE_CTRL_TRIANGLE);
        assert(previewPending && !previews && !crafts);
        hud = true; hitch = false; poll(0); poll(0);
        assert(!previewPending && previews == 1 && !crafts);
        hud = false; hitch = true; press(SCE_CTRL_SQUARE);
        hud = true; hitch = false; poll(0);
        assert(!previewPending && previews == 1 && !crafts);
        press(btnAbort);
        hud = false; hitch = true; press(SCE_CTRL_TRIANGLE);
        assert(previewPending); press(btnAbort);
        hud = true; hitch = false; poll(0);
        assert(!previewPending && previews == 1 && !crafts);
        menuLeave(); poll(0);
        start(circle,0,0);
        // Loading and saving silence the HUD for a moment. The menu stays.
        press(SCE_CTRL_SQUARE);
        hud = false, hitch = true;
        poll(0,900000);                                     // one frozen poll, however long
        for (int i=0; i<24; ++i) poll(0,16667);             // and 0.4 s of slow frames
        assert(craftChoiceActive() == CRAFT_QUICK);
        hud = true; poll(0); hud = false;
        for (int i=0; i<24; ++i) poll(0,16667);
        assert(craftChoiceActive() == CRAFT_QUICK);
        hitch = false;                                      // a game menu closes it at once
        poll(0,16667);
        assert(!activeMenu && !craftChoiceActive());
        hud = true;
        press(SCE_CTRL_SQUARE);
        hud = false, hitch = true;
        for (int i=0; i<32; ++i) poll(0,16667);             // gone for good without a word
        assert(!activeMenu && !craftChoiceActive());
        hud = true;
        poll(0);
        const int listed = groups;                          // Cross during a hitch counts afterwards
        press(SCE_CTRL_SQUARE);
        hud = false;
        poll(btnConfirm,16667); poll(0,16667);
        assert(craftChoiceActive() == CRAFT_QUICK && groups == listed);
        hud = true, hitch = false;
        poll(0);
        assert(!craftChoiceActive() && activeMenu && directPanel() && groups == listed+1);
        menuLeave();
        saves = groups = 0;
        poll(0);
        for (uint32_t key : {btnConfirm,uint32_t(SCE_CTRL_SQUARE)}) {
            press(SCE_CTRL_SQUARE);
            press(SCE_CTRL_RIGHT);
            press(SCE_CTRL_RIGHT);
            nativePoll(key,SCE_CTRL_SQUARE);
            assert(!activeMenu && !craftChoiceActive() && savedMark.choice == CRAFT_VANILLA);
            nativePoll(key,SCE_CTRL_SQUARE);
            if (key == btnConfirm) {
                hud = false;
                nativePoll(key,0);
                hud = true;
            } else nativePoll(key,0,110000);
            for (int i=0; i<12; ++i) nativePoll(key,0);
            nativePoll(0,0);
            assert(!input.vanillaUntil && !groups && !crafts && !activeMenu);
        }
        assert(saves == 1);
        press(SCE_CTRL_SQUARE);
        assert(craftChoiceActive() == CRAFT_VANILLA);
        press(SCE_CTRL_LEFT);
        press(SCE_CTRL_LEFT);
        press(btnConfirm);
        assert(!craftChoiceActive() && activeMenu && directPanel() && groups == 1);
        assert(craftBookmark.choice == CRAFT_QUICK && saves == 2);
        press(SCE_CTRL_START);
        press(SCE_CTRL_DOWN);
        auto find = workshopCursor;
        assert(recipeFinding(find));
        press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);
        assert(!activeMenu && !crafts && saves == 3);
        press(SCE_CTRL_SQUARE);
        press(btnConfirm);
        assert(workshopCursor == find && !bench.reply && groups == 1);
        press(btnAbort);
        assert(recipeBrowsing(workshopCursor) && !recipeFinding(workshopCursor));
        press(btnAbort);
        assert(!activeMenu);
        for (int index=0; index<bookEntryCount(&data); ++index) {
            start(circle,0,index);
            press(SCE_CTRL_SQUARE);
            press(btnConfirm);
            BookCursor list = workshopCursor;
            assert(recipeBrowsing(list) && recipeIndex(list) == index);
            press(btnConfirm);
            int entries = index < data.recipeCount ? recipeList(&data.recipes[index]).size :
                1 + processRows(&data,bookEntryProcess(&data,index));
            for (int row=0; row<entries; ++row) {
                BookCursor card = workshopCursor;
                press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);
                assert(!activeMenu && !bench.reply && validCraftBookmark(&savedMark,&data));
                auto persisted = savedMark;
                start(circle,0,0);
                craftBookmark = persisted;
                press(SCE_CTRL_SQUARE);
                assert(craftSelection >> 8 == unsigned(craftPageItem(&data,card)));
                for (int i=0; i<40; ++i) poll(SCE_CTRL_SQUARE,33333,4);
                poll(0);
                assert(workshopCursor == card && !crafts && !saves && activeMenu);
                assert(!groups && previews == int(index < data.recipeCount));
                press(SCE_CTRL_DOWN);
                ++rows;
            }
            // Backing out keeps the card. The list is one step away.
            BookCursor last = workshopCursor;
            press(btnAbort);
            assert(workshopCursor == list);
            press(btnAbort);
            assert(!activeMenu);
            press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
            assert(workshopCursor == last && !crafts);
            press(btnAbort);
            assert(workshopCursor == list);
            press(btnAbort);
            ++pages;
        }

        // Cold-open a highlighted nested machine input, move back through
        // the Uses page and Finder and check the remembered recipe row.
        for (int index=0; index<data.recipeCount; ++index) {
            auto parts = recipeList(&data.recipes[index]);
            for (int r=0; r<parts.size; ++r) {
                if (!recipeProcess(&data,parts.item[r])) continue;
                start(circle,0,index);
                press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
                auto list = workshopCursor;
                press(btnConfirm);
                for (int i=0; i<r; ++i) press(SCE_CTRL_DOWN);
                auto card = workshopCursor;
                press(btnConfirm);
                press(SCE_CTRL_DOWN);
                press(SCE_CTRL_RTRIGGER);
                auto guide = workshopCursor;
                assert((guide & RECIPE_PROCESS) && (guide & RECIPE_TIP));
                press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);
                press(SCE_CTRL_SQUARE);
                press(btnConfirm);
                assert(workshopCursor == guide && !crafts);
                press(btnAbort);
                assert(workshopCursor == card);
                press(SCE_CTRL_START);
                auto uses = workshopCursor;
                assert(recipeFinding(uses) && finderFilter(uses) == parts.item[r]);
                press(btnConfirm);
                auto other = workshopCursor;
                press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);
                auto persisted = savedMark;
                start(circle,0,0);
                craftBookmark = persisted;
                press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
                assert(workshopCursor == other);
                press(btnAbort);
                assert(workshopCursor == uses);
                press(btnAbort);
                assert(workshopCursor == card);
                press(btnAbort);
                assert(workshopCursor == list && !crafts);
                ++trips;
            }
        }
        // A truncated, invalid or incompatible preference cannot become a
        // recipe, index into the wrong list, or submit a craft.
        CraftBookmark damaged = {bookmarkVersion(&data),CRAFT_QUICK,0,{{0}}};
        for (unsigned i=0; i<65536; ++i) {
            damaged.cursor = i*2654435761u;
            if (validCraftBookmark(&damaged,&data)) {
                int item = craftPageItem(&data,damaged.cursor);
                assert(item > 0 && item < data.itemCount);
            }
        }
        start(circle,0,1);
        craftBookmark.cursor = UINT64_MAX;
        press(SCE_CTRL_SQUARE);
        press(btnConfirm);
        assert(recipeBrowsing(workshopCursor) && recipeIndex(workshopCursor) == 1 && !crafts);
    }
    workshopPublish(&workshopBook,original);
    printf("PASS  Square chooser, %d list returns, %d cold card and row restores, %d nested returns, both layouts, held input and native menus\n",pages,rows,trips);
}
