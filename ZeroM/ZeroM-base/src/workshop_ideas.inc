// Illustrated shortcuts. Painted into the journal's existing indexed page.
// Each landscape is just 108 x 52 pixels and the actual item is the hero.
static int ideaInk(uint32_t rgb)
{
    return bookInk(0xff000000u | ((rgb & 255) << 16) | (rgb & 0xff00) | (rgb >> 16));
}

static void ideaTree(int x, int y, int leaf, int light)
{
    bookFill(x+4,y+6,3,11,WB_BROWN);
    bookFill(x,y+3,12,8,leaf);
    bookFill(x+2,y,8,5,leaf);
    bookFill(x+2,y,8,2,light);
    bookFill(x,y+3,4,3,light);
}

static void ideaScene(int x, int y, int i, const uint8_t *icon)
{
    enum { W = 108, H = 52 };
    int space = i >= IDEA_SPACE && i < IDEA_FLIGHT, flying = i >= IDEA_FLIGHT;
    int night = space || i == 5 || i == 6 || i == 14;
    int warm = i == 1 || i == 3 || i == 8 || i == 11 || i == 13;
    int top = ideaInk(night ? 0x182444 : warm ? 0xb86464 : 0x267fa0);
    int sky = ideaInk(night ? 0x394780 : warm ? 0xf29959 : 0x55b7c8);
    int low = ideaInk(night ? 0x7365a2 : warm ? 0xffce73 : 0xa2e1cd);
    int far = ideaInk(night ? 0x39385a : warm ? 0xb66553 : 0x488ba2);
    int near = ideaInk(night ? 0x252745 : warm ? 0x743c47 : 0x255e71);
    bookFill(x,y,W,11,top);
    bookFill(x,y+11,W,12,sky);
    bookFill(x,y+23,W,12,low);
    bookFill(x,y+35,W,H-35,near);
    if (night) {
        static const uint8_t stars[][2] = {{7,10},{32,16},{17,6},{67,8},{94,5},{74,20},{22,23},{84,13},{28,4},{102,18}};
        for (unsigned j = 0; j < sizeof stars / sizeof *stars; ++j)
            bookFill(x+stars[j][0],y+stars[j][1],j%4 ? 1 : 2,j%4 ? 1 : 2,j%2 ? WB_ICE : WB_WHITE);
        int moon = space ? WB_BLUE : WB_WHITE;
        bookFill(x+13,y+10,10,10,moon);
        if (space) {
            bookFill(x+13,y+11,4,4,WB_TEAL);
            bookFill(x+19,y+15,4,3,WB_GREEN);
            bookFill(x+15,y+18,3,2,WB_TEAL);
        } else bookFill(x+16,y+10,7,7,sky);
    } else {
        bookFill(x+83,y+10,11,11,WB_GOLD);
        bookFill(x+85,y+12,7,7,WB_WHITE);
        bookFill(x+7,y+13,24,3,WB_ICE);
        bookFill(x+12,y+10,11,4,WB_WHITE);
        bookFill(x+74,y+18,15,2,WB_WHITE);
    }
    static const uint8_t ridges[] = {7,10,13,9,5,4,4,6,10,7,4,6,8,4,5,8,13,17,11,9,6,5,8,11,9,4,4};
    for (int j=0; j<27; ++j) {
        int h = ridges[(j + i*5) % 27];
        bookFill(x+j*4,y+36-h,4,h,far);
        int hill = ridges[(26-j + i*2) % 27] / 2;
        bookFill(x+j*4,y+39-hill,4,hill,near);
    }
    int dirt = ideaInk(space ? i == 11 ? 0x893f36 : 0x51566d : 0x513833);
    int grass = space ? i == 11 ? WB_ORANGE : WB_MIST : ideaInk(0x84b548);
    bookFill(x,y+40,W,12,dirt);
    bookFill(x,y+40,W,3,grass);
    bookFill(x,y+43,W,2,space ? near : ideaInk(0x5c7738));
    if (space) {
        bookFill(x+67,y+37,41,3,grass);
        bookFill(x+76,y+33,25,4,grass);
        bookFill(x+86,y+35,7,2,dirt);
        bookFill(x+6,y+38,12,2,grass);
        bookFill(x+22,y+45,12,2,near);
        if (i == 11) {       // blue beacon on Mars
            bookFill(x+88,y+2,3,31,WB_BLUE);
            bookFill(x+89,y+2,1,31,WB_ICE);
            bookFill(x+83,y+28,13,5,WB_INK);
            bookFill(x+85,y+27,9,1,WB_ICE);
        }
    } else if (flying) {
        bookFill(x,y+30,29,4,WB_ICE);
        bookFill(x+6,y+27,14,4,WB_WHITE);
        bookFill(x+76,y+26,32,3,WB_ICE);
        bookFill(x+86,y+24,12,3,WB_WHITE);
        for (int b=0;b<3;++b) {
            int home = x+76+b*9;
            bookFill(home,y+35,7,5,WB_BROWN);
            bookFill(home-1,y+33,9,2,WB_ROSE);
            bookFill(home+2,y+36,2,2,WB_GOLD);
        }
    } else if (i == 1 || i == 3 || i == 6 || i == 8) {
        for (int b=0;b<2;++b) {
            int pipe = x+10+10*b, p = y+20+b*5;
            bookFill(pipe,p,6,20-5*b,near);
            bookFill(pipe-1,p,8,2,WB_LIP);
            bookFill(pipe+1,p-5,4,3,WB_MIST);
            bookFill(pipe+4,p-10,6,3,WB_MIST);
        }
        bookFill(x+5,y+31,27,9,WB_PAPER);
        for (int j=0;j<4;++j) bookFill(x+8+j*6,y+34,3,3,WB_AMBER);
        bookFill(x+77,y+33,31,7,WB_LINE);
        bookFill(x+88,y+28,20,5,WB_LINE);
        bookFill(x+96,y+23,12,5,WB_LINE);
        bookFill(x+82,y+36,5,3,WB_ORANGE);
    } else {
        int leaf = ideaInk(0x276450), light = ideaInk(0x57a052);
        ideaTree(x+7,y+23,leaf,light);
        ideaTree(x+91,y+23,leaf,light);
        if (i == 2 || i == 7) {
            for (int j=0; j<5; ++j) {
                int crop = x+66+j*5;
                bookFill(crop,y+34,2,6,WB_EMERALD);
                bookFill(crop-1,y+32+j%2,4,4,j%2 ? WB_ORANGE : WB_GOLD);
            }
        } else if (i == 0) {
            for (int k=0; k<3; ++k) for (int j=0; j<=k; ++j) {
                int brick = x+72+j*8, row = y+16+k*8;
                bookFill(brick,row,8,8,WB_LINE);
                bookFill(brick,row,7,7,WB_DIM);
                bookFill(brick,row,7,1,WB_MIST);
            }
        } else ideaTree(x+18,y+23,leaf,light);
    }
    bookFill(x+36,y+41,36,2,near);
    // One-pixel outline keeps a pale item legible against a bright sky.
    if (icon) {
        for (int p=0; p<256; ++p) if (icon[4*p+3] >= 128)
            bookFill(x+37+p%16*2,y+7+p/16*2,4,4,WB_INK);
        bookIcon(x+38,y+8,2,icon);
    } else bookSymbol(x+50,y+20,WB_GOLD,BG_STAR);
}

