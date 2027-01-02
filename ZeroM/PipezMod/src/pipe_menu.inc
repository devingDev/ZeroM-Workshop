#include "../../common/include/page_pictures.h"
#include "pipe_sides.h"
#include "../../common/include/panel_pictures.h"
// Opened with the Configurator. Keep game objects on the server thread.
static struct PipePanel {
    void *level;
    BlockPos pos;
    int variant, facing;       // facing: 0 south, 1 west, 2 north, 3 east, as the player looks
    char own[8];
    Entry rows[8];
    char names[6][72];
    Tab page;
} pipePanel;
typedef void (*OpenPage)(Tab *);
static void showPipePage(void *)
{
    OpenPage open = reinterpret_cast<OpenPage>(zm->getService("zerom.panel.v1"));
    if (open) open(&pipePanel.page);
}
static void refreshPipe(void *arg)
{
    int selected=(int)(uintptr_t)arg;
    PipePanel &panel=pipePanel;
    void *level=panel.level;
    BlockPos p=panel.pos;
    RuleFn rule=ruleService();
    if (!rule || !zm->Server || field<void *>(zm->Server,0xFC)!=level ||
        ourDataAt(level,p.x,p.y,p.z)!=panel.variant) return;
    // ZeroM v33 shares the HUD name table with the configurator. A v32
    // loader can still show the endpoint kind and edit the same face rules.
    using BlockName = const char *(*)(int);
    auto blockName = reinterpret_cast<BlockName>(zm->getService("zerom.blockName.v1"));
    static const char *const faces[]={"Bottom","Top","North","South","West","East"};
    int mask=pullMask(level,p,panel.variant);
    for (int d=0;d<6;++d) {
        int x=p.x+DX[d],y=p.y+DY[d],z=p.z+DZ[d];
        void *state=stateAt(level,x,y,z);
        int code=state ? wsids::localState(field<int>(state,8)) : 0;
        const char *name = blockName ? blockName(wsids::gameState(code)) : nullptr;
        bool endpoint=false;
        if (code && (code>>4)!=PIPE_ID) {
            SharedPtr c=containerAtAny(level,x,y,z);
            endpoint=c.ptr!=nullptr;
            release(c);
        }
        if (d==selected && endpoint) {
            int updated=rule(level,p.x,p.y,p.z,mask^(1<<d));
            if (updated>=0) {
                pullChanged(level,p);
                mask=updated;
                panel.rows[7].name=(char *)"";
                if (mask) scheduleTick(level,p,EXTRACT_DELAY);
                LOG("pipe %d %d %d %s pull mask %d",p.x,p.y,p.z,faces[d],mask);
            } else panel.rows[7].name=(char *)"Saved pipe limit reached";
        }
        const char *mode=endpoint ? (mask&(1<<d) ? "PULL" : "PUSH") :
                         (code>>4)==PIPE_ID && isItemPipe(code&15) ? "LINK" : "-";
        char picture[8]={};
        int aux,item=pictureItem(code,endpoint,&aux);
        if (code) pagePicture(picture,item,aux,0);
        sceClibSnprintf(panel.names[d],72,"%s\t%s\t%s%s",sideWord(d,panel.facing),mode,picture,
                        name ? name : endpoint ? "Container" : code ? "Block" : "Air");
    }
    if (selected==6) zm->runOnMainThread(showPipePage,nullptr);
}
static void togglePort(void *d) { zm->runOnServerTick(refreshPipe,d); }
static bool configurePipe(void *level,BlockPos pos,int data,void *player,int hand)
{
    SharedPtr held={};
    vslot<void (*)(SharedPtr *,void *,int)>(player,P_GET_ITEM_IN_HAND)(&held,player,hand);
    bool wrench=!isEmptyStack(held) && field<void *>(held.ptr,II_ITEM)==itemById(1140);
    release(held);
    if (!wrench || !ruleService() || !zm->getService("zerom.panel.v1")) return false;
    if (!level || field<bool>(level,LEVEL_IS_CLIENT)) return true;
    PipePanel &p=pipePanel;
    p.level=level;
    p.pos=pos;
    p.variant=data;
    for (int d=0;d<6;++d)
        p.rows[d]={p.names[d],togglePort,(void *)(uintptr_t)d,false,false};
    float quarter=field<float>(player,ENTITY_YAW)/90+0.5f;
    int facing=(int)quarter;
    p.facing=(facing-(quarter<facing))&3;
    pagePicture(p.own,PIPE_ID,data,0);
    p.rows[6].name=p.own;
    p.rows[7].name=(char *)"";                     // becomes the reason when a side cannot be changed
    p.page={(char *)"Item connections",p.rows,8,0};
    refreshPipe((void *)6);
    return true;
}
