// Walk the index in both directions and open every result of every use.
// Cover the high item bit independently of any current future pack size.
static void testFinder(const char *dir, const WorkshopRecipes &data)
{
    using namespace workshop_recipes::data;
    int names = 0, uses = 0, opens = 0, parts = 0;
    for (int buttons : {0,int(BOOK_CIRCLE_OK)}) {
        RecipeTrail trail = {};
        auto move = [&](BookCursor at, BookAction action) {
            return workshopMove(&workshopBook,&data,0,at,action,&trail);
        };
        auto draw = [&](BookCursor at, const char *name=nullptr) {
            bookPaint(&workshopBook,&data,0,at,1);
            if (!buttons && name && dir) {
                preview(dir,name,720,408,at,0,&data);
                preview(dir,name,960,544,at,0,&data);
            }
        };
        BookCursor start = recipeCursor(buttons | RECIPE_BROWSE,0,RECIPE_LIST,0,-1);
        for (int i=1; i<=255; ++i) for (int j=0; j<=255; ++j) {
            BookCursor at = finderCursor(start,i,j,1);
            assert(recipeFinding(at) && !recipeCanCraft(at) && !(at & RECIPE_PROCESS));
            assert(finderItem(at)==i && finderFilter(at)==j && (at & BOOK_CIRCLE_OK)==unsigned(buttons));
        }
        for (int i=0; i<bookEntryCount(&data); ++i) {
            auto row = recipeCursor(start,i,RECIPE_LIST,0,-1);
            auto az = move(row,BOOK_FIND);
            int item = i < data.recipeCount ? data.recipes[i].output : data.processes[i-data.recipeCount].product;
            assert(recipeFinding(az) && finderItem(az)==item && finderFilter(az)==0);
            assert(move(az,BOOK_BACK)==row && move(az,BOOK_RECIPES)==row);
            auto detail = move(az,BOOK_OPEN);
            assert(recipeCanCraft(detail)==(i<data.recipeCount) && recipeIndex(detail)==i);
            assert(move(detail,BOOK_BACK)==az);
            if (i >= data.recipeCount) continue;
            auto card = move(row,BOOK_OPEN);
            auto list = recipeList(&data.recipes[i]);
            for (int bit=0; bit<list.size; ++bit) {
                auto results = move(card,BOOK_FIND);
                assert(recipeFinding(results) && finderFilter(results)==list.item[bit]);
                assert(move(results,BOOK_BACK)==card && move(results,BOOK_FIND)==card);
                card = move(card,BOOK_DOWN);
                ++parts;
            }
        }
        BookCursor origin = move(start,BOOK_FIND);
        BookCursor az = origin;
        for (int i=1; i<data.itemCount; ++i) {
            int item = finderItem(az);
            FinderPage list = finderPage(&data,az);
            assert(list.selected>=0 && list.items[list.selected]==item && list.count==data.itemCount-1);
            assert(move(move(az,BOOK_DOWN),BOOK_UP)==az && move(move(az,BOOK_UP),BOOK_DOWN)==az);
            for (auto key : {BOOK_LEFT,BOOK_RIGHT}) {
                auto letter = move(az,key);
                int ch = finderLetter(&data,finderItem(letter));
                assert(ch != finderLetter(&data,item));
                assert(finderLetter(&data,finderItem(move(letter,BOOK_UP))) != ch);
            }
            assert(move(az,BOOK_L)!=az && move(az,BOOK_R)!=az);
            draw(az,item==Basic ? "find-circuit" : item==Crusher ? "find-crusher" :
                    item==GasTank ? "find-gas-tank" : item==Sink ? "find-sink" :
                    item==Redstone ? "find-redstone" : item==Hydrogen ? "find-hydrogen" : nullptr);
            auto filtered = move(az,BOOK_NEXT);
            int count = finderUseCount(&data,item);
            if (!data.index->byItem[item]) assert(move(az,BOOK_OPEN)==filtered);
            if (!count) assert(filtered==az);
            for (int n=0; n<count; ++n) {
                int output = finderItem(filtered);
                auto match = finderPage(&data,filtered);
                assert(match.selected==n && match.items[n]==output && match.filter==item && match.count==count);
                assert(move(filtered,BOOK_NEXT)==filtered && move(filtered,BOOK_BACK)==az);
                assert(!recipeCanCraft(filtered));
                draw(filtered, item==Basic && output==Crusher ? "uses-circuit" :
                               item==Redstone && output==Basic ? "uses-redstone" :
                               item==Separator && output==Hydrogen ? "uses-separator" : nullptr);
                auto open = move(filtered,BOOK_OPEN);
                int idx = recipeIndex(open);
                assert(idx+1 == data.index->byItem[output]);
                assert(recipeIndex(move(filtered,BOOK_RECIPES))==idx);
                if (idx < data.recipeCount) {
                    assert(recipeCanCraft(open));
                    auto ingredients = recipeList(data.recipes+idx);
                    assert(ingredients.item[recipeRow(open)]==item);
                } else {
                    auto v = processView(&data,open,nullptr,-1);
                    assert(!recipeCanCraft(open) && v.step && v.step->product==output);
                    if (v.focus) assert(v.step->inputs[v.focus-1].item==item);
                    else assert(v.step->machine==item || v.step->layout.extra==item);
                }
                draw(open,item==Basic && output==Crusher ? "uses-crusher" :
                          item==Redstone && output==Basic ? "uses-infuser" : nullptr);
                assert(move(open,BOOK_BACK)==filtered);
                ++opens;
                filtered = move(filtered,BOOK_DOWN);
                ++uses;
            }
            if (count) assert(finderPage(&data,filtered).selected==0);
            ++names;
            az = move(az,BOOK_DOWN);
        }
        assert(az==origin && move(az,BOOK_BACK)==start);
    }
    if (names!=358 || uses!=880 || parts!=664) std::fprintf(stderr,"names %d uses %d parts %d\n",int(names),int(uses),int(parts));
    assert(names==372 && uses==908 && opens==uses && parts==692);
    printf("PASS  Finder, %d names, %d ingredient shortcuts, %d reverse links and exact returns, both layouts\n",
           names,parts,uses);
}
