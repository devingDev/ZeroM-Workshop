// Common controller state for the in-game overlay and the host button tests.
// The display hook reads this state. Only the input hook moves the cursor.
static Menu menu;
static Tab loaderTabs[3];
static Entry quickActions[6];
static GameMod *currentMenu, *extras;
// A journal opened from Home returns there. Direct overlays close to play.
static GameMod panel, homeJournal;
// The volume bars open from Home and from Extras, and lead back there.
static GameMod volumeBars, *volumesFrom;

Menu *GetMenuPointer(void) { return &menu; }
Menu *GetActiveMenu(void) { return currentMenu ? (Menu *)currentMenu : &menu; }
bool directPanel(void) { return currentMenu == &panel; }

static Tab *shownTab(Menu *active)
{
    int i = active->current_shown_tab;
    return active->tabs && i >= 0 && i < active->tab_count ? &active->tabs[i] : NULL;
}

// Navigation owns the cursor. The display hook takes one coherent copy.
static BookCursor workshopCursor = BOOK_AUTO;
static WorkshopMarks workshopLastMarks = UINT64_MAX;
static RecipeTrail workshopTrail;
static bool workshopFrameFits = true;
static int lastRecipe;
static const WorkshopRecipes *menuRecipes(void);
static bool quickSession;
static CraftBookmark craftBookmark = {ZEROM_BUILD_NUMBER, CRAFT_QUICK, 0, {{0}}};
// A single word publishes the button selection and last product ID.
// Only the input hook ever reads the saved navigation stack.
static unsigned craftSelection;
static uint64_t choiceSilent;   // first poll without a HUD report
static uint32_t choicePressed;  // and the buttons since then

int craftChoiceActive(void)
{
    return __atomic_load_n(&craftSelection,__ATOMIC_ACQUIRE) & 255;
}

static void rememberCraft(CraftBookmark mark)
{
    if (!memcmp(&mark,&craftBookmark,sizeof mark)) return;
    craftBookmark = mark;
    saveCraftPreference(&craftBookmark);
}

// Backing out is leaving, not turning pages. A run of Back presses keeps the
// page it started from, so the next visit opens there. A card that was just
// crafted is finished: the run starts at the page before it.
typedef struct BookPlace { BookCursor cursor; RecipeTrail trail; } BookPlace;
static BookPlace leavingPlace, journalPlace = {BOOK_AUTO,{{0}}};
static bool leaving;
static int lastThing;       // where the Creative list was left

static bool justCrafted(const WorkshopRecipes *data, BookCursor cursor)
{
    return recipeCanCraft(cursor) && data->bench &&
           benchMade(benchStatus(__atomic_load_n(&data->bench->reply,__ATOMIC_ACQUIRE),recipeIndex(cursor)));
}

static BookPlace currentPlace(void)
{
    BookPlace place = {__atomic_load_n(&workshopCursor,__ATOMIC_RELAXED),workshopTrail};
    return place;
}

static void followCraft(const WorkshopRecipes *data, int card)
{
    if (data->bench) __atomic_store_n(&data->bench->job,(uint32_t)(card+1),__ATOMIC_RELEASE);
}

// What the line under the block name offers in this frame. Square does it
// once. The line changes as soon as the server has answered.
static uint32_t shownLoad;
void menuOffer(uint32_t offer) { __atomic_store_n(&shownLoad,offer,__ATOMIC_RELEASE); }
bool menuLoad(void)
{
    uint32_t offer = __atomic_exchange_n(&shownLoad,0u,__ATOMIC_ACQ_REL);
    const WorkshopRecipes *data = offer ? menuRecipes() : NULL;
    if (!data || !data->bench || !data->bench->load) return false;
    data->bench->load(offer);
    return true;
}

// The card whose parts are all there, or -1.
static int readyJob(const WorkshopRecipes *data)
{
    if (!data->bench) return -1;
    int job = (int)__atomic_load_n(&data->bench->job,__ATOMIC_ACQUIRE) - 1;
    BenchWord reply = __atomic_load_n(&data->bench->jobReply,__ATOMIC_ACQUIRE);
    return job >= 0 && job < data->recipeCount && jobReady(benchStatus(reply,job)) ? job : -1;
}

// After a restart the saved page is the job again. Wait for the catalogue.
static bool jobRestored;
static void restoreJob(void)
{
    if (jobRestored) return;
    const WorkshopRecipes *data = menuRecipes();
    if (!recipeReady(data)) return;
    // The game's recipes join on the first tick of a world. Wait for them.
    if (craftBookmark.version >> 16 && craftBookmark.version != bookmarkVersion(data)) return;
    jobRestored = true;
    if (validCraftBookmark(&craftBookmark,data) && jobCard(data,craftBookmark.cursor) >= 0)
        followCraft(data,jobCard(data,craftBookmark.cursor));
}

