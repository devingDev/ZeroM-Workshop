// The D-pad in bags, chests and machines when the stick left the pointer between slots. EU 1.84.
// IUIScene_AbstractContainerMenu::onMouseTick 0x815FD4D4 keeps no current section there and drops the
// press. Put the pointer on the nearest slot first; the game then finds and lights that slot itself.
// Only for the D-pad itself: a push of the stick arrives as the same tap, and would throw a slow pointer back.
#include "cursor_snap.h"
#include "../../common/include/dpad.h"

namespace cursor {
using zitems::field;
static const uint32_t MOUSE_TICK = 0x815FD4D4, SECTION_SIZE = 0x815FBED0;
static const int POINTER = 0x10, IMAGE = 0x18, TAP = 0x44, SECTION = 0x48, FIRST = 0x54, END = 0x58;
static const int IS_LIST = 0, CAN_FOCUS = 1, IS_VISIBLE = 2, SECTION_POS = 6, ITEM_BOX = 7;
static void *tickRef;
static DpadWatch dpad;

template<class F> static F method(void *o, int slot) { return reinterpret_cast<F>((*static_cast<void ***>(o))[slot]); }

static void snap(void *menu)
{
    const Point image = field<Point>(menu,IMAGE);
    Point &pointer = field<Point>(menu,POINTER);
    Nearest nearest({pointer.x + image.x,pointer.y + image.y},field<int>(menu,TAP));
    const int end = field<int>(menu,END);
    for (int s = field<int>(menu,FIRST); s < end; ++s) {
        // The game only looks at the low byte of these.
        if (!(method<int (*)(void *, int)>(menu,IS_VISIBLE)(menu,s) & 255) ||
            !(method<int (*)(void *, int)>(menu,CAN_FOCUS)(menu,s) & 255)) continue;
        Point corner = {0,0};
        int count = 1, columns, rows;
        if (method<int (*)(void *, int)>(menu,IS_LIST)(menu,s) & 255) {
            method<void (*)(void *, int, Point *)>(menu,SECTION_POS)(menu,s,&corner);
            count = zitems::gameFn<int (*)(void *, int, int *, int *)>(SECTION_SIZE)(menu,s,&columns,&rows);
        }
        for (int i = 0; i < count; ++i) {
            Point at = {0,0}, size = {0,0};
            method<void (*)(void *, int, int, Point *, Point *)>(menu,ITEM_BOX)(menu,s,i,&at,&size);
            if (size.x > 0 && size.y > 0) nearest.offer({corner.x + at.x + size.x / 2,corner.y + at.y + size.y / 2});
        }
    }
    if (nearest.found) pointer = {nearest.best.x - image.x,nearest.best.y - image.y};
}
static struct { int x, y, section, ticks, snaps; } watch;      // for "dev state" on the PC
static void mouseTick(void *menu)
{
    if (zm->getButtons) dpad.look(zm->getButtons(),uint32_t(sceKernelGetProcessTimeWide()));
    if (menu && field<int>(menu,SECTION) == -1 && dpad.pressed(field<int>(menu,TAP))) { snap(menu); ++watch.snaps; }
    ZEROM_NEXT(mouseTick,tickRef,menu);
    if (!menu) return;
    const Point p = field<Point>(menu,POINTER), image = field<Point>(menu,IMAGE);
    watch.x = int(p.x + image.x); watch.y = int(p.y + image.y);
    watch.section = field<int>(menu,SECTION);
    ++watch.ticks;
}
static bool install()
{
    tickRef = zm->hookGameFunction(MOUSE_TICK,reinterpret_cast<const void *>(mouseTick));
    if (tickRef && zm->apiVersion >= 9 && zm->registerService) zm->registerService("extras.pointer.v1",&watch);
    return tickRef != nullptr;
}
} // namespace cursor
