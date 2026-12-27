// Exercise the actual guide data, plus a deliberately over-deep chain.
#include "../src/workshop_recipe_data.h"

static int recipeLookups;
static const uint8_t *testRecipeIcon(int id, int aux)
{
    if (const uint8_t *sign = guideSign(id)) return sign;
    ++recipeLookups;
    if (auto *icon = workshopLocalIcon(id,aux)) return icon;
    return recipeIcon(id,aux); // in-process stand-in for the Pipez service
}

static void testArtwork(const WorkshopRecipes &data)
{
    for (int i=0; i<NUM_ITEMS; ++i) {
        assert(ITEMS[i].id == FIRST_ITEM + i);
        assert(testRecipeIcon(FIRST_ITEM+i,0) == ITEMS[i].icon);
    }
    int n = 0;
    for (int i=1; i<data.itemCount; ++i) {
        const auto &item = data.items[i];
        const auto *image = testRecipeIcon(item.id,item.aux);
        if (item.id < 1000 && item.id != ZM_BLOCK_PIPEZ) {
            assert(!image);
            continue;
        }
        // The kitchen stations come from KitchenMod: recipeArt falls back to the page pictures.
        if (!image) image = crops::pictureOfItem(item.id,item.aux);
        if (!image) image = beyond::pictureOf(item.id,item.aux);
        assert(image);
        int visible = 0;
        for (int j=0; j<256; ++j) visible += image[j*4+3] != 0;
        assert(visible > 0);
        ++n;
    }
    for (int id : {ORE_ITEM_ID,MACHINE_ITEM_ID,GAS_ITEM_ID,WORKSHOP_ITEM_ID,PIPE_ID}) {
        assert(!testRecipeIcon(id,-1) && !testRecipeIcon(id,16));
    }
    printf("PASS  %d live mod icons in the journal, %d item definitions in saved order\n",n,NUM_ITEMS);
}

static void testRecipeTrail()
{
    WorkshopRecipe cards[10] = {};
    WorkshopRecipeItem parts[11] = {};
    const char *group = "Trail";
    for (int i = 0; i < 10; ++i) {
        cards[i].output = i + 1;
        cards[i].amount = 1;
        cards[i].cells[0] = i == 9 ? 1 : i + 2;
    }
    WorkshopRecipes data = {parts, cards, &group, 11, 10, 1, nullptr, nullptr, nullptr, 0, nullptr};
    RecipeTrail trail = {};
    BookCursor start = recipeCursor(BOOK_DETAIL, 0, 0, 0, -1), cursor = start;
    auto press = [&](BookAction action) {
        cursor = workshopMove(&workshopBook, &data, 0, cursor, action, &trail);
    };
    for (int i = 1; i <= RECIPE_DEPTH; ++i) {
        press(BOOK_OPEN);
        assert(recipeIndex(cursor) == i && recipeParent(cursor) == i - 1 && recipeDepth(cursor) == i);
    }
    press(BOOK_OPEN);
    assert(recipeDepth(cursor) == RECIPE_DEPTH && recipeIndex(cursor) == RECIPE_DEPTH);
    for (int i = RECIPE_DEPTH; i; --i) press(BOOK_BACK);
    assert(cursor == start);
    cards[3].cells[0] = 1;
    for (int i = 0; i < 4; ++i) press(BOOK_OPEN);
    assert(cursor == start); // cycle unwinds instead of duplicating its first card
    cards[0].cells[0] = 1;
    press(BOOK_OPEN);
    assert(cursor == start);
}

static bool recipeHeadingHas(int color)
{
    // Skip the permanent journal icon, RECIPES heading and trail dots.
    for (int y = 0; y < 22; ++y)
        if (std::find(bookPixels[y] + 84, bookPixels[y] + 320, color) != bookPixels[y] + 320)
            return true;
    return false;
}