static void rememberPlace(void)
{
    const WorkshopRecipes *data = menuRecipes();
    BookPlace place = leaving ? leavingPlace : currentPlace();
    leaving = false;
    if (!recipeReady(data)) { quickSession = false; return; }
    BookCursor cursor = place.cursor;
    if (ideaShown(cursor)) { quickSession = false; return; }
    if (bookThing(data,recipeIndex(cursor)) >= 0) { quickSession = false; return; }   // the Creative list is no craft
    int card = jobCard(data,cursor);
    if (card >= 0) followCraft(data,justCrafted(data,cursor) ? -1 : card);
    else if (quickSession && recipeBrowsing(cursor) && !recipeFinding(cursor)) followCraft(data,-1);
    if (!quickSession) {
        // The journal keeps its own page. Square still leads to the card.
        journalPlace = place;
        if (card < 0) return;
        CraftBookmark mark = {bookmarkVersion(data),CRAFT_QUICK,recipeCursor(RECIPE_BROWSE,card,0,0,-1),{{0}}};
        rememberCraft(mark);
        return;
    }
    quickSession = false;
    CraftBookmark mark = {bookmarkVersion(data),CRAFT_QUICK,craftPage(cursor,0),{{0}}};
    for (int i = 0; i < recipeDepth(cursor); ++i)
        mark.trail.back[i] = craftPage(place.trail.back[i],0);
    if (!validCraftBookmark(&mark,data)) {
        // A linked quest can be showing its own map or a worked example.
        // Keep the last real product, never save a quest as a craft.
        if (lastRecipe < 0 || lastRecipe >= bookEntryCount(data)) return;
        mark.cursor = recipeCursor(RECIPE_BROWSE,lastRecipe,RECIPE_LIST,0,-1);
        mark.trail = (RecipeTrail){{0}};
    }
    rememberCraft(mark);
}

// A slow HUD can miss the one poll on which a card opens. Remember only
// the need for a fresh read. Reconstruct the visible preview after the
// hitch so no purchase or item transfer can ever be replayed.
static bool previewPending;
static void askBench(const WorkshopRecipes *data, int index, enum BenchAction action)
{
    previewPending = false;
    if (!data || !data->bench || !data->bench->request || index >= data->recipeCount) return;
    static unsigned quotedFrame;
    static int quotedCard;
    const unsigned frame = action == BENCH_CLEAR ? 0 : devstate_browsing();
    if (action != BENCH_CLEAR && !devstate_hud()) {
        if (!frame) {
            previewPending = (action == BENCH_PREVIEW || action == BENCH_LIST) && !devstate_left();
            action = BENCH_INACTIVE;
        } else if (action == BENCH_CRAFT) {
            // An explicit press may use a matching quote when the world has
            // drawn another frame. Never carry the press over to a later poll.
            enum BenchStatus shown = benchStatus(__atomic_load_n(&data->bench->reply,__ATOMIC_ACQUIRE),index);
            if (index != quotedCard || !quotedFrame || quotedFrame == frame ||
                !(benchReady(shown) || benchMade(shown))) action = BENCH_PREVIEW;
        }
    }
    quotedCard = index;
    quotedFrame = action == BENCH_PREVIEW || action == BENCH_CRAFT ? frame : 0;
    data->bench->request(index,action);
}

static Tab *journalTab(void) { return (Tab *)getService("workshop.journal.v1"); }

static const WorkshopRecipes *menuRecipes(void)
{
    const WorkshopRecipes *symbols = (const WorkshopRecipes *)getService(WORKSHOP_RECIPE_SYMBOLS);
    return symbols ? symbols : (const WorkshopRecipes *)getService(WORKSHOP_RECIPES_SERVICE);
}

static WorkshopBook *workshopFor(Tab *tab)
{
    return tab && tab == journalTab() ? (WorkshopBook *)getService(WORKSHOP_BOOK_SERVICE) : NULL;
}

