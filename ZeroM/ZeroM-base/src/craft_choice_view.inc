#include "craft_choice.h"
// The choice shares the journal's indexed scratch page and the native
// crafting-table texture. There is no inventory request while choosing.
// The journal's mark at twice its size, as large as the other two.
static void journalStamp(int x, int y)
{
    bookFill(x,y+4,34,20,WB_EMERALD);
    for (int i = 0; i < 2; ++i) {
        int page = x + 2 + i*16;
        bookFill(page,y,14,20,WB_WHITE);
        bookFill(page+2,y+4,10,2,WB_STEEL);
        bookFill(page+2,y+8,10,2,WB_STEEL);
        bookFill(page+2,y+12,6,2,WB_STEEL);
    }
    bookFill(x+24,y+14,4,12,WB_AMBER);
}

static void craftButton(int x, int choice, int selected)
{
    const int w = 72, y = 21, h = 52, cx = x + w/2;
    static const char *const names[] = {"Vanilla","Crafting","Journal","Items"};
    int border = selected ? WB_GOLD : WB_LINE;
    bookFill(x, y+2, w, h, WB_INK);
    bookFill(x, y, w, h, selected ? WB_LIP : WB_PAPER);
    bookFrame(x, y, w, h, border);
    bookFill(x+2, y+1, w-4, 1, selected ? WB_AMBER : WB_STEEL);
    if (choice == CRAFT_JOURNAL) journalStamp(cx-17,y+7);
    else if (choice == CRAFT_QUICK) {
        // A three-by-three grid, with the same bolt as the machine links.
        for (int i=0; i<9; ++i) {
            int left = cx - 14 + i%3 * 10, top = y + 6 + i/3 * 10;
            bookFill(left,top,8,8,WB_INK);
            if (i == 4) bookSymbol(left,top,WB_GOLD,BG_BOLT);
            else {
                bookFill(left+1,top+1,6,6,WB_EMERALD);
                bookFill(left+1,top+1,6,1,WB_ICE);
                bookFill(left+1,top+2,6,4,WB_TEAL);
            }
        }
    } else if (choice == CRAFT_ITEMS) {
        // Four things out of the list: a block, a tool, a gem and food.
        static const uint16_t some[] = {5,278,264,297};
        for (int i = 0; i < 4; ++i) recipeStamp(cx-17 + i%2*18,y+2 + i/2*17,some[i]);
    } else recipeStampScaled(cx-16,y+4,58,2);
    bookCenter(cx,y+37,selected ? WB_GOLD : WB_WHITE,names[choice-CRAFT_VANILLA]);
    if (selected) {
        bookFill(cx-5,y+h,10,1,WB_GOLD);
        bookFill(cx-3,y+h+1,6,1,WB_GOLD);
        bookFill(cx-1,y+h+2,2,1,WB_GOLD);
    }
}

// Beside the pause menu: the journal on the left, the ZeroM menu on the right,
// each with the D-pad key that opens it.
static int renderPauseSide(int right, uint32_t *base, int pitch, int width, int height)
{
    enum { W = 72, H = 60, MENU_LEFT = 113 };      // the game's buttons start here, in halves of 720
    int large = width >= 960 && height >= 544;
    int w = large ? W*8/3 : W*2, h = large ? H*8/3 : H*2, room = large ? MENU_LEFT*8/3 : MENU_LEFT*2;
    if (!base || pitch < width || width < 720 || height < h) return 0;
    bookCache = NULL;
    bookPanelKey = 0;
    bookNoticeCache = NULL;
    bookHudValue = -1;
    bookResetColors();
    bookFill(0,0,W,H,WB_PAPER);
    bookFrame(0,0,W,H,WB_LINE);
    bookFill(2,1,W-4,1,WB_TEAL);
    if (!right) journalStamp(19,8);
    else for (int i = 0; i < 3; ++i) {             // three switches, two of them on
        const int y = 9 + i*10, on = i != 1;
        bookFill(21,y,14,8,on ? WB_EMERALD : WB_STEEL);
        bookFill(on ? 28 : 22,y+1,6,6,WB_WHITE);
        bookFill(38,y+3,13,2,WB_MIST);
    }
    for (int i = 0; i < 5; ++i)                    // the arrow, on the outer side
        bookFill(right ? W-10+i : 9-i,16+i,1,11-2*i,WB_GOLD);
    bookCenter(W/2,H-14,WB_WHITE,right ? "ZeroM menu" : "Journal");
    int x = (room - w)/2;
    bookBlit(base + ((height-h)/2)*pitch + (right ? width-x-w : x),pitch,W,H,large);
    return 1;
}

static int renderCraftChoice(int choice, int free, int circle, int ready, const char *last,
                             uint32_t *base, int pitch, int width, int height)
{
    enum { W = 240, H = 114 };
    int large = width >= 960 && height >= 544;
    int w = large ? W*8/3 : W*2, h = large ? H*8/3 : H*2;
    if (!base || pitch < width || width < w || height < h) return 0;
    bookCache = NULL;
    bookPanelKey = 0;
    bookNoticeCache = NULL;
    bookHudValue = -1;
    bookResetColors();
    bookFill(0,0,W,H,WB_NAVY);
    bookFill(1,1,W-2,16,WB_INK);
    bookFrame(0,0,W,H,WB_LINE);
    bookFill(2,0,W-4,1,WB_TEAL);
    bookCenter(W/2,4,WB_ICE,"WORKSHOP");
    bookFill(10,9,76,1,WB_LINE);
    bookFill(W-86,9,76,1,WB_LINE);
    for (int i = 0; i < 3; ++i) craftButton(6 + 78*i,craftChoiceAt(i,free),craftChoiceAt(i,free) == choice);
    if (choice == CRAFT_QUICK && last && *last) {
        int n = bookWidth(last);
        int x = (W - 44 - (n > 180 ? 180 : n))/2;
        bookText(x,80,ready ? WB_GREEN : WB_TEAL,ready ? "Ready" : "Resume");
        panelText(x+44,80,180,WB_WHITE,last);
    } else bookCenter(W/2,80,WB_MIST,choice == CRAFT_QUICK ? "Bag and storage within 8 blocks" :
                      choice == CRAFT_JOURNAL ? "Goals, guides and tips" :
                      choice == CRAFT_ITEMS ? "Take anything, for free" : "For banners, fireworks, dyes and repairs");
    bookFill(1,94,W-2,1,WB_LINE);
    bookFill(1,95,W-2,H-96,WB_INK);
    bookSymbol(8,100,WB_MIST,BG_HORIZONTAL);
    bookText(20,99,WB_MIST,"Choose");
    bookSymbol(66,100,circle ? WB_ROSE : WB_BLUE,circle ? BG_CIRCLE : BG_CROSS);
    bookText(77,99,WB_DIM,"/");
    bookSymbol(85,100,WB_LILAC,BG_SQUARE);
    bookText(97,99,WB_WHITE,"Open");
    bookSymbol(132,100,WB_TEAL,BG_TRIANGLE);
    bookText(144,99,WB_WHITE,"Ideas");
    bookSymbol(W-50,100,circle ? WB_BLUE : WB_ROSE,circle ? BG_CROSS : BG_CIRCLE);
    bookText(W-38,99,WB_MIST,"Close");
    bookBlit(base + ((height-h)/2)*pitch + (width-w)/2,pitch,W,H,large);
    return 1;
}