static void testGoalHelp()
{
    auto goal = [](WorkshopMarks mark) -> const WorkshopQuest & {
        for (const auto &q : workshopPages) if (q.marks == mark) return q;
        std::abort();
    };
    // These discoveries fire when the block first enters the inventory.
    for (int type : {M_GENERATOR, M_INFUSE, M_SEPARATOR, M_REACTOR, M_BUILDER, M_CLOCHE})
        assert(!std::strncmp(goal(workshopMachine(type)).title, "Craft ", 6));
    assert(std::strstr(goal(Q_BURN).summary, "Reactor guide"));
    // Every guide is a strip of picture steps: a drawing and two panels, or three panels. Each picture has art.
    int missing = 0;
    for (int page = 0; page < workshopCount + workshopBook.tipCount; ++page) {
        const WorkshopQuest &q = *bookAt(&workshopBook, page);
        int panels = 0;
        for (const char *s = q.instructions; *s; ++panels) {
            assert(stepRow(0, 0, s, stepScale(s), 0) <= STEP_ROOM);
            int pictures = 0;
            for (; *s != '\n'; ++s) {
                assert(*s && *s != '\f');
                if (*s == '{') ++pictures;
                if (*s != PAGE_PICTURE) continue;
                ++pictures;
                unsigned code = pagePictureCode(s);
                bool known = testRecipeIcon(int(code >> 5), int(code & 31)) || guideSign(int(code >> 5)) || crops::pictureOfItem(int(code >> 5), int(code & 31)) || beyond::pictureOf(int(code >> 5), int(code & 31));
                for (const auto &c : workshopCells) known |= c.id == int(code >> 5);
                if (!known) std::printf("no picture %u:%u in %s\n", code >> 5, code & 31, q.title);
                missing += !known;
                s += 3;
            }
            int lines = stepWords(0, 0, STEP_ROOM, ++s, 0);
            if (!pictures || lines < 1 || lines > STEP_LINES) std::printf("panel %d of %s: %d lines\n", panels, q.title, lines);
            assert(pictures && lines >= 1 && lines <= STEP_LINES);
            while (*s && *s != '\f') ++s;
            if (*s) ++s;
        }
        if (panels != (q.illustration == BOOK_ICON ? 3 : 2)) std::printf("%s: %d panels\n", q.title, panels);
        assert(panels == (q.illustration == BOOK_ICON ? 3 : 2));
    }
    assert(std::strstr(goal(Q_CONTROLLER).tip, "8 blocks"));
    assert(goal(Q_CLOCHE).chapter == goal(Q_BIO).chapter && goal(Q_CLOCHE).project);
    assert(std::strstr(goal(Q_CLOCHE).tip, "Heat Generator") &&
           std::strstr(goal(Q_CLOCHE).instructions, "Side by side") &&
           std::strstr(goal(Q_CLOCHE).tip, "Crusher filter"));
    assert(std::strstr(goal(Q_BURN).instructions, "Enrich uranium ore"));
    assert(goal(Q_SINK).chapter == goal(Q_WATER_TANK).chapter && goal(Q_SINK).project);
    assert(std::strstr(goal(Q_SINK).instructions, "Empty bucket") &&
           std::strstr(goal(Q_SINK).tip, "Fluid or Universal Pipe"));
    assert(std::strstr(goal(Q_GAS_TANK).summary, "Chemical Tank") &&
           std::strstr(goal(Q_GAS_TANK).summary, "8,000 mB") &&
           std::strstr(goal(Q_GAS_TANK).summary, "16,000 mB"));
    std::fflush(stdout);
    assert(!missing);
}

// Optional live assets for local previews only. CI uses synthetic pixels
// in workshop_atlas.cpp and the regular fallback drawings here.
static bool previewAtlas(const char *path, int items)
{
    if (!path) return false;
    char name[1024];
    snprintf(name,sizeof name,"%s/%s_atlas.bmp",path,items ? "items" : "blocks");
    FILE *file = fopen(name,"rb");
    if (!file) return false;
    unsigned char header[54];
    assert(fread(header,1,sizeof header,file) == sizeof header);
    int w,h;
    memcpy(&w,header+18,4);
    memcpy(&h,header+22,4);
    assert(w == 256 && h < 0 && h >= -1088 && header[28] == 32 && header[10] == 54);
    std::vector<uint8_t> bytes(w * -h * 4);
    assert(fread(bytes.data(),1,bytes.size(),file) == bytes.size());
    fclose(file);
    assert(workshopReadAtlas(items,bytes.data(),w,-h,-h/16,1) == (items ? 42 : 17));
    return true;
}

#include "workshop_processes.inc"
#include "workshop_finder.inc"