// Read-only test report. Use the same published words as the display,
// without scanning inventory, loading icons or touching the server queue.
void workshopReport(char *out, int capacity, int includeFrame)
{
    const WorkshopBook *book = (WorkshopBook *)getService(WORKSHOP_BOOK_SERVICE);
    if (!book || !book->quests || !book->count) {
        sceClibSnprintf(out,capacity,"journal unavailable");
        return;
    }
    WorkshopMarks marks = workshopRead(book);
    BookCursor cursor = __atomic_load_n(&workshopCursor,__ATOMIC_RELAXED);
    const WorkshopRecipes *data = menuRecipes();
    int choice = craftChoiceActive();
    if (choice) {
        sceClibSnprintf(out,capacity,"journal %08X%08X choice [%s]",
                        (unsigned)(marks>>32),(unsigned)marks,
                        choice == CRAFT_ITEMS ? "Creative Items" : choice == CRAFT_QUICK ? "Quick Craft" : choice == CRAFT_JOURNAL ? "Journal" : "Vanilla Crafting");
        return;
    }
    int index = recipeIndex(cursor);
    int shown = activeMenu && currentMenu && workshopFor(shownTab(GetActiveMenu())) == book;
    BenchWord reply = shown && data && data->bench && index >= 0 && index < data->recipeCount
        ? __atomic_load_n(&data->bench->reply,__ATOMIC_ACQUIRE) : 0;
    int page = bookPage(book,marks,shown ? cursor : BOOK_AUTO);
    const char *view = !shown ? "closed" : cursor & BOOK_DETAIL ? "guide" : "map";
    const char *title = bookAt(book,page)->title;
    const char *status = "";
    char available[20];
    if (shown && ideaShown(cursor)) {
        view = "ideas";
        title = workshopIdeas[ideaAt(cursor)].title;
        status = ideaThemes[ideaAt(cursor) / IDEAS_ACROSS];
    }
    if (shown && recipeReady(data) && index >= 0 && bookThing(data,index) >= 0) {
        title = data->shelf[bookThing(data,index)].name;
        view = recipeGrouping(cursor) ? "shelves" : "items";
        status = data->shelfNames[data->shelf[bookThing(data,index)].group];
    }
    if (shown && recipeReady(data) && index >= 0 && index < bookEntryCount(data)) {
        const WorkshopProcess *entry = bookEntryProcess(data,index);
        const WorkshopRecipe *card = entry ? NULL : &data->recipes[index];
        int item = entry ? entry->product : card->output;
        if (item < data->itemCount) title = data->items[item].name;
        view = recipeGrouping(cursor) ? "groups" : recipeBrowsing(cursor) ? "list" : "recipe";
        if (recipeFinding(cursor) && data->index && finderItem(cursor) < data->itemCount &&
            finderFilter(cursor) < data->itemCount) {
            int filter = finderFilter(cursor);
            title = data->items[finderItem(cursor)].name;
            view = filter ? "uses" : "find";
            status = filter ? data->items[filter].name : "A-Z";
        } else if (cursor & RECIPE_PROCESS) {
            RecipeList list;
            if (card) list = recipeList(card);
            ProcessView process = processView(data,cursor,entry ? NULL : &list,-1);
            const WorkshopProcess *p = process.step;
            if (p && process.focus <= processRows(data,p)) {
                view = "process";
                title = data->items[p->product].name;
                status = data->items[process.focus ? p->inputs[process.focus-1].item : p->machine].name;
            }
        } else if (entry) status = "Processing";
        else if (data->bench) {
            int key = recipeBrowsing(cursor) ? bookSheet(data,index).first : index;
            if (benchListed(benchStatus(reply,key))) {
                sceClibSnprintf(available,sizeof available,"%d ready%s",__builtin_popcountll(benchOffers(reply,key)),
                                benchStatus(reply,key) == BENCH_LIST_STORAGE ? " + storage" : "");
                status = available;
            } else status = recipeStatusText(card,benchStatus(reply,key));
        }
    }
    int n = sceClibSnprintf(out,capacity,"journal %08X%08X %s [%s] %s",
                            (unsigned)(marks>>32),(unsigned)marks,view,title,status);
    // The PC can reconstruct the current page independently and compare it
    // to a screenshot. The normal report and the display hook do no extra work.
    if (includeFrame && shown && n > 0 && n < capacity) {
        n += sceClibSnprintf(out+n,capacity-n,"\nframe %u %08X%08X %08X%08X %d",
                        (unsigned)ZEROM_BUILD_NUMBER,(unsigned)(cursor >> 32),(unsigned)cursor,(unsigned)(reply >> 32),(unsigned)reply,directPanel());
        uint32_t free = data && data->bench ? __atomic_load_n(&data->bench->creative,__ATOMIC_ACQUIRE) : 0;
        if (free && n < capacity)
            sceClibSnprintf(out+n,capacity-n," %08X",(unsigned)bookFreeWord(free,__atomic_load_n(&data->bench->taken,__ATOMIC_ACQUIRE)));
    }
}

