// A small read-only version of the machine's controls. It never opens a
// live container, moves items, or asks the server about energy or fluids.
#include "../../common/include/workshop_machine.h"

typedef struct MachineTheme {
    int edge, surface, highlight, shade, recess, text;
} MachineTheme;

static int machineInk(unsigned rgb)
{
    return bookInk(0xff000000u | (rgb & 0xff00u) | ((rgb & 255u) << 16) | (rgb >> 16));
}

static void machineWell(const MachineTheme *t, int x, int y, int w, int h)
{
    bookFill(x,y,w,h,t->highlight);
    bookFill(x,y,w-1,h-1,t->text);
    bookFill(x+1,y+1,w-2,h-2,t->recess);
}

static void machineSlot(const WorkshopRecipes *data, const MachineTheme *t, int x, int y,
                        int size, WorkshopSlot slot, int focus)
{
    x -= size/2;
    y -= size/2;
    int selected = focus && focus == slot.source;
    if (selected) {
        bookFrame(x-2,y-2,size+4,size+4,WB_BROWN);
        bookFrame(x-1,y-1,size+2,size+2,WB_GOLD);
    }
    machineWell(t,x,y,size,size);
    if (!slot.item || slot.item >= data->itemCount) return;
    if (selected) bookFill(x+1,y+1,size-2,size-2,machineInk(0xffedbb));
    processIcon(data,slot.item,x+(size-16)/2,y+(size-16)/2);
    if (slot.count > 1) {
        char number[4];
        sceClibSnprintf(number,sizeof number,"%d",slot.count);
        int nx = x+size-bookWidth(number), ny = y+size-10;
        bookText(nx+1,ny+1,t->edge,number);
        bookText(nx,ny,t->highlight,number);
    }
}

static void machineArrow(const MachineTheme *t, int x, int y)
{
    bookFill(x-11,y-2,16,5,t->shade);
    for (int i=0; i<8; ++i) bookFill(x+4+i,y-7+i,1,15-2*i,t->shade);
    bookFill(x-11,y-2,12,4,t->highlight);
}

static void machineEnergy(const MachineTheme *t, int y)
{
    int red = machineInk(0xc52221);
    bookSymbol(175,y-15,red,BG_BOLT);
    machineWell(t,176,y-5,7,22);
    bookFill(177,y-4,5,20,red);
    bookFill(177,y-4,1,20,machineInk(0xf14c3e));
    for (int i=0; i<4; ++i) bookFill(177,y+i*4,5,1,machineInk(0x9d1717));
}

static void machineMeter(const MachineTheme *t, int y, WorkshopMeter m, int focus)
{
    // Sampled at y=2, 5 and 10 in the native 100x12 gauge strips.
    // Keeping three tones avoids linking the whole UI atlas into the loader.
    static const unsigned colors[][3] = {
        {0x565b60,0x484d52,0x3e4348}, {0x50535c,0x242730,0x070a13},
        {0xf85a5d,0xcc2e31,0xaf1114}, {0x56edd9,0x2ac1ad,0x0da490},
        {0x4e96ff,0x226ad7,0x054dba}, {0x40e7f0,0x14bbc4,0x009ea7},
        {0xffe466,0xf1b83a,0xd49b1d}, {0x75dd8d,0x49b161,0x2c9444}
    };
    int selected = focus && focus == m.source;
    if (selected) {
        bookFill(174,y,174,10,machineInk(0xffedbb));
        bookFill(174,y,2,10,WB_BROWN);
    }
    bookText(177,y,t->text,workshopResourceName(m.kind));
    machineWell(t,230,y+2,56,7);
    // A colored gauge participates in this cycle. Grey gauges are idle.
    const unsigned *strip = colors[m.change && m.kind <= WS_ETHYLENE ? m.kind : 0];
    bookFill(231,y+3,54,1,machineInk(strip[0]));
    bookFill(231,y+4,54,3,machineInk(strip[1]));
    bookFill(231,y+7,54,1,machineInk(strip[2]));
    for (int i=1; i<4; ++i) bookFill(231+i*54/4,y+6,1,2,t->text);
    char amount[16];
    if (m.change) {
        int value = m.change < 0 ? -m.change : m.change;
        sceClibSnprintf(amount,sizeof amount,"%s%d %s",m.change > 0 ? "+" : "-",value,
                        m.kind <= WS_DIAMOND ? "pts" : "mB");
    } else sceClibSnprintf(amount,sizeof amount,"-");
    bookText(345-bookWidth(amount),y,m.change > 0 ? machineInk(0x164924) : t->text,amount);
}

static void machineDiagram(const WorkshopRecipes *data, const WorkshopProcess *p, int focus, int runs)
{
    WorkshopMachine m = workshopMachine(p);
    MachineTheme theme = {machineInk(0x090909),machineInk(0xd0d0d0),machineInk(0xffffff),
                          machineInk(0x888888),machineInk(0x9e9e9e),machineInk(0x343434)};
    const MachineTheme *t = &theme;
    int meters = 0;
    while (meters < 3 && m.meters[meters].kind) ++meters;
    int twice = m.pass[1].right.item != 0;
    int x = 168, y = 66, w = 186, h = 81;
    bookFill(x+2,y+2,w-4,h-4,t->shade);
    bookFill(x+2,y+2,w-6,h-6,t->highlight);
    bookFill(x+4,y+4,w-8,h-8,t->surface);
    bookFrame(x+1,y+1,w-2,h-2,t->edge);
    bookFrame(x+2,y+2,w-4,h-4,t->shade);
    int left = 206, centre = m.left ? 249 : 218, right = 319;
    int arrow = (centre+right)/2;
    int line = twice ? 70 : 71+(3-meters)*3;
    if (m.left) bookCenter(left,line,t->text,m.left);
    bookCenter(centre,line,t->text,m.centre);
    bookCenter(right,line,t->text,m.right);
    int cy = line + (twice ? 22 : 24);
    if (m.powered) machineEnergy(t,cy-1);
    for (int row=0; row<=twice; ++row) {
        const WorkshopPass *r = &m.pass[row];
        int pos = cy + row*25;
        if (twice) bookGlyph(186,pos-5,t->text,row ? '2' : '1');
        if (m.left) machineSlot(data,t,left,pos,20,r->left,focus);
        machineSlot(data,t,centre,pos,20,r->centre,focus);
        machineArrow(t,arrow,pos);
        machineSlot(data,t,right,pos,twice ? 22 : 24,r->right,focus);
    }
    if (p->layout.face == FACE_SEPARATOR) bookCenter(arrow,line+7,t->text,"Refill");
    else if (p->layout.face == FACE_CLOCHE) bookCenter(arrow,line+7,t->text,"30 sec");
    else if (runs > 1) bookCenter(arrow,line+7,t->text,"1 run");
    if (twice && meters) {
        machineMeter(t,132,m.meters[0],focus);
    } else if (meters) {
        for (int i=0; i<meters; ++i) machineMeter(t,110+(3-meters)*6+11*i,m.meters[i],focus);
    } else {
        const char *caption = p->layout.face == FACE_COKE ? (twice ? "8 seconds per pass" : "8 seconds  /  No power") :
                              p->layout.face == FACE_BARREL ? "60 seconds  /  No power" :
                              p->layout.face == FACE_FUEL ? "Power by cable or fuel" : "Optional filter on left";
        bookCenter(261,twice ? 132 : 123,t->text,caption);
    }
}