static void testRecipeBrowser(const char *dir)
{
    static WorkshopBench bench = {};
    static const WorkshopRecipes data = workshop_recipes::catalogue(testRecipeIcon,&bench);
    RecipeTrail history = {};
    auto move = [&](BookCursor cursor, BookAction action) {
        return workshopMove(&workshopBook,&data,0,cursor,action,&history);
    };
    if (dir && previewAtlas(getenv("WORKSHOP_ATLAS"),1))
        assert(previewAtlas(getenv("WORKSHOP_ATLAS"),0));
    testArtwork(data);
    testGuideShortcuts(dir,data);
    testProcessIndex(dir,data);
    testFinder(dir,data);
    testMixedRecipePaths(data);
    int screens = 0, partial = 0, processChecks = 0, inputChecks = 0, nestedChecks = 0;
    bool seen[256] = {};
    for (int confirm : {0,int(BOOK_CIRCLE_OK)}) for (int i = 0; i < data.recipeCount; ++i) {
        BookCursor list = recipeCursor(confirm | RECIPE_BROWSE,i,RECIPE_LIST,0,-1);
        const auto &card = data.recipes[i];
        auto range = recipeRange(&data,i);
        int count = range.last-range.first+1;
        assert(count <= BENCH_GROUP_SLOTS);
        bench.reply = benchResult(range.first,BENCH_LISTED);
        assert(move(list,BOOK_NEXT)==list);
        for (int j=0;j<count;++j) {
            bench.reply = benchResult(range.first,BENCH_LISTED) | (BenchWord(1)<<(BENCH_SUPPLY+j));
            assert(recipeIndex(move(list,BOOK_NEXT))==range.first+j);
        }
        bench.reply = benchResult(range.first,BENCH_LISTED) | (((BenchWord(1)<<count)-1)<<BENCH_SUPPLY);
        assert(move(list,BOOK_NEXT)==move(list,BOOK_DOWN));
        assert(recipeBrowsing(list) && recipeIndex(list) == i);
        assert(move(list,BOOK_BACK) == (BookCursor)confirm);
        assert(move(move(list,BOOK_UP),BOOK_DOWN) == list);
        assert(move(move(list,BOOK_DOWN),BOOK_UP) == list);
        assert(recipeIndex(move(move(list,BOOK_L),BOOK_R)) == range.first);
        // Left leads to the groups, and up and down walk through them there. Right and confirm go back to the items.
        BookCursor side = move(list,BOOK_LEFT);
        assert(recipeGrouping(side) && !recipeGrouping(list) && recipeIndex(side) == i && !recipeCanCraft(side) && move(list,BOOK_RIGHT) == list);
        assert(move(side,BOOK_RIGHT) == list && move(side,BOOK_OPEN) == list && move(side,BOOK_LEFT) == side && move(side,BOOK_RECIPES) == side);
        assert(move(side,BOOK_UP) == (move(list,BOOK_L) | RECIPE_GROUPS) && move(side,BOOK_DOWN) == (move(list,BOOK_R) | RECIPE_GROUPS));
        assert(move(side,BOOK_L) == move(side,BOOK_UP) && move(side,BOOK_R) == move(side,BOOK_DOWN) && move(side,BOOK_BACK) == (BookCursor)confirm);
        assert(!recipeGrouping(move(side,BOOK_NEXT)) && move(side,BOOK_NEXT) == move(list,BOOK_NEXT));
        assert(recipeFinding(move(side,BOOK_FIND)) && !recipeGrouping(move(side,BOOK_FIND)) && move(move(side,BOOK_FIND),BOOK_BACK) == side);
        int batch;
        assert(!creativeTake(&data,side,&batch) && creativeTake(&data,list,&batch) == card.output && batch == card.amount);
        bookPaint(&workshopBook,&data,0,side,1);
        BookCursor guide = move(list,BOOK_RECIPES);
        assert(recipeIndex(guide) < 0);
        // No quest bit is left for these three. Their cards return to the map, like the vanilla ones.
        if (card.category != workshop_recipes::data::Vanilla && card.category != workshop_recipes::data::Kitchen && card.category != workshop_recipes::data::Space && card.output != workshop_recipes::data::Waystone &&
            card.output != workshop_recipes::data::Backpack && card.output != workshop_recipes::data::Wand && card.output != workshop_recipes::data::StoneWand &&
            card.output != workshop_recipes::data::Solar && card.output != workshop_recipes::data::Solar2 && card.output != workshop_recipes::data::Solar3 && card.output != workshop_recipes::data::Solar4 && card.output != workshop_recipes::data::StarPanel && card.output != workshop_recipes::data::Drill && card.output != workshop_recipes::data::MobFarm && card.output != workshop_recipes::data::MobCard) assert(card.marks && (guide & BOOK_DETAIL));
        if (card.marks) {
            assert(workshopPages[bookPage(&workshopBook,0,guide)].marks & card.marks);
            assert(recipeParent(guide) == i && !recipeCanCraft(guide));
            auto returned = move(guide,BOOK_BACK);
            assert(recipeBrowsing(returned) && recipeIndex(returned) == i && (returned & BOOK_CIRCLE_OK) == (unsigned)confirm);
            auto exact = move(guide,BOOK_RECIPES);
            assert(recipeIndex(exact) == i && recipeCanCraft(exact));
            assert(move(exact,BOOK_BACK) == returned);
            assert(recipeParent(move(guide,BOOK_LEFT)) == -1 && recipeParent(move(guide,BOOK_OPEN)) == -1);
        }
        if (card.marks & Q_PIPE) assert(workshopPages[bookPage(&workshopBook,0,guide)].marks == Q_PIPE);
        bookPaint(&workshopBook,&data,0,list,1);
        BookCursor cursor = move(list,BOOK_OPEN);
        assert((cursor & RECIPE_BROWSE) && !recipeBrowsing(cursor));
        assert(recipeIndex(cursor) == i && move(cursor,BOOK_BACK) == list);
        assert(move(cursor,BOOK_RECIPES) == list);
        auto child = move(cursor,BOOK_OPEN);
        if (child != cursor) assert(move(child,BOOK_BACK) == cursor);
        RecipeList materials = recipeList(&card);
        for (int j=0; j<materials.size; ++j) {
            int source = recipeSource(&data,cursor,materials.item[j]);
            if (const auto *p = recipeProcess(&data,materials.item[j])) {
                assert(source < 0 && recipeArt(&data,p->product) && recipeArt(&data,p->machine));
                seen[p->product] = true;
                BookCursor selected = recipeCursor(cursor,i,j,0,-1);
                BookCursor steps = move(selected,BOOK_OPEN);
                assert(steps == (selected | RECIPE_PROCESS) && !recipeCanCraft(steps));
                assert(recipeCanCraft(selected) && !recipeCanCraft(list));
                assert(move(steps,BOOK_NEXT) == steps && move(steps,BOOK_BACK) == selected);
                assert(move(steps,BOOK_RECIPES) == selected);
                BookCursor machine = move(steps,BOOK_OPEN);
                assert(recipeCanCraft(machine) && recipeDepth(machine)==1);
                assert(bookEntryProcess(&data,recipeParent(machine)) == p);
                assert(data.recipes[recipeIndex(machine)].output==p->machine && move(machine,BOOK_BACK)==steps);
                for (int have=0; have<=materials.count[j]; ++have) {
                    int need = materials.count[j];
                    int batches = processBatches(p,need,have);
                    assert(batches >= 1 && batches*p->yield+have >= need);
                    assert(batches == 1 || (batches-1)*p->yield+have < need);
                    for (const auto &s : p->inputs) if (s.item) {
                        int cost = processCost(&s,batches);
                        assert(cost > 0 && cost % s.amount == 0);
                        if (!s.batches) assert(cost == s.amount);
                        else assert(cost/s.amount*s.batches >= batches && (cost/s.amount-1)*s.batches < batches);
                    }
                    bench.reply = benchResult(i,have<need ? BENCH_MISSING : BENCH_READY) | benchSupply(&materials,j,have,0);
                    bookPaint(&workshopBook,&data,0,steps,1);
                    ++processChecks;
                    auto focus = steps;
                    for (int k = 0; k < processRows(&data,p); ++k) {
                        auto next = move(focus,BOOK_DOWN);
                        assert(move(next,BOOK_UP) == focus && !recipeCanCraft(next));
                        focus = next;
                        ++inputChecks;
                        assert(move(focus,BOOK_NEXT) == focus && move(focus,BOOK_BACK) == selected);
                        const auto &part = p->inputs[k];
                        const auto &info = data.items[part.item];
                        assert(*info.hint && info.source < data.itemCount);
                        bookPaint(&workshopBook,&data,0,focus,1);
                        auto open = move(focus,BOOK_OPEN);
                        if (const auto *sub = recipeProcess(&data,part.item)) {
                            auto view = processView(&data,open,&materials,have);
                            assert(!info.source && view.step == sub && view.focus == 0 && view.have == -1);
                            assert(view.forItem == p->product && view.needed == processCost(&part,batches));
                            assert(!recipeCanCraft(open) && move(open,BOOK_NEXT) == open);
                            assert(move(open,BOOK_BACK) == focus && move(open,BOOK_RECIPES) == selected);
                            bookPaint(&workshopBook,&data,0,open,1);
                            auto machineCard = move(open,BOOK_OPEN);
                            assert(recipeCanCraft(machineCard) && data.recipes[recipeIndex(machineCard)].output == sub->machine);
                            assert(move(machineCard,BOOK_BACK) == open);
                            auto material = move(open,BOOK_DOWN);
                            assert(move(material,BOOK_BACK) == focus && move(material,BOOK_RECIPES) == selected);
                            bookPaint(&workshopBook,&data,0,material,1);
                            ++nestedChecks;
                        } else if (info.source) {
                            assert(recipeCanCraft(open) && data.recipes[recipeIndex(open)].output == info.source);
                            assert(move(open,BOOK_BACK) == focus);
                        } else assert(open == focus);
                    }
                    assert(move(focus,BOOK_DOWN) == steps);
                    if (!dir || confirm) continue;
                    using namespace workshop_recipes::data;
                    auto show = [&](const char *name, BookCursor page) {
                        preview(dir,name,720,408,page,0,&data);
                        preview(dir,name,960,544,page,0,&data);
                    };
                    if (card.output == Builder && p->product == Substrate && have == 1) {
                        auto fuel = move(steps,BOOK_DOWN);
                        auto crush = move(fuel,BOOK_OPEN);
                        auto wheat = move(crush,BOOK_DOWN);
                        auto gas = move(fuel,BOOK_DOWN);
                        auto view = processView(&data,crush,&materials,have);
                        assert(need == 4 && view.needed == 6 && view.step->product == BioFuel);
                        int runs = processBatches(view.step,view.needed,0);
                        assert(runs*view.step->yield == 8 && processCost(view.step->inputs,runs) == 2);
                        auto cloche = move(wheat,BOOK_OPEN);
                        auto crop = processView(&data,cloche,&materials,have);
                        assert(crop.step && crop.step->product == Wheat && crop.needed == 2);
                        assert(move(cloche,BOOK_BACK) == wheat && move(wheat,BOOK_BACK) == fuel);
                        assert(processCost(&crop.step->inputs[0],2) == 1 && processCost(&crop.step->inputs[1],2) == 200);
                        show("substrate-cloche",cloche);
                        auto split = move(gas,BOOK_OPEN);
                        auto request = processView(&data,split,&materials,have);
                        assert(request.step->product == Hydrogen && request.needed == 300);
                        assert(processBatches(request.step,request.needed,0) == 150);
                        assert(move(split,BOOK_BACK) == gas && move(split,BOOK_RECIPES) == selected);
                        assert(data.recipes[recipeIndex(move(split,BOOK_OPEN))].output == Separator);
                        show("substrate-separator",split);
                        show("substrate-fuel",fuel);
                        show("substrate-crush",crush);
                        show("substrate-wheat",wheat);
                        show("substrate-hydrogen",gas);
                        puts("PASS  Builder short 3 Substrate needs 6 Bio Fuel. Two wheat make 8. 150 mB water gives 300 mB hydrogen");
                    }
                    if (card.output == Reactor && p->product == Strong && have == 1) {
                        auto alloy = move(steps,BOOK_DOWN);
                        show("alloy-infuse",move(alloy,BOOK_OPEN));
                        show("alloy-enrich",move(move(alloy,BOOK_DOWN),BOOK_OPEN));
                    }
                    if (card.output == Reactor && p->product == Crystal && !have)
                        show("crystal-slurry",move(steps,BOOK_DOWN));
                    if (card.output == Crusher && p->product == Basic && have == 0) {
                        assert(need == 2 && p->machine == Infuser && processCost(&p->inputs[0],batches) == 2 &&
                               processCost(&p->inputs[1],batches) == 4);
                        assert(move(cursor,BOOK_DOWN) == selected && move(move(machine,BOOK_BACK),BOOK_BACK) == selected);
                        auto osmium = move(steps,BOOK_DOWN);
                        show("crusher-osmium",osmium);
                        show("crusher-redstone",move(osmium,BOOK_DOWN));
                        for (int width : {720,960}) {
                            const int height = width == 720 ? 408 : 544;
                            preview(dir,"crusher-circuit",width,height,selected,0,&data);
                            preview(dir,"crusher-steps",width,height,steps,0,&data);
                            bench.reply = benchResult(recipeIndex(machine),BENCH_MISSING);
                            preview(dir,"crusher-infuser",width,height,machine,0,&data);
                            bench.reply = benchResult(i,BENCH_MISSING);
                        }
                        puts("PASS  Crusher to two Basic Control Circuits, 2 osmium and 4 redstone, Infuser and back");
                    }
                    const char *example = card.output == Reactor && p->product == Strong && have == 1 ? "alloy-steps" :
                                          card.output == Advanced && p->product == Basic && !have ? "circuit-steps" :
                                          card.output == Heat && p->product == Steel && !have ? "steel-steps" :
                                          card.output == Builder && p->product == Substrate && have == 1 ? "substrate-steps" :
                                          card.output == Body && p->product == Core && have ? "core-steps" : nullptr;
                    if (example) {
                        preview(dir,example,720,408,steps,0,&data);
                        preview(dir,example,960,544,steps,0,&data);
                    }
                }
                continue;
            }
            if (source < 0) continue;
            int amount = data.recipes[source].amount;
            for (int have=0; have<=materials.count[j]; ++have) {
                BenchWord supply = benchSupply(&materials,j,have,0);
                int batches = recipeBatches(&materials,j,supply,amount);
                assert(have + batches*amount >= materials.count[j]);
                assert(!batches || have + (batches-1)*amount < materials.count[j]);
                ++partial;
            }
        }
        for (int s = BENCH_CHECK; s <= BENCH_MADE_STORAGE; ++s) {
            if (benchListed((BenchStatus)s)) continue;
            bench.reply = benchResult(i,(BenchStatus)s);
            bool near = s == BENCH_STORAGE || s == BENCH_MISSING_STORAGE || s == BENCH_MADE_STORAGE;
            for (int j = 0; j < materials.size; ++j) {
                int need = materials.count[j];
                bool missing = (s == BENCH_MISSING || s == BENCH_MISSING_STORAGE) && (j == 0 || j == 2);
                int have = missing ? need-1 : need;
                int stored = near ? (j % 2 ? have : (have+1)/2) : 0;
                bench.reply |= benchSupply(&materials,j,have,stored);
                assert(benchFilled(bench.reply,&materials,j) == have && benchStored(bench.reply,&materials,j) == stored);
            }
            bookPaint(&workshopBook,&data,0,cursor,1);
            assert(bookCachedReply == bench.reply);
            ++screens;
            if (!dir || confirm) continue;
            auto shot = [&](const char *name, BookCursor which) {
                preview(dir,name,720,408,which,0,&data);
                preview(dir,name,960,544,which,0,&data);
            };
            using namespace workshop_recipes::data;
            if (s == BENCH_READY && card.output == Controller) shot("controller-ready",cursor);
            if (s == BENCH_READY && card.output == Disk16) {
                BenchWord cardReply = bench.reply;
                // Three iron, two glass, three redstone and one diamond
                // also cover Storage Cable, the second row in this group.
                bench.reply = benchResult(range.first,BENCH_LISTED) | (BenchWord(2) << BENCH_SUPPLY) | (BenchWord(1) << (BENCH_SUPPLY+i-range.first));
                shot("disk-list",list);
                shot("disk-linked",guide);
                bench.reply = cardReply;
                shot("disk-exact",move(guide,BOOK_RECIPES));
            }
            if (s == BENCH_READY && card.output == Muffler) shot("muffler",cursor);
            if (s == BENCH_READY && card.output == Osmium) shot("unpack",cursor);
            if ((s == BENCH_READY || s == BENCH_STORAGE) && card.output == Grid) {
                bench.reply = benchResult(range.first,near ? BENCH_LIST_STORAGE : BENCH_LISTED) | (BenchWord(7) << BENCH_SUPPLY);
                shot(near ? "grid-list-storage" : "grid-list",list);
            }
            if (s == BENCH_MISSING && card.output == Grid) shot("grid-missing",cursor);
            if (s == BENCH_MISSING && card.output == Reactor) {
                // Advanced Circuit is the second material, one of two held.
                assert(materials.item[1] == Advanced && materials.count[1] == 2);
                bench.reply ^= benchSupply(&materials,1,2,0) ^ benchSupply(&materials,1,1,0);
                shot("reactor-part",move(cursor,BOOK_DOWN));
            }
            if (s == BENCH_READY && card.output == Grid) {
                // The Grid still consumes a table as a material. Follow
                // its card and return to the exact row the player left.
                auto tableRow = move(move(cursor,BOOK_DOWN),BOOK_DOWN);
                auto child = move(tableRow,BOOK_OPEN);
                int source = recipeIndex(child);
                assert(source >= 0 && data.recipes[source].output == Table);
                assert(move(child,BOOK_BACK) == tableRow);
                auto planks = recipeList(data.recipes+source);
                bench.reply = benchResult(source,BENCH_READY) | benchSupply(&planks,0,4,0);
                shot("grid-table",child);
            }
            if (s == BENCH_READY && card.output == Piston) shot("piston",cursor);
            if (s == BENCH_READY && card.output == Stove) shot("stove",cursor);
            if (s == BENCH_MADE && card.output == Grid) shot("grid-made",cursor);
            if (s == BENCH_STORAGE && card.output == Heat) shot("heat-storage",cursor);
            if (s == BENCH_READY && card.output == Importer) shot("importer-ready",cursor);
            if (s == BENCH_READY && card.output == Cloche) shot("cloche-ready",cursor);
            if (s == BENCH_STORAGE && card.output == Cloche) shot("cloche-storage",cursor);
            if (s == BENCH_MISSING_STORAGE && card.output == Cloche) shot("cloche-missing-storage",cursor);
            if (s == BENCH_MADE_STORAGE && card.output == Cloche) shot("cloche-made-storage",cursor);
            if (s == BENCH_READY && card.output == OvenBricks) shot("oven-ready",cursor);
            if (s == BENCH_READY && card.output == Sink) shot("sink-ready",cursor);
            if (s == BENCH_READY && card.output == GasTank) shot("gas-tank-ready",cursor);
            if (s == BENCH_READY && card.output == Unit) shot("flight-ready",cursor);
        }
    }
    // Triangle on a tip opens its own recipe, or the whole list.
    for (int i = 0; i < workshopBook.tipCount; ++i) {
        RecipeTrail path = {};
        BookCursor from = uint32_t(workshopCount + i) | BOOK_DETAIL;
        BookCursor to = workshopMove(&workshopBook,&data,0,from,BOOK_RECIPES,&path);
        const char *label = workshopTips[i].label;
        const char *made = !strcmp(label,"Build") ? "Stone Wand" : !strcmp(label,"Oven") ? "Compact Coke Oven" : !strcmp(label,"Torch") ? "Big Torch" : !strcmp(label,"Wand") ? "Builder's Wand" : !strcmp(label,"Board") ? "Cutting Board" : !strcmp(label,"Pot") ? "Cooking Pot" : !strcmp(label,"Forge") ? "Tool Forge" : !strcmp(label,"Melting") ? "Smeltery" : !strcmp(label,"Big one") ? "Big Smeltery" : !strcmp(label,"Farm") ? "Mob Farm" : !strcmp(label,"Bag") ? "Backpack" : !strcmp(label,"Travel") ? "Waystone" :
                           !strcmp(label,"Solar") ? "Solar Panel" : !strcmp(label,"Drill") ? "Space Drill" : !strcmp(label,"Rod") ? "Blaze Rod" : !strcmp(label,"Armor") ? "Mars Steel Chestplate" : label;
        bool craftable = made != label || !strcmp(label,"Stove") || !strcmp(label,"Rocket") || !strcmp(label,"Elytra") || !strcmp(label,"Blaze Rod");
        if (recipeBrowsing(to) == craftable) fprintf(stderr,"tip %s\n",label);
        assert(recipeBrowsing(to) != craftable);
        if (craftable && strcmp(data.items[data.recipes[recipeIndex(to)].output].name,made)) fprintf(stderr,"tip %s opens %s\n",label,data.items[data.recipes[recipeIndex(to)].output].name);
        if (craftable) assert(!strcmp(data.items[data.recipes[recipeIndex(to)].output].name,made));
        assert(workshopMove(&workshopBook,&data,0,to,BOOK_BACK,&path) == from);
    }
    assert(data.processCount == 39 && std::count(seen,seen+256,true) == 15);
    printf("PASS  %d linked processing guides, %d material budgets, exact machine links, no crafting on instructions\n",
           int(std::count(seen,seen+256,true)),processChecks);
    printf("PASS  %d process inputs, %d nested batch quotes, source cards and selected rows restored\n",
           inputChecks,nestedChecks);
    puts("PASS  All 71 linked guides return to the selected list row and reopen the exact recipe tier");
    printf("PASS  Quick Craft catalogue, all cards, %d reply states, both button assignments, history and quest links\n",screens);
    printf("PASS  %d partial ingredient counts give the smallest sufficient number of batches\n",partial);
}