// The name index temporarily borrows the low byte for an item. A menu
// shortcut must restore the quest we were reading, not an item number.
// Called only on the input thread, which owns the trail.
static BookCursor workshopOrigin(void)
{
    BookCursor cursor = __atomic_load_n(&workshopCursor,__ATOMIC_RELAXED);
    return recipeFinding(cursor) ? workshopTrail.back[0] : cursor;
}

static void openWorkshop(Tab *tab)
{
    WorkshopBook *book = workshopFor(tab);
    if (!book || !book->quests || book->count <= 0) return;
    WorkshopMarks marks = workshopRead(book);
    BookCursor cursor = workshopOrigin() & BOOK_PAGE_MASK;
    // Return to the last page unless something new happened in the world.
    if (marks != workshopLastMarks || cursor >= (uint32_t)bookPages(book)) cursor = bookNext(book, marks, -1);
    if (btnConfirm == SCE_CTRL_CIRCLE) cursor |= BOOK_CIRCLE_OK;
    workshopLastMarks = marks;
    __atomic_store_n(&workshopCursor, cursor, __ATOMIC_RELAXED);
}

bool navigateWorkshop(uint32_t pressed, bool scroll)
{
    if (!currentMenu || !__atomic_load_n(&workshopFrameFits, __ATOMIC_RELAXED)) return false;
    Menu *active = GetActiveMenu();
    WorkshopBook *book = workshopFor(shownTab(active));
    if (!book || !book->quests || book->count <= 0) return false;
    BookCursor cursor = __atomic_load_n(&workshopCursor, __ATOMIC_RELAXED);
    if (scroll && !recipeBrowsing(cursor)) return true;
    const WorkshopRecipes *data = menuRecipes();
    int previous = recipeIndex(cursor);
    enum BookAction action;
    if (!(pressed & btnAbort)) leaving = false;
    else if (!leaving && !(recipeReady(data) && justCrafted(data,cursor))) {
        leavingPlace = currentPlace();
        leaving = true;
    }
    if (pressed & btnAbort) {
        if (recipeBrowsing(cursor) && !recipeFinding(cursor) && directPanel()) return false;
        if (recipeBrowsing(cursor) && !recipeFinding(cursor) && currentMenu == &homeJournal) {
            menu_go_back();
            return true;
        }
        if (ideaShown(cursor) && (cursor & IDEA_DIRECT) && directPanel()) return false;
        if (!(cursor & BOOK_DETAIL) && recipeIndex(cursor) < 0 && !ideaShown(cursor)) {
            if (directPanel()) return false; // standard close and input suppression
            if (active->current_shown_tab > 0) change_current_tab(-1);
            else menu_go_back();
            return true;
        }
        action = BOOK_BACK;
    } else if (pressed & btnConfirm) action = BOOK_OPEN;
    else if (pressed & SCE_CTRL_SQUARE) action = BOOK_NEXT;
    else if (pressed & SCE_CTRL_TRIANGLE) action = BOOK_RECIPES;
    else if (pressed & SCE_CTRL_START) action = BOOK_FIND;
    else if (pressed & SCE_CTRL_LTRIGGER) action = BOOK_L;
    else if (pressed & SCE_CTRL_RTRIGGER) action = BOOK_R;
    else if (pressed & SCE_CTRL_LEFT) action = BOOK_LEFT;
    else if (pressed & SCE_CTRL_RIGHT) action = BOOK_RIGHT;
    else if (pressed & SCE_CTRL_UP) action = BOOK_UP;
    else if (pressed & SCE_CTRL_DOWN) action = BOOK_DOWN;
    else return true;
    workshopLastMarks = workshopRead(book);
    if (recipeReady(data) && recipeBrowsing(cursor) && !recipeFinding(cursor) && !recipeGrouping(cursor) &&
        bookThing(data,previous) >= 0 && (action == BOOK_OPEN || action == BOOK_NEXT)) {
        if (!scroll && data->bench && data->bench->give) {
            __atomic_store_n(&data->bench->taken,0u,__ATOMIC_RELEASE);
            if (devstate_hud()) data->bench->give(bookThing(data,previous),action == BOOK_NEXT);
        }
        return true;
    }
    if (data && data->bench && data->bench->take) {
        __atomic_store_n(&data->bench->taken,0u,__ATOMIC_RELEASE);     // the last "+64" has been read
        int count, item = action == BOOK_NEXT && !scroll && __atomic_load_n(&data->bench->creative,__ATOMIC_ACQUIRE)
                          ? creativeTake(data,cursor,&count) : 0;
        if (item) {
            if (devstate_hud()) data->bench->take(item,count);
            return true;
        }
    }
    if (action == BOOK_NEXT && recipeCanCraft(cursor)) {
        askBench(data,previous,BENCH_CRAFT);
        return true;
    }
    int wasList = recipeBrowsing(cursor), wasFinder = recipeFinding(cursor);
    cursor = workshopMove(book,data,workshopLastMarks,cursor,action,&workshopTrail);
    int next = recipeIndex(cursor);
    if (next >= 0 && recipeReady(data) && bookThing(data,next) >= 0) lastThing = bookThing(data,next);
    else if (next >= 0 && !recipeFinding(cursor)) lastRecipe = next;
    if (recipeFinding(cursor)) {
        if (!wasFinder && previous < data->recipeCount) askBench(data,-1,BENCH_CLEAR);
    } else if (recipeReady(data) && next >= data->recipeCount) {
        // The processing index uses no bag or table. Cancel outstanding
        // table previews once on entry, even when switching via a shortcut.
        if (previous < data->recipeCount) askBench(data,-1,BENCH_CLEAR);
    } else if (recipeBrowsing(cursor) && next >= 0 && recipeReady(data)) {
        RecipeRange range = bookSheet(data,next);
        if (wasFinder || !wasList || previous < range.first || previous > range.last)
            askBench(data,range.first,BENCH_LIST);
    } else if (next != previous || wasList) {
        if (next >= 0) askBench(data,next,BENCH_PREVIEW);
        else askBench(data,-1,BENCH_CLEAR);
    }
    __atomic_store_n(&workshopCursor, cursor, __ATOMIC_RELAXED);
    return true;
}

