// The finder uses the same captured item art as the crafting grid. It
// reads a prebuilt name or reverse index, never a live inventory.
static void finderStart(int x, int y, const char *action)
{
    bookFrame(x,y-1,35,12,WB_STEEL);
    bookText(x+3,y,WB_WHITE,"START");
    bookText(x+40,y,WB_TEAL,action);
}

static void finderSummary(const WorkshopRecipes *data, int item, int entry, int uses, int filter)
{
    bookFill(0,161,WB_W,24,WB_PAPER);
    if (entry < 0) {
        bookParagraph(10,162,337,2,WB_MIST,data->items[item].hint);
        return;
    }
    const WorkshopProcess *p = bookEntryProcess(data,entry);
    char label[52];
    if (p) {
        bookText(10,162,WB_ICE,data->items[p->machine].name);
        if (p->layout.face == FACE_CLOCHE) sceClibSnprintf(label,sizeof label,"%d every 30 sec",p->yield);
        else sceClibSnprintf(label,sizeof label,data->items[item].id ? "%d per run" : "%d mB per split",p->yield);
    } else {
        bookText(10,162,WB_ICE,"Quick Craft");
        sceClibSnprintf(label,sizeof label,"%d per craft",data->recipes[entry].amount);
    }
    bookText(10,173,WB_MIST,label);
    if (!filter) sceClibSnprintf(label,sizeof label,uses == 1 ? "1 use" : "%d uses",uses);
    else if (p && p->machine == filter) sceClibSnprintf(label,sizeof label,"Machine output");
    else if (p && p->layout.extra == filter) sceClibSnprintf(label,sizeof label,
             p->layout.face == FACE_SEPARATOR || p->layout.face == FACE_REACTOR ? "Bucket refill" : "Intermediate");
    else {
        int count = 0, covers = 1;
        if (p) {
            for (int i=0; i<3; ++i) {
                if (p->inputs[i].item != filter) continue;
                count = p->inputs[i].amount;
                covers = p->inputs[i].batches;
            }
        } else {
            for (int i=0; i<9; ++i)
                if (data->recipes[entry].cells[i] == filter) ++count;
        }
        if (!covers) sceClibSnprintf(label,sizeof label,"Keeps %d in slot",count);
        else if (covers > 1) sceClibSnprintf(label,sizeof label,"%d for %d runs",count,covers);
        else sceClibSnprintf(label,sizeof label,data->items[filter].id ? "Uses %d" : "Uses %d mB",count);
    }
    bookText(349-bookWidth(label),162,filter || uses ? WB_GOLD : WB_DIM,label);
    bookSymbol(271,174,WB_TEAL,BG_TRIANGLE);
    bookText(285,173,WB_WHITE,"Show group");
}