static void testRecipes(const char *dir)
{
    static const auto data = workshop_recipes::catalogue(testRecipeIcon);
    assert(recipeReady(&data));
    testGoalHelp();
    static_assert(sizeof recipeGlyphs <= 1024, "Recipe pictograms exceeded one KiB");
    for (int i = 1; i < data.itemCount; ++i) {
        int id = data.items[i].id;
        if (id && id < 512 && id != ZM_BLOCK_PIPEZ) assert(workshopSprite(id));
        assert(bookWidth(data.items[i].name) <= 192);
    }
    bookCache = nullptr;
    RecipeTrail trail = {};
    auto move = [&](BookCursor cursor, BookAction action, WorkshopMarks marks = 0u) {
        return workshopMove(&workshopBook, &data, marks, cursor, action, &trail);
    };
    WorkshopRecipes absent = {};
    assert(!recipeReady(nullptr) && !recipeReady(&absent));
    assert(workshopMove(&workshopBook, nullptr, 0, BOOK_DETAIL, BOOK_RECIPES, &trail) == BOOK_DETAIL);
    assert(workshopMove(&workshopBook, &absent, 0, 0, BOOK_OPEN, &trail) == BOOK_DETAIL);
    bookPaint(&workshopBook, nullptr, 0, 0, 1);
    assert(bookPixels[192][BOOK_RECIPE_X+3] != WB_TEAL);
    bookPaint(&workshopBook, &data, 0, 0, 1);
    assert(bookPixels[192][BOOK_RECIPE_X+3] == WB_TEAL);
    bookPaint(&workshopBook, nullptr, 0, 0, 1);
    assert(bookPixels[192][BOOK_RECIPE_X+3] != WB_TEAL);

    for (page = 0; page < workshopCount; ++page) {
        WorkshopMarks quest = workshopPages[page].marks;
        const WorkshopMarks operations = Q_POWER_STEEL | Q_STORAGE_CRAFT | Q_REMOTE | Q_STEEL | Q_CIRCUIT | Q_DOUBLE | Q_FACTORY | Q_BIO | Q_SUBSTRATE |
            Q_GAS_POWER | Q_CLUMP | Q_SHARD | Q_CRYSTAL | Q_DIG | Q_BURN | Q_CORE | Q_CHARGE | Q_FLIGHT | Q_WIRELESS;
        bool steps = (quest & operations) != 0;
        // A recipe note is also drawn in gold. Only operations get the
        // coloured Triangle and confirm symbols that lead back to steps.
        bool note = (quest & (Q_OVEN | Q_CONTROLLER | Q_SEPARATOR | Q_SINK | Q_GAS_TANK | Q_WATER_TANK | Q_CLOCHE)) != 0;
        assert(!steps || !note);
        for (int guide : {0, int(BOOK_DETAIL)}) for (int circle : {0, int(BOOK_CIRCLE_OK)}) {
            BookCursor start = page | guide | circle;
            bookPaint(&workshopBook, &data, 0, start, 1);
            for (WorkshopMarks needed = quest;; needed &= needed - 1) {
                BookCursor cursor = move(start, BOOK_RECIPES, quest ^ needed);
                int index = recipeIndex(cursor);
                assert(index >= 0 && index < data.recipeCount);
                assert(data.recipes[index].marks & (needed ? needed : quest));
                assert(move(cursor, BOOK_RECIPES) == start && move(cursor, BOOK_BACK) == start);
                assert(move(cursor, BOOK_NEXT) == cursor);
                bookPaint(&workshopBook, &data, 0, cursor, 1);
                assert(bool(data.recipes[index].note) == (note || (quest & Q_STEEL)));   // the bricks have one, the steps go first
                assert(recipeHeadingHas(WB_GOLD) == (steps || note));
                assert(recipeHeadingHas(WB_TEAL) == steps);
                assert(recipeHeadingHas(WB_BLUE) == (steps && !guide && !circle));
                assert(recipeHeadingHas(WB_ROSE) == (steps && !guide && circle));
                if (steps) {
                    // Follow the actual prompt, then verify that browsing an
                    // unrelated grid or a child recipe drops the suggestion.
                    BookCursor back = move(cursor, BOOK_RECIPES);
                    if (!guide) back = move(back, BOOK_OPEN);
                    assert(back == (start | BOOK_DETAIL));
                    bookPaint(&workshopBook, &data, 0, back, 1);
                    // An entire group (all nine factories) can share a guide.
                    BookCursor next = move(cursor, BOOK_R);
                    assert(!(data.recipes[recipeIndex(next)].marks & quest));
                    bookPaint(&workshopBook, &data, 0, next, 1);
                    bool nextNote = data.recipes[recipeIndex(next)].note != nullptr;
                    assert(recipeHeadingHas(WB_GOLD) == nextNote && !recipeHeadingHas(WB_TEAL));
                    auto child = recipeCursor(start, index, 0, 1, recipeIndex(next));
                    bookPaint(&workshopBook, &data, 0, child, 1);
                    assert(recipeHeadingHas(WB_GOLD) == bool(data.recipes[index].note) && !recipeHeadingHas(WB_TEAL));
                }
                if (!needed) break;
            }
        }
    }
    page = 0;
    int index = 0, selections = 0;
    BookCursor cursor = move(BOOK_CIRCLE_OK | BOOK_DETAIL, BOOK_RECIPES);
    for (int group = 0; group < data.categoryCount; ++group) {
        BookCursor first = cursor;
        assert(move(move(first, BOOK_L), BOOK_R) == first);
        assert(bookWidth(data.categories[group]) <= 84);
        do {
            assert(recipeIndex(cursor) == index && index < data.recipeCount);
            auto &card = data.recipes[index];
            assert(card.category == group);
            assert(bookWidth(card.station) <= 192);
            auto list = recipeList(&card);
            assert(list.size && list.size <= 5);
            assert(move(move(cursor, BOOK_LEFT), BOOK_RIGHT) == cursor);
            BookCursor top = cursor;
            for (int row = 0; row < list.size; ++row) {
                ++selections;
                assert(recipeRow(cursor) == row);
                assert(std::count(card.cells, card.cells + 9, list.item[row]) == list.count[row]);
                assert(move(move(cursor, BOOK_UP), BOOK_DOWN) == cursor);
                bookPaint(&workshopBook, &data, 0, cursor, 1);
                int calls = recipeLookups;
                bookPaint(&workshopBook, &data, 0, cursor, 1);
                assert(calls == recipeLookups);
                BookCursor child = move(cursor, BOOK_OPEN);
                if (child & RECIPE_PROCESS) {
                    assert(move(child, BOOK_BACK) == cursor && !recipeCanCraft(child));
                    const auto *p = recipeProcess(&data,list.item[row]);
                    assert(p && data.recipes[recipeIndex(move(child,BOOK_OPEN))].output == p->machine);
                    bookPaint(&workshopBook, &data, 0, child, 1);
                } else if (child != cursor) {
                    assert(data.recipes[recipeIndex(child)].output == list.item[row]);
                    assert(recipeParent(child) == index && recipeDepth(child) == 1);
                    bookPaint(&workshopBook, &data, 0, child, 1);
                    assert(move(child, BOOK_BACK) == cursor);
                    assert(move(child, BOOK_RECIPES) == (BOOK_CIRCLE_OK | BOOK_DETAIL));
                    BookCursor next = move(child, BOOK_OPEN);
                    if (next != child && recipeIndex(next) == index) assert(next == cursor);
                } else assert(*data.items[list.item[row]].hint);
                cursor = move(cursor, BOOK_DOWN);
            }
            assert(cursor == top);
            cursor = move(cursor, BOOK_RIGHT);
            ++index;
        } while (cursor != first);
        cursor = move(cursor, BOOK_R);
    }
    assert(index == data.recipeCount && recipeIndex(cursor) == 0 && recipeLookups > 0);
    testRecipeTrail();
    testRecipeBrowser(dir);
    testCacheTransitions(720, 408, &data);
    testCacheTransitions(960, 544, &data);
    if (dir) {
        // Leave the no-service path above covered. Published previews use
        // the active bench and an empty bag, just like Quick Craft.
        static WorkshopBench example = {};
        static const auto catalogue = workshop_recipes::catalogue(testRecipeIcon,&example);
        auto show = [&](const char *name, BookCursor card) {
            int index = recipeIndex(card);
            example.reply = index < 0 ? 0 : benchResult(index,BENCH_MISSING);
            preview(dir, name, 720, 408, card, 0, &catalogue);
            preview(dir, name, 960, 544, card, 0, &catalogue);
        };
        show("book-map", 0);
        show("book-guide", BOOK_DETAIL);
        show("card-oven", move(0, BOOK_RECIPES));
        show("card-steel", move(1, BOOK_RECIPES));
        show("card-steel-guide", move(1 | BOOK_DETAIL, BOOK_RECIPES));
        show("card-steel-circle", move(1 | BOOK_CIRCLE_OK, BOOK_RECIPES));
        show("steel-guide", 1 | BOOK_DETAIL);
        show("chamber-guide", goalPage(Q_ENRICH) | BOOK_DETAIL);
        show("card-heat", move(move(2, BOOK_RECIPES), BOOK_DOWN));
        show("card-reactor", move(move(move(goalPage(Q_REACTOR) | BOOK_DETAIL, BOOK_RECIPES), BOOK_DOWN), BOOK_DOWN));
        auto unit = move(goalPage(Q_GRAVITY) | BOOK_DETAIL, BOOK_RECIPES);
        for (int i = 0; i < 3; ++i) unit = move(unit, BOOK_DOWN);
        show("card-module", unit);
        auto cube = move(unit, BOOK_OPEN);
        show("card-cube", cube);
        show("card-advanced", move(move(cube, BOOK_DOWN), BOOK_OPEN));
        {
            const BookCursor list = recipeCursor(RECIPE_BROWSE,0,RECIPE_LIST,0,-1), side = list | RECIPE_GROUPS;
            BookCursor last = side, middle = side;
            for (int i = 0; i < 6; ++i) middle = move(middle,BOOK_DOWN);
            last = move(last,BOOK_UP);
            show("groups-first", side); show("groups-middle", middle); show("groups-last", last);
            show("list-last", move(last,BOOK_RIGHT));
            example.creative = 1;
            show("creative-list", list); show("creative-groups", middle);
            example.taken = 5 | 64 << 8 | 1 << 16;
            show("creative-taken", list);
            show("creative-process", move(move(last,BOOK_RIGHT),BOOK_OPEN));
            example.taken = 0;
            show("creative-steps", move(move(last,BOOK_RIGHT),BOOK_OPEN));
            show("creative-find", move(list,BOOK_FIND));
            show("creative-card", move(list,BOOK_OPEN));
            example.creative = 0;
        }
        show("card-pipe", move(move(move(move(0, BOOK_RECIPES), BOOK_R), BOOK_R), BOOK_RIGHT));
    }
    printf("PASS  %d recipes in %d groups, %d ingredient selections, %d quest links, navigation, history, cache\n",
           data.recipeCount, data.categoryCount, selections, workshopCount);
}