static void refreshDelayedPreview(void)
{
    if (!activeMenu || !currentMenu || !workshopFor(shownTab(GetActiveMenu())) || devstate_left()) {
        previewPending = false;
        return;
    }
    if (!devstate_hud() && !devstate_browsing()) return;
    previewPending = false;
    const WorkshopRecipes *data = menuRecipes();
    BookCursor cursor = __atomic_load_n(&workshopCursor,__ATOMIC_RELAXED);
    int index = recipeIndex(cursor);
    if (!recipeReady(data) || index < 0 || index >= data->recipeCount || recipeFinding(cursor)) return;
    if (recipeBrowsing(cursor)) askBench(data,bookSheet(data,index).first,BENCH_LIST);
    else askBench(data,index,BENCH_PREVIEW);
}

static void changeMenu(void *arg)
{
    GameMod *mod = (GameMod *)arg;
    if (mod) {
        if (!mod->tabs || mod->tab_count < 1) return;
        if (mod->current_shown_tab < 0 || mod->current_shown_tab >= mod->tab_count) mod->current_shown_tab = 0;
        openWorkshop(&mod->tabs[mod->current_shown_tab]);
    }
    currentMenu = mod;
}

// A null page closes the panel again, from one of its own rows. A mod's page may be
// swapped for another one while it is open; the journal and Home are never replaced.
static void openPanel(Tab *page)
{
    if (!page && activeMenu && directPanel()) {
        menu_go_back();
        activeMenu = false;
        return;
    }
    if (!page || !page->entries || page->entry_count < 1 || (activeMenu && (!directPanel() || workshopFor(shownTab(&panel))))) return;
    panel.tabs = page;
    panel.tab_count = 1;
    panel.current_shown_tab = 0;
    changeMenu(&panel);
    activeMenu = true;
}
static void showVolumes(void *unused)
{
    (void)unused;
    Tab *page = (Tab *)getService("extras.volumePage.v1");
    if (!page || !activeMenu || directPanel() || currentMenu == &volumeBars) return;
    volumesFrom = currentMenu;
    volumeBars.tabs = page;
    volumeBars.tab_count = 1;
    changeMenu(&volumeBars);
}
// The Cookbook opens in the world, as if the item were used. Its page takes the place of this menu.
static void showCookbook(void *unused)
{
    (void)unused;
    void (*read)(void) = (void (*)(void))getService("kitchen.cookbook.v1");
    if (!read) return;
    menu_go_back();
    activeMenu = false;
    read();
}
static void openVolumes(void) { showVolumes(NULL); }
void *volumesService(void) { return (void *)openVolumes; }
void *panelService(void) { return (void *)openPanel; }
void *picturesService(void) { return (void *)addPagePictures; }

