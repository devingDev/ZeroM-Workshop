// The journal with the game's recipes and the Creative list in it. Draws every
// page and every selection and walks through all of it with the buttons.
namespace everything {
using namespace gameRecipes;
#include "game_fixture.inc"
static std::vector<WorkshopThing> shelf;
static std::vector<WorkshopPicture> pictures;
static const char *const shelfNames[] = {"Building","Decoration","Redstone","Materials","Food","Tools","Brewing","Other"};

static const WorkshopRecipes &load(bool real)
{
    auto all = real ? dump(getenv("GAME_RECIPES")) : handmade();
    if (!real) {
        // Two and a half pages in one group, with the longest names there can be.
        for (int i = 0; i < 100; ++i) {
            names[{1500+i,0}] = "Wide Mossy Mushroom Wool " + std::to_string(1000+i) + "Wm";
            all.push_back(make(0,false,1500+i,0,1+i%64,{5|ANY,uint32_t(265+i%2),5|ANY}));
        }
        things.clear();
        for (int i = 0; i < 300; ++i) things.push_back("Thing number " + std::to_string(i));
        things[1] = "Wide Mossy Mushroom Wool 1000Wm";
    }
    game.start(workshop_recipes::catalogue(testRecipeIcon,&controller::bench));
    for (const auto &s : all) game.add(s,nameOf);
    game.finish();
    shelf.clear();
    pictures.assign(game.all.itemCount + things.size(),WorkshopPicture{});
    for (size_t p = 1; p < pictures.size(); ++p) {
        pictures[p].ink[1] = uint16_t(0x8000 | p*37);
        memset(pictures[p].pixels,0x11,sizeof pictures[p].pixels);
    }
    for (size_t i = 0; i < things.size(); ++i)
        shelf.push_back({things[i].c_str(),uint16_t(i%3 ? game.all.itemCount+i : 1 + i%(game.all.itemCount-1)),
                         uint8_t(i*8/things.size())});
    game.all.pictures = pictures.data();
    game.all.shelf = shelf.data();
    game.all.shelfCount = int(shelf.size());
    game.all.shelfNames = shelfNames;
    game.all.shelfGroups = 8;
    assert(recipeReady(&game.all) && bookTotal(&game.all) < BOOK_ENTRIES);
    return game.all;
}

static int given, givenThing, givenCount;
static void give(int thing, int count) { ++given; givenThing = thing; givenCount = count; controller::bench_taken(); }

static void draw(const WorkshopRecipes &d)
{
    static std::vector<uint32_t> frame(720*408);
    int drawn = 0;
    auto show = [&](BookCursor c) { assert(bookRender(&workshopBook,&d,c,1,frame.data(),720,720,408)); ++drawn; };
    for (int i = d.ownCount; i < d.recipeCount; ++i) {
        const RecipeRange sheet = bookSheet(&d,i);
        controller::bench.reply = benchResult(sheet.first,i & 1 ? BENCH_LIST_STORAGE : BENCH_LISTED) | BenchWord(0x5555) << BENCH_SUPPLY;
        const BookCursor circle = i & 2 ? BOOK_CIRCLE_OK : 0;
        show(recipeCursor(circle | RECIPE_BROWSE,i,RECIPE_LIST,0,-1));
        if (i == sheet.first) show(recipeCursor(circle | RECIPE_BROWSE,i,RECIPE_LIST,0,-1) | RECIPE_GROUPS);
        controller::bench.reply = benchResult(i,BENCH_MISSING);
        const RecipeList list = recipeList(&d.recipes[i]);
        RecipeTrail trail{};
        BookCursor position = recipeCursor(circle | RECIPE_BROWSE,i,0,0,-1);
        for (int row = 0; row < list.size; ++row) {
            assert(recipeRow(position) == row && !recipeBrowsing(position));
            const auto next = workshopMove(&workshopBook,&d,0,position,BOOK_DOWN,&trail);
            assert(workshopMove(&workshopBook,&d,0,next,BOOK_UP,&trail) == position);
            if (row == 8) {
                const auto find = workshopMove(&workshopBook,&d,0,position,BOOK_FIND,&trail);
                assert(recipeFinding(find) && finderFilter(find) == list.item[row]);
                assert(finderItem(find) == d.index->uses[d.index->offsets[list.item[row]]]);
                assert(workshopMove(&workshopBook,&d,0,find,BOOK_BACK,&trail) == position);
            }
            show(position);
            position = next;
        }
        assert(recipeRow(position) == 0);
    }
    for (int i = bookEntryCount(&d); i < bookTotal(&d); ++i) {
        const BookCursor c = recipeCursor((i & 1 ? BOOK_CIRCLE_OK : 0) | RECIPE_BROWSE,i,RECIPE_LIST,0,-1);
        show(c);
        if (i == bookSheet(&d,i).first) show(c | RECIPE_GROUPS);
    }
    controller::bench.reply = 0;
    printf("PASS  %d pictures of recipe pages, cards and the Creative list\n",drawn);
}

// Every place is reachable, and the D-pad does what the picture suggests.
static void walk(const WorkshopRecipes &d)
{
    WorkshopMarks marks = 0;
    RecipeTrail trail = {};
    auto move = [&](BookCursor c, BookAction a) { return workshopMove(&workshopBook,&d,marks,c,a,&trail); };
    int moves = 0;
    for (int i = d.ownCount; i < bookTotal(&d); ++i) {
        if (i >= d.recipeCount && i < bookEntryCount(&d)) continue;
        const RecipeRange range = bookEntryRange(&d,i);
        const int at = i-range.first, count = range.last-range.first+1;
        const BookCursor c = recipeCursor(RECIPE_BROWSE,i,RECIPE_LIST,0,-1);
        assert(recipeIndex(move(c,BOOK_RIGHT)) == (i == range.last ? range.first : i+1));
        const BookCursor left = move(c,BOOK_LEFT);
        if (at % GRID_ACROSS) assert(recipeIndex(left) == i-1 && !recipeGrouping(left));
        else {
            assert(recipeGrouping(left) && recipeIndex(left) == i);
            assert(move(left,BOOK_RIGHT) == c && move(left,BOOK_LEFT) == left);
            const int down = recipeIndex(move(left,BOOK_DOWN)), up = recipeIndex(move(left,BOOK_UP));
            assert(bookEntryRange(&d,down).first == down && bookEntryRange(&d,up).first == up);
            assert((bookThing(&d,down) >= 0) == (bookThing(&d,i) >= 0) && (bookThing(&d,up) >= 0) == (bookThing(&d,i) >= 0));
        }
        const int down = recipeIndex(move(c,BOOK_DOWN)) - range.first, up = recipeIndex(move(c,BOOK_UP)) - range.first;
        assert(down >= 0 && down < count && up >= 0 && up < count);
        if (at + GRID_ACROSS < count) assert(down == at + GRID_ACROSS);
        if (at >= GRID_ACROSS) assert(up == at - GRID_ACROSS);
        moves += 6;
    }
    // All groups by R, once around, for the recipes and for the shelf.
    for (int from : {0,bookEntryCount(&d)}) {
        std::set<int> seen;
        BookCursor c = recipeCursor(RECIPE_BROWSE,from,RECIPE_LIST,0,-1);
        while (seen.insert(recipeIndex(c)).second) {
            const BookCursor next = move(c,BOOK_R);
            assert(move(next,BOOK_L) == c);
            c = next;
        }
        assert(int(seen.size()) == (from ? d.shelfGroups : d.categoryCount+1) && recipeIndex(c) == from);
    }
    printf("PASS  %d steps on the picture pages, all groups in a circle\n",moves);
}

static void play(const WorkshopRecipes &d)
{
    using namespace controller;
    const auto keep = data;
    const auto oldGive = bench.give;
    const WorkshopMarks marks = workshopRead(&workshopBook);
    data = d;
    bench.give = give;
    for (bool circle : {false,true}) {
        // Survival: the choice has no list of everything.
        start(circle,0,0);
        lastThing = 0;
        press(SCE_CTRL_SQUARE);
        assert(craftChoiceActive() == CRAFT_QUICK);
        press(SCE_CTRL_LEFT); assert(craftChoiceActive() == CRAFT_QUICK);
        press(SCE_CTRL_RIGHT); press(SCE_CTRL_RIGHT); press(SCE_CTRL_RIGHT);
        assert(craftChoiceActive() == CRAFT_VANILLA);
        press(btnAbort);
        // Creative: it stands first.
        bench.creative = 1;
        given = 0;
        press(SCE_CTRL_SQUARE);
        assert(craftChoiceActive() == CRAFT_QUICK);
        press(SCE_CTRL_LEFT); assert(craftChoiceActive() == CRAFT_ITEMS);
        press(btnConfirm);
        assert(activeMenu && !craftChoiceActive() && bookThing(&data,recipeIndex(workshopCursor)) == 0 && savedMark.choice == CRAFT_ITEMS);
        press(btnConfirm); assert(given == 1 && givenThing == 0 && givenCount == 0 && bench.taken);
        press(SCE_CTRL_RIGHT); press(SCE_CTRL_DOWN);
        press(SCE_CTRL_SQUARE); assert(given == 2 && givenThing == 1+GRID_ACROSS && givenCount == 1);
        for (int i = 0; i < 40; ++i) poll(btnConfirm);
        poll(0); assert(given == 3);                        // held, it is one stack
        const BookCursor there = workshopCursor;
        press(SCE_CTRL_START); press(SCE_CTRL_TRIANGLE); assert(workshopCursor == there);
        char line[192];
        workshopReport(line,sizeof line,1);
        assert(strstr(line,(std::string(" items [") + shelf[1+GRID_ACROSS].name + "]").c_str()));
        hud = false; press(btnConfirm); hud = true; assert(given == 3);
        assert(!crafts && !previews && !groups && !bench.job && lastRecipe == 0);
        press(btnAbort); assert(!activeMenu && !bench.job);
        assert(savedMark.choice == CRAFT_ITEMS && !validCraftBookmark(&savedMark,&data));
        // The list comes back where it was, the crafting list where that was.
        press(SCE_CTRL_SQUARE); assert(craftChoiceActive() == CRAFT_ITEMS);
        press(btnConfirm); assert(workshopCursor == there);
        press(btnAbort);
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
        assert(recipeBrowsing(workshopCursor) && recipeIndex(workshopCursor) == 0);
        press(btnAbort);
        bench.creative = 0;
        // Back in Survival the saved choice falls on something that is there.
        press(SCE_CTRL_SQUARE); assert(craftChoiceActive() == CRAFT_QUICK); press(btnAbort);

        // A recipe of the game: each page asks once, the card crafts, and it is remembered.
        start(circle,0,data.ownCount);
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE);
        assert(recipeIndex(workshopCursor) == data.ownCount && groups == 1);
        const RecipeRange range = recipeRange(&data,data.ownCount);
        const int pages = (range.last-range.first)/RECIPE_PAGE + 1;
        for (int i = range.first; i < range.last; ++i) press(SCE_CTRL_RIGHT);
        assert(recipeIndex(workshopCursor) == range.last && groups == pages);
        press(btnConfirm); assert(previews == 1);
        press(SCE_CTRL_SQUARE); assert(crafts == 1);
        const BookCursor card = workshopCursor;
        press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);
        CraftBookmark mark = savedMark;
        assert(!activeMenu && validCraftBookmark(&mark,&data));
        // Another catalogue, for example before the game's part has joined.
        const auto all = data;
        data = keep;
        assert(!validCraftBookmark(&mark,&data));
        start(circle,0,0);
        craftBookmark = mark;
        poll(0); assert(!jobRestored && !activeMenu);
        data = all;
        poll(0); assert(jobRestored);
        press(SCE_CTRL_SELECT|SCE_CTRL_TRIANGLE); assert(workshopCursor == card);
        press(SCE_CTRL_SELECT|SCE_CTRL_LTRIGGER);

        // A crafting table, once per use, and only from the world.
        start(circle,0,0);
        const auto use = reinterpret_cast<void (*)()>(tableService());
        use(); poll(0); assert(activeMenu && recipeBrowsing(workshopCursor) && groups == 1);
        press(btnAbort); poll(0); assert(!activeMenu);
        hud = false; use(); poll(0); hud = true; poll(0); assert(!activeMenu);
    }
    data = keep;
    bench.give = oldGive;
    bench.taken = bench.reply = 0;
    start(false,0,0);
    workshopPublish(&workshopBook,marks);
    puts("PASS  Creative list, the game's recipes and the crafting table with the buttons");
}

static void run()
{
    for (bool real : {false,true}) {
        if (real && !getenv("GAME_RECIPES")) continue;
        const auto &d = load(real);
        draw(d);
        walk(d);
        play(d);
    }
}
} // namespace everything
