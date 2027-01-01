// Recipes of the game for the tests: a few written by hand, or everything from
// a dump of the Vita ("dev catalogue"), which stays out of the repository.
static Book game;
static std::map<std::pair<int,int>,std::string> names;
static std::vector<std::string> things;        // the Creative menu, in its order
static int nameOf(int id, int aux, char *to, int cap)
{
    auto it = names.find({id,aux});
    if (it == names.end()) it = names.find({id,0});
    std::string s = it == names.end() ? "Item " + std::to_string(id) : it->second;
    std::vector<uint16_t> wide(s.begin(),s.end());
    return plainName(to,cap,wide.data(),int(wide.size()));
}
static Source make(int group, bool loose, int id, int aux, int count, std::vector<uint32_t> cells)
{
    Source s = {group,loose,id,aux,count,{0}};
    for (size_t i = 0; i < cells.size(); ++i) s.cells[i] = cells[i];
    return s;
}
enum : uint32_t { ANY = 255u << 24 };

static std::vector<Source> handmade()
{
    names = {{{5,0},"Oak Wood Planks"},{{5,1},"Spruce Wood Planks"},{{45,0},"Bricks"},{{265,0},"Iron Ingot"},{{452,0},"Iron Nugget"},{{42,0},"Block of Iron"},
             {{354,0},"Cake"},{{335,0},"Milk"},{{353,0},"Sugar"},{{344,0},"Egg"},{{296,0},"Wheat"},{{44,3},"Cobblestone Slab"}};
    const uint32_t P = 5|ANY, I = 265, N = 452;
    std::vector<Source> v = {
        make(0,false,5,0,4,{17|ANY}), make(0,false,5,1,4,{17|1u<<24}),
        make(6,false,42,0,1,{I,I,I,I,I,I,I,I,I}), make(6,false,I,0,9,{42}), make(6,false,I,0,1,{N,N,N,N,N,N,N,N,N}), make(6,false,N,0,9,{I}),
        make(2,false,354,0,1,{335,335,335,353,344,353,296,296,296}),
        make(0,false,58,0,1,{P,P,0,P,P}),                    // ours already
        make(0,false,33,0,1,{P,P,P,4,I,4,4,331,4}),          // ours too, with any facing
        make(0,false,44,3,6,{4,4,4}), make(0,false,44,3,6,{4,4,4}), // the same twice
        make(1,true,999,0,1,{1,2,3,4,265,264,331,280,266}), // all nine ingredients
        make(9,true,998,0,1,{1}),                            // no such group
    };
    return v;
}
static std::vector<Source> dump(const char *path)
{
    std::vector<Source> v;
    FILE *f = path ? fopen(path,"rb") : nullptr;
    if (!f) return v;
    static char line[2048];
    names.clear();
    things.clear();
    Source s = {};
    bool plain = false;
    while (fgets(line,sizeof line,f)) {
        int vec, n, group, kinds, big, id, aux, count, tag;
        unsigned vt;
        if (line[0] == 'R' && sscanf(line,"R %d %d vt %x group %d kinds %d big %d",&vec,&n,&vt,&group,&kinds,&big) == 6) {
            s = Source();
            s.group = group;
            s.shapeless = vt == 0x81D4F8BC;
            plain = !vec && (s.shapeless || vt == 0x81D4F880);
            const char *grid = strstr(line,"grid") + 4;
            for (auto &c : s.cells) c = strtoul(grid,const_cast<char **>(&grid),16);
        } else if ((line[0] == 'O' || line[0] == 'C') && sscanf(line+1," %d %d %d %d",&id,&aux,&count,&tag) == 4) {
            const char *a = strchr(line,'['), *b = strstr(line,"] shape");
            if (a && b && !tag) names[{id,aux}] = std::string(a+1,b);
            if (a && b && line[0] == 'C') things.push_back(std::string(a+1,b));
            if (line[0] == 'O' && plain && !tag) { s.id = id; s.aux = aux; s.count = count; v.push_back(s); }
            if (line[0] == 'O') plain = false;
        }
    }
    fclose(f);
    return v;
}

static const WorkshopRecipes &load(const std::vector<Source> &all)
{
    game.start(workshop_recipes::catalogue());
    for (const auto &s : all) game.add(s,nameOf);
    return game.finish();
}