// Open on the guide or card the player left, as long as its goal is open.
// The map moves on to the next goal by itself.
static void resumeJournal(void)
{
    WorkshopBook *book = workshopFor(shownTab(GetActiveMenu()));
    const WorkshopRecipes *data = menuRecipes();
    BookCursor cursor = journalPlace.cursor;
    if (!book || !recipeReady(data) || cursor == BOOK_AUTO || recipeIndex(cursor) >= bookEntryCount(data)) return;
    int page = (recipeFinding(cursor) ? journalPlace.trail.back[0] : cursor) & BOOK_PAGE_MASK;
    if (!(cursor & BOOK_DETAIL) && recipeIndex(cursor) < 0) return;
    if (page >= bookPages(book) || bookDone(bookAt(book,page),workshopRead(book))) return;
    workshopTrail = journalPlace.trail;
    __atomic_store_n(&workshopCursor,cursor,__ATOMIC_RELAXED);
    int index = recipeIndex(cursor);
    if (index < 0 || index >= data->recipeCount || recipeFinding(cursor)) return;
    if (recipeBrowsing(cursor)) askBench(data,bookSheet(data,index).first,BENCH_LIST);
    else askBench(data,index,BENCH_PREVIEW);
}

void openJournal(void)
{
    Tab *journal = journalTab();
    if (activeMenu || !journal) return;
    openPanel(journal);
    if (activeMenu) resumeJournal();
}

static void showJournal(void *arg)
{
    homeJournal.tabs = (Tab *)arg;
    homeJournal.tab_count = 1;
    homeJournal.current_shown_tab = 0;
    changeMenu(&homeJournal);
    resumeJournal();
}

// Creative has a list of everything in place of the vanilla menu.
static int craftFree(void)
{
    const WorkshopRecipes *data = menuRecipes();
    return data && data->bench && data->shelfCount > 0 && __atomic_load_n(&data->bench->creative,__ATOMIC_ACQUIRE);
}

void openCraftChoice(void)
{
    if (activeMenu || (!devstate_hud() && !devstate_browsing())) return;
    Tab *tab = journalTab();
    const WorkshopRecipes *data = menuRecipes();
    if (!tab || !tab->entries || !tab->entry_count || !workshopFor(tab) || !recipeReady(data)) return;
    int item = validCraftBookmark(&craftBookmark,data) ? craftPageItem(data,craftBookmark.cursor) : 0;
    int job = readyJob(data), choice = craftChoiceStep(craftBookmark.choice,0,craftFree());
    if (job >= 0 && item && job == jobCard(data,craftBookmark.cursor)) {
        item = data->recipes[job].output;
        choice = CRAFT_QUICK;
    }
    choiceSilent = choicePressed = 0;
    __atomic_store_n(&craftSelection,choice | ((unsigned)item << 8),__ATOMIC_RELEASE);
    activeMenu = true;
}

static void closeCraftChoice(void)
{
    __atomic_store_n(&craftSelection,0,__ATOMIC_RELEASE);
    activeMenu = false;
}

static void openPage(bool shelf);
void browseWorkshop(void) { openPage(false); }
static void openPage(bool shelf)
{
    if (craftChoiceActive()) closeCraftChoice();
    Tab *journal = journalTab();
    const WorkshopRecipes *data = menuRecipes();
    if (!journal || !recipeReady(data) || !workshopFor(journal)) return;
    bool entering = !activeMenu || !currentMenu;
    // Crafting from an open journal does not lose the journal's page.
    if (!entering && !quickSession && shownTab(GetActiveMenu()) == journal) journalPlace = currentPlace();
    leaving = false;
    if (!activeMenu) openPanel(journal);
    else if (!currentMenu) {
        homeJournal.tabs = journal;
        homeJournal.tab_count = 1;
        homeJournal.current_shown_tab = 0;
        changeMenu(&homeJournal);
    }
    if (!activeMenu || !currentMenu || shownTab(GetActiveMenu()) != journal) return;
    BookCursor origin = workshopOrigin();
    BookCursor cursor;
    if (shelf && data->shelfCount > 0) {
        if (lastThing < 0 || lastThing >= data->shelfCount) lastThing = 0;
        quickSession = true;
        askBench(data,-1,BENCH_CLEAR);
        __atomic_store_n(&workshopCursor,recipeCursor(origin | RECIPE_BROWSE,bookEntryCount(data)+lastThing,RECIPE_LIST,0,-1),__ATOMIC_RELAXED);
        return;
    }
    if (entering && validCraftBookmark(&craftBookmark,data)) {
        cursor = restoreCraftPage(&craftBookmark,origin,&workshopTrail);
        // The diagrams have done their part. Show the card, ready to craft.
        if ((cursor & RECIPE_PROCESS) && readyJob(data) >= 0 && readyJob(data) == jobCard(data,cursor))
            cursor = processExit(data,cursor,&workshopTrail);
        lastRecipe = recipeIndex(recipeFinding(cursor) ? workshopTrail.back[0] : cursor);
    } else {
        if (lastRecipe < 0 || lastRecipe >= bookEntryCount(data)) lastRecipe = 0;
        cursor = recipeCursor(origin | RECIPE_BROWSE,lastRecipe,RECIPE_LIST,0,-1);
    }
    quickSession = true;
    if (craftBookmark.choice != CRAFT_QUICK) {
        CraftBookmark mark = craftBookmark;
        mark.choice = CRAFT_QUICK;
        rememberCraft(mark);
    }
    if (recipeFinding(cursor) || lastRecipe >= data->recipeCount) askBench(data,-1,BENCH_CLEAR);
    else if (recipeBrowsing(cursor)) askBench(data,bookSheet(data,lastRecipe).first,BENCH_LIST);
    else askBench(data,lastRecipe,BENCH_PREVIEW);
    __atomic_store_n(&workshopCursor,cursor,__ATOMIC_RELAXED);
}