static void finderView(const WorkshopRecipes *data, BookCursor cursor)
{
    FinderPage results = finderPage(data,cursor);
    if (results.selected < 0) return;
    int item = finderItem(cursor), entry = data->index->byItem[item]-1;
    int uses = finderUseCount(data,item);
    int circle = cursor & BOOK_CIRCLE_OK;
    char label[24];
    bookFill(0,0,WB_W,WB_H,WB_NAVY);
    bookFill(0,0,WB_W,22,WB_INK);
    bookMark(9,5);
    bookText(32,6,WB_TEAL,results.filter ? "USES" : "FIND");
    bookFill(67,5,1,12,WB_LINE);
    if (results.filter) {
        processIcon(data,results.filter,76,3);
        bookText(97,6,WB_WHITE,workshopItemTitle(&data->items[results.filter]));
    } else {
        const char *took = takenText(label);
        bookText(78,6,took ? takenColor() : bookFree ? WB_GREEN : WB_WHITE,took ? took : bookFree ? "Creative: all free" : "All items by name");
        if (entry < 0 && uses) {
            sceClibSnprintf(label,sizeof label,uses==1 ? "1 use" : "%d uses",uses);
            bookText(213,6,WB_GOLD,label);
        }
    }
    sceClibSnprintf(label,sizeof label,"%d of %d",results.selected+1,results.count);
    bookText(349-bookWidth(label),6,WB_MIST,label);

    // Show only reachable initials in bright ink. Both axes wrap.
    int letter = finderLetter(data,item);
    unsigned initials = 0;
    for (int i=0; i<results.count; ++i) {
        int ch = finderLetter(data,results.items[i]);
        initials |= 1u << (ch == '#' ? 0 : ch-'A'+1);
    }
    bookFill(0,22,WB_W,17,WB_PAPER);
    for (int i=0; i<27; ++i) {
        int ch = i ? 'A'+i-1 : '#';
        int x = 21 + i*12, current = ch == letter;
        if (current) {
            bookFill(x-3,23,11,15,WB_EMERALD);
            bookFill(x-3,37,11,2,WB_TEAL);
        }
        bookGlyph(x,25,current ? WB_WHITE : initials & (1u << i) ? WB_ICE : WB_STEEL,ch);
    }
    int first = results.selected-3;
    if (first+7 > results.count) first = results.count-7;
    if (first < 0) first = 0;
    for (int i=first; i<results.count && i<first+7; ++i) {
        int y = 42 + (i-first)*17, active = i == results.selected, part = results.items[i];
        int idx = data->index->byItem[part]-1;
        int process = idx >= data->recipeCount;
        const char *group = idx < 0 ? "Material" : process ? "Processing" :
                            data->categories[data->recipes[idx].category];
        const char *name = workshopItemTitle(&data->items[part]);
        bookFill(6,y,341,16,active ? WB_LIP : WB_PAPER);
        if (active) bookFill(6,y,2,16,WB_GOLD);
        processIcon(data,part,12,y);
        BOOK_ASSERT(35+bookWidth(name) < 248);
        bookText(35,y+3,active ? WB_WHITE : WB_MIST,name);
        if (process) bookSymbol(251,y+4,WB_GOLD,BG_BOLT);
        bookText(328-bookWidth(group),y+3,active ? WB_ICE : WB_DIM,group);
        if (active) bookGlyph(336,y+3,WB_GOLD,'>');
    }
    if (results.count>7) {
        int h = 118*7/results.count;
        bookFill(351,42,2,118,WB_LINE);
        bookFill(351,42+(118-h)*first/(results.count-7),2,h,WB_TEAL);
    }
    finderSummary(data,item,entry,uses,results.filter);
    bookFill(0,185,WB_W,19,WB_INK);
    bookSymbol(6,191,WB_MIST,BG_HORIZONTAL);
    bookText(18,190,WB_MIST,"Letter");
    bookSymbol(63,191,WB_MIST,BG_VERTICAL);
    bookText(76,190,WB_MIST,"Item");
    bookFrame(110,189,23,12,WB_STEEL);
    bookText(113,190,WB_WHITE,"L/R");
    bookText(136,190,WB_MIST,"Page");
    int open = entry >= 0 || uses;
    bookSymbol(170,191,open ? (circle ? WB_ROSE : WB_BLUE) : WB_STEEL,circle ? BG_CIRCLE : BG_CROSS);
    bookText(183,190,open ? WB_WHITE : WB_STEEL,entry < 0 ? "Uses" : entry < data->recipeCount ? "Recipe" : "Slots");
    if (bookFree && data->items[item].id) {
        bookSymbol(232,191,WB_LILAC,BG_SQUARE);
        bookText(245,190,WB_GREEN,"Take");
    } else if (!results.filter && entry >= 0) {
        bookSymbol(232,191,uses ? WB_LILAC : WB_STEEL,BG_SQUARE);
        bookText(245,190,uses ? WB_WHITE : WB_STEEL,"Uses");
    }
    bookSymbol(300,191,circle ? WB_BLUE : WB_ROSE,circle ? BG_CROSS : BG_CIRCLE);
    bookText(313,190,WB_MIST,"Back");
}