static void bookIdeas(const WorkshopBook *book, const WorkshopRecipes *data, WorkshopMarks marks, BookCursor cursor)
{
    int which = ideaAt(cursor), theme = which / IDEAS_ACROSS;
    int circle = cursor & BOOK_CIRCLE_OK;
    bookFill(0,0,WB_W,WB_H,WB_NAVY);
    bookFill(0,0,WB_W,23,WB_INK);
    bookFill(0,22,WB_W,1,WB_LINE);
    bookSymbol(9,7,WB_GOLD,BG_STAR);
    bookText(24,6,WB_WHITE,"IDEAS");
    bookCenter(WB_W/2,6,WB_ICE,ideaThemes[theme]);
    bookFrame(270,5,12,13,WB_STEEL);
    bookText(273,6,WB_WHITE,"L");
    for (int j=0; j<IDEA_THEMES; ++j) {
        bookFill(288+9*j,9,7,4,j == theme ? WB_TEAL : WB_LINE);
        if (j == theme) bookFill(288+9*j,8,7,1,WB_ICE);
    }
    bookFrame(337,5,12,13,WB_STEEL);
    bookText(340,6,WB_WHITE,"R");

    for (int j=0; j<IDEAS_ACROSS; ++j) {
        int i = theme*IDEAS_ACROSS+j, x = 8+116*j, active = i == which;
        const WorkshopIdea *idea = &workshopIdeas[i];
        int page = ideaPage(book,i);
        const WorkshopQuest *q = page >= 0 ? bookAt(book,page) : NULL;
        int y = active ? 27 : 30;
        bookFill(x,y+3,112,87,WB_INK);
        bookFill(x,y,112,87,active ? WB_LIP : WB_PAPER);
        bookFrame(x,y,112,87,active ? WB_GOLD : WB_LINE);
        ideaScene(x+2,y+2,i,q ? bookQuestIcon(book,q) : NULL);
        if (q && bookDone(q,marks)) {
            bookFill(x+96,y+4,12,12,WB_INK);
            bookSymbol(x+98,y+6,WB_GREEN,BG_CHECK);
        }
        BOOK_ASSERT(bookWidth(idea->title) <= 108 && bookWidth(idea->reward) <= 108);
        bookCenter(x+56,y+57,active ? WB_GOLD : WB_WHITE,idea->title);
        bookCenter(x+56,y+71,active ? WB_WHITE : WB_MIST,idea->reward);
        if (active) {
            for (int d=0; d<5; ++d) bookFill(x+51+d,y+87+d,10-2*d,1,WB_GOLD);
        }
    }
    bookFill(8,124,344,32,WB_PAPER);
    bookFill(8,124,2,32,WB_TEAL);
    bookParagraph(16,129,332,2,WB_WHITE,workshopIdeas[which].action);

    const WorkshopQuest *next = &book->quests[bookNext(book,marks,-1)];
    const char *label = bookDone(next,marks) ? "All complete" : next->project ? "Next project" : "Next goal";
    bookSymbol(12,166,WB_LILAC,BG_SQUARE);
    bookText(26,165,WB_MIST,label);
    bookText(36+bookWidth(label),165,WB_ICE,next->title);
    bookFill(0,185,WB_W,19,WB_INK);
    bookFill(0,185,WB_W,1,WB_LINE);
    bookSymbol(8,191,WB_MIST,BG_DPAD);
    bookText(21,190,WB_MIST,"Pick");
    bookSymbol(57,191,circle ? WB_ROSE : WB_BLUE,circle ? BG_CIRCLE : BG_CROSS);
    bookText(70,190,WB_WHITE,"Guide");
    int index = ideaRecipe(data,marks,which);
    if (index >= 0) {
        const char *name = data->items[data->recipes[index].output].name;
        bookSymbol(112,191,WB_TEAL,BG_TRIANGLE);
        bookText(125,190,WB_MIST,"Recipe");
        if (which == IDEA_FLIGHT+1) name = "Flight unit";
        if (bookWidth(name) <= 134) bookText(169,190,WB_WHITE,name);
    }
    bookSymbol(309,191,circle ? WB_BLUE : WB_ROSE,circle ? BG_CROSS : BG_CIRCLE);
    bookText(321,190,WB_MIST,cursor & IDEA_DIRECT ? "Close" : "Back");
}