// Someone used a crafting table. The server says so, the input thread opens
// the list with the next sample.
static bool tableUsed;
static void useTable(void) { __atomic_store_n(&tableUsed,true,__ATOMIC_RELEASE); }
void *tableService(void) { return (void *)useTable; }
void pollWorkshop(void)
{
    restoreJob();
    if (previewPending) refreshDelayedPreview();
    if (!__atomic_exchange_n(&tableUsed,false,__ATOMIC_ACQ_REL) || activeMenu || !devstate_hud()) return;
    openPage(false);
}

// Only a confirmed Vanilla selection asks the poll hook for a native press.
// A change of scene, including death, cancels the overlay. A hitch does not:
// loading and saving stop the HUD's reports for up to 0.4 s on the Vita. The
// time counts from the first poll without a report, so a long freeze is fine.
enum { CHOICE_GRACE = 500000 };
bool navigateCraftChoice(uint32_t pressed, uint64_t now)
{
    const bool fresh = devstate_hud();
    if (fresh || devstate_browsing()) choiceSilent = 0;
    else if (!choiceSilent) choiceSilent = now;
    if ((choiceSilent && (devstate_left() || now - choiceSilent >= CHOICE_GRACE)) || (pressed & btnAbort)) {
        closeCraftChoice();
        return false;
    }
    if (choiceSilent) {             // the list needs the world for its answer
        choicePressed |= pressed;
        return false;
    }
    pressed |= choicePressed;
    choicePressed = 0;
    if (pressed & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT | SCE_CTRL_UP | SCE_CTRL_DOWN)) {
        unsigned item = __atomic_load_n(&craftSelection,__ATOMIC_RELAXED) & ~255u;
        int choice = craftChoiceStep(craftChoiceActive(),pressed & (SCE_CTRL_LEFT | SCE_CTRL_UP) ? -1 : 1,craftFree());
        __atomic_store_n(&craftSelection,item | (unsigned)choice,__ATOMIC_RELEASE);
    } else if (pressed & SCE_CTRL_TRIANGLE) {
        // A shortcut, never a new default. Leave Quick Craft's bookmark intact.
        Tab *tab = journalTab();
        if (!tab || !recipeReady(menuRecipes())) return false;
        closeCraftChoice();
        openPanel(tab);
        if (activeMenu) {
            BookCursor base = __atomic_load_n(&workshopCursor,__ATOMIC_RELAXED);
            BookCursor next = ideaCursor(base | IDEA_DIRECT,ideaStart(workshopLastMarks));
            __atomic_store_n(&workshopCursor,next,__ATOMIC_RELAXED);
        }
    } else if (pressed & (btnConfirm | SCE_CTRL_SQUARE)) {
        // Never inject a native Square based on a stale HUD.
        if (!fresh && craftChoiceActive() == CRAFT_VANILLA) return false;
        if (craftChoiceActive() == CRAFT_QUICK) browseWorkshop();
        else if (craftChoiceActive() == CRAFT_ITEMS) {
            CraftBookmark mark = craftBookmark;
            mark.choice = CRAFT_ITEMS;
            rememberCraft(mark);
            closeCraftChoice();
            openPage(true);
        }
        else if (craftChoiceActive() == CRAFT_JOURNAL) {
            CraftBookmark mark = craftBookmark;
            mark.choice = CRAFT_JOURNAL;
            rememberCraft(mark);
            closeCraftChoice();
            openJournal();
        } else {
            CraftBookmark mark = craftBookmark;
            mark.choice = CRAFT_VANILLA;
            rememberCraft(mark);
            closeCraftChoice();
            return true;
        }
    }
    return false;
}

