#include "../src/workshop_recipe_data.h"
#include <cctype>

namespace recipeIndex {
static void text(const char *s, size_t max, bool allowEmpty=false)
{
    if (s && std::strlen(s) > max)
        fprintf(stderr,"Journal text is %zu of %zu glyphs: %s\n",std::strlen(s),max,s);
    assert(s && (allowEmpty || *s) && std::strlen(s) <= max);
    for (; *s; ++s) assert(*s >= 32 && *s <= 126);
}

static void station(Key output, const NativeShape &shape, const char *label)
{
    switch (shape.group) {
        case 'A': assert(!std::strncmp(label,"Armor / ",8)); break;
        case 'T': assert(!std::strncmp(label,"Tools and Weapons / ",20)); break;
        case 'D':
            // From the top, Up cycles through Big Torch, Titanium, then Osmium.
            assert(!std::strcmp(label,output.first == OSMIUM_INGOT ?
                "Decorations / Column 12 / Up 3" : output.second == V_STEEL_BLOCK ? "Decorations / Column 2 / Up 3" : "Decorations / Column 2 / Up 2"));
            break;
        case 'S': {
            // Start on the crafting table, then pass four vanilla variants.
            int down = 4+shape.tableOrder, up = 5+tableShapes-down;
            char expected[33];
            std::snprintf(expected,sizeof expected,"Structures / Table / %s %d",
                          down < up ? "Down" : "Up",std::min(down,up));
            if (std::strcmp(label,expected)) fprintf(stderr,"%d:%d %s should be %s\n",output.first,output.second,label,expected);
            assert(!std::strcmp(label,expected));
            break;
        }
        default: assert(false);
    }
}

// Match the stable quest bit order even when the player browses by category.
// Equipment suggestions select individual missing pieces, including both tools.
static void checkSuggestion(WorkshopMarks marks, Key output)
{
    using progression::machine;
    static const Key targets[] = {
        machine(M_OVEN),machine(M_OVEN),machine(M_GENERATOR),machine(M_INFUSE),machine(M_INFUSE),
        machine(M_ENRICH),machine(M_CRUSH),machine(M_SEPARATOR),machine(M_PRC),machine(M_BUILDER),
        machine(M_PURIFY),machine(M_INJECT),machine(M_CRYSTAL),machine(M_REACTOR),machine(M_BARREL),
        {MEKA_HELM,0},{MEKA_CHEST,0},{MEKA_LEGS,0},{MEKA_BOOTS,0},{MEKA_PICK,0},{MEKA_BLADE,0},
        {ZM_BLOCK_PIPEZ,8},{ZM_BLOCK_PIPEZ,10},machine(M_FACTORY),machine(M_GAS),machine(M_CUBE),
        machine(M_ENRICH),{ORE_ITEM_ID,V_URANIUM},{QUARRY_CARD,0},{GRAVITY_UNIT,0},{GRAVITY_UNIT,0},
        machine(M_ULT_CUBE),
        {ZM_BLOCK_PIPEZ,9},{ZM_BLOCK_PIPEZ,0},{ZM_BLOCK_PIPEZ,11},{ZM_BLOCK_PIPEZ,12},
        {ZM_BLOCK_PIPEZ,13},{1020,0},{1030,0},machine(M_SMELT),
        {SPEED_UPGRADE,0},{ENERGY_UPGRADE,0},{ADVANCED_CIRCUIT,0},{ZM_BLOCK_PIPEZ,0},
        {CONFIGURATOR,0},{ZM_BLOCK_PIPEZ,5},{ZM_BLOCK_PIPEZ,1},{ZM_BLOCK_PIPEZ,6},
        {ZM_BLOCK_PIPEZ,2},{ZM_BLOCK_PIPEZ,3},{ZM_BLOCK_PIPEZ,4},machine(M_BIO),
        machine(M_PRC),machine(M_FLUID_TANK),machine(M_CHEM_TANK),machine(M_DISSOLVE),
        machine(M_WASH),{ORE_ITEM_ID,V_CASING},
        {STEEL_CASING,0},{ORE_ITEM_ID,V_OSMIUM_BLOCK},machine(M_INFUSE),{ZM_BLOCK_PIPEZ,7},machine(M_CLOCHE)
    };
    constexpr int count = sizeof targets / sizeof *targets;
    static_assert((WorkshopMarks(1) << count) - 1 == WORKSHOP_ALL, "discovery flags");
    for (int bit=0; bit<count; ++bit)
        if (marks & (WorkshopMarks(1) << bit)) assert(targets[bit] == output);
}

static void run()
{
    const auto book = workshop_recipes::catalogue();
    auto icon = +[](int,int)->const uint8_t * { return nullptr; };
    const auto withIcons = workshop_recipes::catalogue(icon);
    assert(withIcons.icon == icon && withIcons.items == book.items && withIcons.recipes == book.recipes);
    assert(book.items && book.recipes && book.categories && !book.icon);
    assert(book.itemCount == 187 && book.recipeCount == 120 && book.processCount == 39);
    assert(book.index && book.index == withIcons.index);
    const auto &finder = *book.index;
    assert(finder.byName && finder.byItem && finder.offsets && finder.uses);
    assert(book.categoryCount == 12);
    std::set<std::string> categories, names;
    for (int i=0; i<book.categoryCount; ++i) {
        text(book.categories[i],14);
        assert(categories.insert(book.categories[i]).second);
    }
    auto key = [&](int index) {
        assert(index >= 0 && index < book.itemCount);
        const auto &item = book.items[index];
        return Key(item.id,workshopAux(&item));     // "any piston" is made and paid as the plain one
    };
    assert(key(0) == Key(0,0));
    std::set<Key> items, outputs, used;
    // Build an independent ordering from the display text. Only the four
    // storage disks carry a numeric prefix, with tier encoded by their ID.
    std::map<std::pair<int,std::string>,int> order;
    for (int i=1; i<book.itemCount; ++i) {
        const auto &item = book.items[i];
        text(item.name,32);
        text(item.hint,84,true);
        bool measured = i == workshop_recipes::data::Hydrogen || i == workshop_recipes::data::Oxygen ||
                        i == workshop_recipes::data::Water;
        assert(measured == !item.id && (!measured || (item.aux && !std::strncmp(item.name,"mB ",3))));
        assert(names.insert(item.name).second && items.insert(key(i)).second);
        std::string label = item.name + (measured ? 3 : 0);
        assert(label == workshopItemTitle(&item));
        int tier = 4;
        if (item.id >= 1020 && item.id <= 1023) {
            static const char *disks[] = {"1k Storage Disk","4k Storage Disk","16k Storage Disk","64k Storage Disk"};
            tier = item.id - 1020;
            assert(label == disks[tier]);
        }
        for (char &c : label) c = char(std::tolower((unsigned char)c));
        assert(order.emplace(std::make_pair(tier,label),i).second);
    }
    int row = 0;
    for (const auto &entry : order) {
        assert(finder.byName[row] == entry.second);
        ++row;
    }
    assert(row == book.itemCount-1);

    // Follow the tables forward to derive every reverse link. A repeated
    // ingredient in one grid still leads to just one result in the finder.
    std::vector<int> card(book.itemCount);
    std::map<int,std::set<int>> links;
    int cells = 0, extras = 0;
    int section = -1, compared = 0, shapeless = 0, vanilla = 0;
    WorkshopMarks suggestions = 0;
    int diskTiers = 0;
    // The first matching card is the shortcut from the guide. These
    // additional recipes link back to it without taking over that shortcut.
    std::map<Key,WorkshopMarks> related;
    for (int i=1; i<4; ++i) related[{1020+i,0}] = Q_DISK;
    for (int i=1; i<NUM_FACTORIES; ++i) related[progression::machine(M_FACTORY+i)] = Q_FACTORY;
    related[progression::machine(M_ADV_CUBE)] = Q_CHARGE;
    related[progression::machine(M_ELITE_CUBE)] = Q_CHARGE;
    related[{OSMIUM_INGOT,0}] = related[{ORE_ITEM_ID,V_STEEL_BLOCK}] = Q_OSMIUM_BLOCK;
    related[{MUFFLING_UPGRADE,0}] = Q_POWER_STEEL;
    for (int i=0; i<book.recipeCount; ++i) {
        const auto &r = book.recipes[i];
        Key out = key(r.output);
        assert(r.output && out.first && outputs.insert(out).second && r.amount && r.amount <= 64);
        card[r.output] = i+1;
        assert(r.category == section || r.category == section+1);
        section = r.category;
        assert(section < book.categoryCount && r.shapeless <= 1);
        text(r.station,32);
        if (r.note) text(r.note,40);
        // Every quest bit is taken, so the Waystone, Backpack, Wand and Mob Farm cards have no quest page.
        const bool unmarked = out == Key(ZM_BLOCK_PIPEZ,waystone::DATA) || out == Key(1016,0) || out == Key(1017,0) || out == Key(1018,0) ||
                              out == Key(WORKSHOP_ITEM_ID,V_SOLAR) || (out.first == WORKSHOP_ITEM_ID && out.second >= V_SOLAR2) || out == Key(WORKSHOP_ITEM_ID,V_STAR) || out == Key(WORKSHOP_ITEM_ID,V_DRILL) || out == progression::machine(M_FARM) || out == Key(MOB_CARD,0) || r.category == workshop_recipes::data::Kitchen || r.category == workshop_recipes::data::Space;
        assert((r.category == workshop_recipes::data::Vanilla || unmarked) == !r.marks);
        if (r.marks == Q_DISK) {
            // Four tiers share one discovery. Its first suggestion is 1k.
            assert(out == Key(1020 + diskTiers++, 0));
        }
        if (related.count(out)) {
            assert(related.at(out) == r.marks && (suggestions & r.marks) == r.marks);
            related.erase(out);
        } else {
            assert(!(suggestions & r.marks));
            if (!unmarked) checkSuggestion(r.marks,out);
            suggestions |= r.marks;
        }
        std::map<Key,int> bill;
        for (int cell : r.cells) {
            if (!cell) continue;
            assert(key(cell).first); // A gas or water measure is never a stack.
            links[cell].insert(r.output);
            ++cells;
            ++bill[key(cell)];
            used.insert(key(cell));
        }
        assert(!bill.empty() && bill.size() <= 5);
        shapeless += r.shapeless;
        if (r.category == workshop_recipes::data::Vanilla) {
            // Independent grid patterns. Letters stand for distinct item IDs.
            struct Pattern { int output, count; const char *grid; };
            static const Pattern parts[] = {
                {58,1,"pp.pp...."}, {280,4,"p..p....."}, {61,1,"cccc.cccc"}, {54,1,"pppp.pppp"},
                {325,1,"i.i.i...."}, {33,1,"pppciccrc"}, {154,1,"i.iihi.i."}, {158,1,"cccc.ccrc"},
                {278,1,"ddd.s..s."}, {276,1,"d..d..s.."}, {310,1,"dddd.d..."}, {311,1,"d.ddddddd"}, {312,1,"dddd.dd.d"}, {313,1,"d.dd.d..."}
            };
            static const int ids[] = {0,5,4,265,331,54,264,280};
            const char *symbols = ".pcirhds";
            assert(vanilla < int(sizeof parts / sizeof *parts));
            const auto &p = parts[vanilla++];
            assert(!r.shapeless && !r.marks && r.amount == p.count && out == Key(p.output,0));
            for (int j=0; j<9; ++j) {
                const char *cell = std::strchr(symbols,p.grid[j]);
                assert(cell && key(r.cells[j]) == Key(ids[cell-symbols],0));
            }
            continue;
        }
        if (!nativeShapes.count(out)) {
            assert(r.category == workshop_recipes::data::Kitchen || r.category == workshop_recipes::data::Space || out.first == ZM_BLOCK_PIPEZ || (out.first>=1020 && out.first<=1023) || out.first==1030 || out == Key(WORKSHOP_ITEM_ID,V_STAR) || out == Key(WORKSHOP_ITEM_ID,V_SOLAR4) || out == Key(WORKSHOP_ITEM_ID,V_DRILL));   // Beyond adds the star panel
            continue;
        }
        const auto &shape = nativeShapes.at(out);
        assert(!r.shapeless && r.amount == shape.quantity && bill == recipeCost.at(out));
        for (int j=0; j<9; ++j) {
            Key expected = key(r.cells[j]);
            if (expected.first == PISTON) expected.second = -1;
            assert(expected == shape.cells[j]);
        }
        station(out,shape,r.station);
        ++compared;
    }
    // Nine steel out of a block has no card of ours: steel already has the one of its machine. The list imports it from the game.
    assert(compared == 63 && nativeShapes.size() == 64 && tableShapes == 43 && shapeless == 3 && vanilla == 14);
    // Armour of the new metals has the shapes of the diamond pieces and its number says which piece it is.
    int plates = 0;
    using namespace workshop_recipes::data;
    static const Item LIKE[] = {DHelmet,DBody,DLegs,DBoots}, OURS[][4] = {{TiHelmet,TiBody,TiLegs,TiBoots},{MarsHelmet,MarsBody,MarsLegs,MarsBoots}};
    for (int m = 0; m < 2; ++m) for (int p = 0; p < 4; ++p) for (const auto &mine : workshop_recipes::data::recipes) if (mine.output == OURS[m][p])
        for (const auto &theirs : workshop_recipes::data::recipes) if (theirs.output == LIKE[p]) {
            for (int j = 0; j < 9; ++j) assert(mine.cells[j] == (theirs.cells[j] ? (m ? MarsSteel : Titanium) : Blank));
            assert(workshop_recipes::data::items[mine.output].id == 1447 + 16 * m + p);
            ++plates;
        }
    assert(plates == 8);
    assert(section+1 == book.categoryCount && suggestions == WORKSHOP_ALL && diskTiers == 4);
    assert(related.empty());
    puts("PASS  All 71 machine recipes link to a guide, 16 cards of Kitchen and Beyond belong to pages without a goal");
    int supplies = 0;
    std::set<Key> processes;
    auto title = [&](int index) {
        const auto &item = book.items[book.processes[index].product];
        return item.name + (item.id ? 0 : 3); // "mB " is a unit, not the gas name.
    };
    for (int i = 0; i < book.processCount; ++i) {
        const auto &p = book.processes[i];
        assert(processes.insert(key(p.product)).second);
        bool gas = p.product == workshop_recipes::data::Hydrogen || p.product == workshop_recipes::data::Oxygen;
        assert(gas == !key(p.product).first && gas == (p.layout.face == FACE_SEPARATOR));
        if (gas) {
            assert(p.layout.returnItem == workshop_recipes::data::Bucket);
            assert(p.layout.extra == workshop_recipes::data::WaterBucket);
            assert(p.machine == workshop_recipes::data::Separator);
        } else assert(!p.layout.returnItem);
        assert(!outputs.count(key(p.product)) && outputs.count(key(p.machine)));
        card[p.product] = book.recipeCount+i+1;
        links[p.machine].insert(p.product);
        if (i) assert(strcmp(title(i-1),title(i))<0);
        if (p.layout.extra) {
            assert(p.layout.extra < book.itemCount && key(p.layout.extra).first);
            used.insert(key(p.layout.extra));
            // Include an intermediate or refill, never a returned bucket.
            links[p.layout.extra].insert(p.product);
            ++extras;
        }
        bool empty = false;
        for (const auto &s : p.inputs) {
            if (!s.item) { empty = true; continue; }
            assert(!empty && s.amount);
            const bool retained = s.item == workshop_recipes::data::WheatSeeds;
            assert(retained == (s.batches == 0));
            if (retained) assert(p.layout.face == FACE_CLOCHE && processCost(&s,9999) == 1);
            used.insert(key(s.item));
            links[s.item].insert(p.product);
            int source = book.items[s.item].source;
            if (source) assert(outputs.count(key(source)));
            ++supplies;
        }
    }
    assert(supplies == 64 && processes.size() == 39);
    if (cells != 824 || links.size() != 111) std::fprintf(stderr,"cells %d links %d\n",cells,int(links.size()));
    assert(cells == 824 && extras == 5 && links.size() == 111);
    assert(!finder.byItem[0] && !finder.offsets[0]);
    int products = 0, total = 0;
    for (int item=1; item<book.itemCount; ++item) {
        assert(finder.byItem[item] == card[item]);
        products += card[item] != 0;
        assert(finder.offsets[item] == total);
        if (!links.count(item)) continue;
        const auto &expected = links.at(item);
        assert(finder.offsets[item+1] == total+expected.size());
        for (const auto &entry : order) {
            int output = entry.second;
            if (!expected.count(output)) continue;
            assert(finder.uses[total] == output);
            ++total;
        }
    }
    if (products != 159 || total != 454) std::fprintf(stderr,"products %d uses %d\n",int(products),int(total));
    assert(products == 159 && total == 454 && finder.offsets[book.itemCount] == total);
    printf("PASS  finder, %d sorted names, %d products, %d gathered materials, %d distinct links including %d refills and intermediates\n",
           row,products,row-products,total,extras);
    for (int id = FIRST_ITEM; id < ITEMS_END; ++id)
        assert(items.count(Key(id,0)) && (outputs.count(Key(id,0)) || processes.count(Key(id,0))));
    puts("PASS  All 52 Mekanism items have recipes or processing pages, 64 inputs and no gas or fluid in table slots");
    for (int i=1; i<book.itemCount; ++i) {
        bool crafted = outputs.count(key(i));
        assert(crafted || used.count(key(i)) || processes.count(key(i)));
        // The osmium block and ingot recipes form a cycle. Tell new players
        // how to get their first ingot without needing an existing block.
        if (!crafted || key(i) == Key(OSMIUM_INGOT,0))
            assert(std::strlen(book.items[i].hint) >= 12);
    }
    printf("PASS  recipe index, %d items, %d categories, %d quest bits, 63 native and 14 vanilla grids and quantities\n",
           book.itemCount-1,book.categoryCount,__builtin_popcountll(suggestions));
}
} // namespace recipeIndex