static void showRecipes(void *unused)
{
    (void)unused;
    browseWorkshop();
}

static void showExtras(void *arg)
{
    GameMod *mod = (GameMod *)arg;
    if (!mod || !mod->tabs || !mod->tab_count) return;
    Tab *tab = &mod->tabs[0];
    // The shortcut lands on the first time command. It never runs it.
    for (int i = 0; i < tab->entry_count; ++i) {
        const char *name = tab->entries[i].name;
        if (name && !strncmp(name, "Set day", 7)) {
            tab->current_selected_entry = i;
            break;
        }
    }
    changeMenu(mod);
}

static void showMods(void *unused) { (void)unused; menu.current_shown_tab = PANEL_MODS; }
static void toggleHud(void *unused) { (void)unused; toggleRGBMode(); }

// No placeholders for absent mods. Registration is complete before the
// loader publishes a mod entry and its optional Home shortcut.
static void refreshHome(void)
{
    Tab *journal = journalTab();
    int n = 0;
    if (journal && journal->entries && journal->entry_count) {
        quickActions[n++] = (Entry){"Workshop Journal", showJournal, journal, false, false};
        if (workshopFor(journal) && recipeReady(menuRecipes()))
            quickActions[n++] = (Entry){"Quick Craft", showRecipes, NULL, false, false};
    }
    if (extras) quickActions[n++] = (Entry){"Extras", showExtras, extras, false, false};
    if (getService("extras.volumePage.v1")) quickActions[n++] = (Entry){"Sound volumes", showVolumes, NULL, false, false};
    if (getService("kitchen.cookbook.v1")) quickActions[n++] = (Entry){"Cookbook", showCookbook, NULL, false, false};
    quickActions[n++] = (Entry){"Installed mods", showMods, NULL, false, false};
    loaderTabs[PANEL_HOME] = (Tab){"Home", quickActions, n, 0};
}

void execute_entry(void)
{
    Tab *tab = shownTab(GetActiveMenu());
    if (!tab || !tab->entries || tab->current_selected_entry < 0 || tab->current_selected_entry >= tab->entry_count) return;
    Entry *entry = &tab->entries[tab->current_selected_entry];
    if (entry->func) entry->func(entry->funcArg);
}

void menuHidePanel(void)
{
    if (craftChoiceActive()) {
        closeCraftChoice();
        return;
    }
    leaving = false;    // keep the page in view
    // Select + L also closes journals launched from Home. Drop queued
    // crafting work just as the normal back button does.
    if (directPanel() || (currentMenu && workshopFor(shownTab(GetActiveMenu()))))
        menu_go_back();
}

void menu_go_back(void)
{
    if (currentMenu == &volumeBars) {
        currentMenu = volumesFrom;
        volumesFrom = NULL;
        return;
    }
    if (currentMenu && workshopFor(shownTab(GetActiveMenu()))) {
        rememberPlace();
        askBench(menuRecipes(),-1,BENCH_CLEAR);
    }
    quickSession = leaving = false;
    changeMenu(NULL);
}

// Holding Back leaves for the game from any page, however deep.
void menuLeave(void)
{
    if (craftChoiceActive()) closeCraftChoice();
    else {
        volumesFrom = NULL;
        menu_go_back();
        activeMenu = false;
    }
}

void change_current_tab(int direction)
{
    Menu *active = GetActiveMenu();
    int next = active->current_shown_tab + direction;
    if (next >= 0 && next < active->tab_count) {
        active->current_shown_tab = next;
        openWorkshop(shownTab(active));
    }
}

void change_current_entry(int direction)
{
    Tab *tab = shownTab(GetActiveMenu());
    if (!tab) return;
    if (tab->entries) tab->current_selected_entry = panelStep(tab,tab->current_selected_entry,actionCount(tab),0,direction);
}
// Only the pages that are not lists have a left and a right.
void change_current_column(int direction)
{
    Tab *tab = shownTab(GetActiveMenu());
    if (!tab || !tab->entries) return;
    int row = tab->current_selected_entry;
    if (levelsPage(tab)) {
        const Entry *entry = row >= 0 && row < LEVEL_ROWS ? &tab->entries[row + (direction < 0 ? 1 : 2) * LEVEL_ROWS] : NULL;
        if (entry && entry->func) entry->func(entry->funcArg);
        return;
    }
    tab->current_selected_entry = panelStep(tab,row,actionCount(tab),direction,0);
}
