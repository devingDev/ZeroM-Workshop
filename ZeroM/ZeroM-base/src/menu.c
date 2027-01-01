#include "game_module.h"
#include "mem.h"
#include "menu.h"
#include "devstate.h"
#include "minimap_api.h"
#include "navigation.h"
#include "gamemodloader.h"
#include "itemicons.h"
#include "../../common/include/block_status.h"
#include "workshop_view.inc"
#include "workshop_hud.inc"
#include "hand_hud.inc"
#include "menu_view.inc"

static SceUID display_hook;
static tai_hook_ref_t display_ref;
static Entry hudSetting;
extern int rgbMode;
extern SceUInt64 firstInputTime;

int workshopCaptureAtlas(int items, const uint8_t *pixels, int w, int h, int rows, int bgra)
{
    return workshopReadAtlas(items, pixels, w, h, rows, bgra);
}

#include "craft_bookmark.h"
#define CRAFT_PREFS "ux0:data/zerom/crafting.bin"

static void loadCraftPreference(CraftBookmark *mark)
{
    SceUID fd = sceIoOpen(CRAFT_PREFS,SCE_O_RDONLY,0);
    if (fd < 0) return;
    CraftBookmark stored;
    if (sceIoRead(fd,&stored,sizeof stored) == sizeof stored) adoptCraftPreference(mark,&stored);
    sceIoClose(fd);
}

// A preference change happens only on a confirmed switch or when closing
// a changed page. No writes on scrolling, drawing or stepping into a recipe.
static void saveCraftPreference(const CraftBookmark *mark)
{
    sceIoMkdir("ux0:data/zerom",0777);
    SceUID fd = sceIoOpen(CRAFT_PREFS,SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC,0666);
    if (fd < 0 || sceIoWrite(fd,mark,sizeof *mark) != sizeof *mark)
        logInfo("Unable to save the crafting preference");
    if (fd >= 0) sceIoClose(fd);
}

#include "menu_controller.inc"

static void displayPanel(const SceDisplayFrameBuf *fb)
{
    unsigned selected = __atomic_load_n(&craftSelection,__ATOMIC_ACQUIRE);
    if (selected) {
        const WorkshopRecipes *data = menuRecipes();
        int job = data ? readyJob(data) : -1;
        unsigned item = selected >> 8;
        const char *name = item && data && data->items && item < (unsigned)data->itemCount
                         ? workshopItemTitle(&data->items[item]) : NULL;
        renderCraftChoice(selected & 255,craftFree(),btnConfirm == SCE_CTRL_CIRCLE,
                          job >= 0 && item == data->recipes[job].output,name,fb->base,fb->pitch,fb->width,fb->height);
        return;
    }
    GameMod *mod = currentMenu;
    Menu *active = mod ? (Menu *)mod : &menu;
    Tab *tab = shownTab(active);
    if (!tab) return;
    bool journal = tab == journalTab();
    WorkshopBook *book = getService(WORKSHOP_BOOK_SERVICE);
    if (journal) {
        BookCursor cursor = __atomic_load_n(&workshopCursor, __ATOMIC_RELAXED);
        const WorkshopRecipes *recipes = menuRecipes();
        bool rendered = bookRender(book, recipes, cursor, mod == &panel,
                                   fb->base, fb->pitch, fb->width, fb->height);
        __atomic_store_n(&workshopFrameFits, rendered, __ATOMIC_RELAXED);
        if (rendered) return;
    }

    enum PanelKind kind = mod ? PANEL_MOD : (enum PanelKind)active->current_shown_tab;
    const char *title = mod && mod->gameModInfo ? mod->gameModInfo->modName : tab->name;
    if (journal) {
        kind = PANEL_LEGACY;
        title = "Workshop Journal";
    } else if (mod == &panel && tab->entries && tab->entry_count == 8 &&
               tab->name && !sceClibStrcmp(tab->name, "Item connections")) {
        kind = PANEL_PIPES;
        title = "Pipez   /   Item connections";
    }
    PanelView view = {active, book, title, kind, ZEROM_VERSION, countGameMods,
                      btnConfirm == SCE_CTRL_CIRCLE, mod == &panel, rgbMode != 0,
                      (unsigned)(sceKernelGetProcessTimeWide() / 110000)};
    if (!panelRender(&view, fb->base, fb->pitch, fb->width, fb->height)) {
        // Non-gameplay buffers smaller than a Vita panel still get the
        // selected row. Do not dispatch journal input to an invisible map.
        updateFramebuf(fb);
        drawStringF(5, 5, " %s ", tab->name);
        int i = tab->current_selected_entry;
        if (tab->entries && i >= 0 && i < tab->entry_count) drawStringF(5, 27, " %s ", tab->entries[i].name);
    }
}

// Only the display hook uses these. A line is worked out again only when
// the player looks at something else or the supplies change.
// Returns the offer on screen, which Square may then carry out.
static uint32_t displayJob(const char *block, int below, int corner, uint64_t now,
                           uint32_t *base, int pitch, int width, int height)
{
    static JobNotice notice = {-1,0,0};
    static const char *shownFor;
    static BenchWord shownReply;
    static uint32_t shownJob, shownOffer, shownOrder, todo;
    static char line[JOB_LINE];
    static int tone, brief;
    const WorkshopRecipes *data = menuRecipes();
    if (!data || !data->bench) return 0;
    uint32_t job = __atomic_load_n(&data->bench->job,__ATOMIC_ACQUIRE);
    BenchWord reply = __atomic_load_n(&data->bench->jobReply,__ATOMIC_ACQUIRE);
    uint32_t offer = __atomic_load_n(&data->bench->offer,__ATOMIC_ACQUIRE);
    uint32_t order = __atomic_load_n(&data->bench->order,__ATOMIC_ACQUIRE);
    // Out of reach of the storage only the order knows that everything is there.
    enum BenchStatus status = orderKind(order,(int)job-1) == ORDER_READY ? BENCH_READY : benchStatus(reply,(int)job-1);
    if (jobNotice(&notice,(int)job-1,status,now)) block = "Crafting Table";
    if (!job || !block) return 0;
    if (block != shownFor || job != shownJob || reply != shownReply || offer != shownOffer || order != shownOrder) {
        shownFor = block;
        shownJob = job;
        shownReply = reply;
        shownOffer = todo = offer;
        shownOrder = order;
        tone = jobSay(data,(int)job-1,reply,block,&todo,order,line,&brief);
    }
    hudJob(line,brief,tone,below,corner,base,pitch,width,height);
    return todo;
}

// A short answer to a button combination, in place of the block's name.
extern const char *hudAnswer;   // navigation.c
extern uint64_t hudAnswerUntil;
extern Wheel wheel;

static void displayHud(const SceDisplayFrameBuf *fb)
{
    uint64_t now = sceKernelGetSystemTimeWide();
    int rainbow = __atomic_load_n(&rgbMode, __ATOMIC_RELAXED);
    int hud = devstate_hud();
    uint32_t todo = 0;
    int offset = hud ? hudBossInset(devstate_boss_bars(),fb->width,fb->height) : 0;
    int height = fb->height - offset;
    uint32_t *base = (uint32_t *)fb->base + offset * fb->pitch;
    char details[BLOCK_STATUS_SIZE];
    int tone = 0;
    const char *block = NULL;
    const HandView *hand = hud ? getService(HAND_VIEW) : NULL;
    if (hand && handNoteRead(__atomic_load_n(&hand->note, __ATOMIC_ACQUIRE), now)) {
        hudAnswer = handNote.text;
        hudAnswerUntil = handNote.until;
        handNote.picture = handNote.slot >= 0 && tilesRead(fb->base, fb->pitch, fb->width, fb->height);
    }
    if (hudAnswer && now < hudAnswerUntil) {
        if (hud) hudNameplate(hudAnswer, 0, now, base, fb->pitch, fb->width, height);
        if (hud && hudAnswer == handNote.text && handNote.picture && fb->width == 720 && height >= 80)
            tileDraw(handNote.slot, true, false, 360, 56, base, fb->pitch);
    } else if (!firstInputTime || now < firstInputTime + 5000000u) {
        char hint[72];
        sceClibSnprintf(hint, sizeof hint, "ZeroM v%u    %sSelect + L for mods", ZEROM_VERSION,
                        journalTab() ? "Square for crafting    " : "");
        hudNameplate(hint, rainbow, now, base, fb->pitch, fb->width, height);
    } else if (hud && fb->width >= 600) {
        const char *name = block = target_label();
        if (name && !strcmp(name,"Crafting Table") && menuRecipes())
            name = "Crafting Table   Crouch, empty hand: vanilla";
        hudNameplate(name, rainbow, now, base, fb->pitch, fb->width, height);
        if (name) tone = target_details(details);
    }
    if (!hud) {
        menuOffer(0);
        if (devstate_paused()) {
            if (journalTab()) renderPauseSide(0, fb->base, fb->pitch, fb->width, fb->height);
            renderPauseSide(1, fb->base, fb->pitch, fb->width, fb->height);
        }
        return;
    }
    wheelDraw(&wheel, fb->base, fb->pitch, fb->width, fb->height);
    int *meter = getService("workshop.flight.v1");
    int value = meter ? __atomic_load_n(meter, __ATOMIC_RELAXED) : -1;
    static BookNotice notice;
    uint32_t *events = getService(WORKSHOP_NOTICE_SERVICE);
    int pending = events && (__atomic_load_n(events, __ATOMIC_RELAXED) || now < notice.until);
    // The map hangs under the flight meter. Quest notices move below it.
    int mapTop = value < 0 ? 35 : 70, mapRows = fb->width >= 600 ? minimap_height() : 0;
    if (mapRows > height - mapTop) mapRows = 0;
    int corner = value < 0 ? pending ? 320 : 0 : value >> 11 || pending ? 320 : 184;
    if (mapRows && corner < 148) corner = 148;
    if (tone) hudDetails(details, tone, corner, base, fb->pitch, fb->width, height);
    // One row further down there is no flight meter, only the map or a notice.
    int side = pending ? 320 : mapRows ? 148 : 0;
    if (fb->width >= 600) todo = displayJob(block, tone || value >= 0, side, now, base, fb->pitch, fb->width, height);
    menuOffer(todo);
    int *food = getService("extras.food.v1");
    if (food) hudFood(__atomic_load_n(food, __ATOMIC_RELAXED), now, fb->base, fb->pitch, fb->width, fb->height);
    if (value >= 0) bookFlightMeter(base, fb->pitch, fb->width, height, value);
    if (mapRows) {
        minimap_draw(base + mapTop * fb->pitch, fb->pitch, fb->width, height - mapTop);
        base += (mapRows + 4) * fb->pitch;
        height -= mapRows + 4;
        char where[40], when[40];
        int info = minimap_info(where, when, sizeof where);
        // A quest notice needs 200 rows below the map.
        if (info && height - mapTop >= HUD_MAP_ROWS && (!pending || height - HUD_MAP_ROWS >= 200)) {
            hudMapInfo(where, when, info == 2, base + (mapTop - 4) * fb->pitch, fb->pitch, fb->width, height - mapTop);
            base += HUD_MAP_ROWS * fb->pitch;
            height -= HUD_MAP_ROWS;
        }
    }
    if (pending && bookNoticeActive(&notice, events, now))
        bookNotice(getService(WORKSHOP_BOOK_SERVICE), notice.pages, value >= 0,
                   base, fb->pitch, fb->width, height);
}

static int sceDisplaySetFrameBuf_patched(const SceDisplayFrameBuf *fb, int sync)
{
    unsigned startDraw = devstate_frame();
    if (fb && fb->base) {
        int panelShown = activeMenu;
        if (panelShown) displayPanel(fb);
        else displayHud(fb);
        if (startDraw) devstate_drawn(startDraw,panelShown);
    }
    return TAI_CONTINUE(int, display_ref, fb, sync);
}

void add_mod_entry_to_mods_tab(Menu *target, GameMod *mod)
{
    if (!target || !mod || !mod->gameModInfo || !mod->gameModInfo->modName) return;
    char *name = mod->gameModInfo->modName;
    for (int i = 0; i < target->tab_count; ++i) {
        Tab *tab = &target->tabs[i];
        if (sceClibStrcmp(tab->name, MOD_TAB_NAME) || tab->entry_count >= MAX_ENTRIES_PER_TAB) continue;
        Entry *rows = realloc(tab->entries, sizeof(Entry) * (tab->entry_count + 1));
        if (!rows) return;
        tab->entries = rows;
        rows[tab->entry_count++] = (Entry){name, changeMenu, mod, false, true};
        if (target == &menu) {
            if (!sceClibStrcmp(name, "Extras") && mod->tabs && mod->tab_count > 0) extras = mod;
            refreshHome();
        }
        return;
    }
}

void add_mod_entry(GameMod *mod) { add_mod_entry_to_mods_tab(&menu, mod); }

int menu_draw_hooks(void)
{
    if (!create_memspace()) return 0;
    loadCraftPreference(&craftBookmark);
    currentMenu = extras = NULL;
    menu = (Menu){loaderTabs, 3, PANEL_HOME};
    refreshHome();
    loaderTabs[PANEL_MODS] = (Tab){MOD_TAB_NAME, NULL, 0, 0};
    hudSetting = (Entry){"Rainbow HUD text", toggleHud, NULL, false, false};
    loaderTabs[PANEL_CONTROLS] = (Tab){"Controls", &hudSetting, 1, 0};
    display_hook = taiHookFunctionImport(&display_ref, game_module(), TAI_ANY_LIBRARY,
                                         0x7A410B64, sceDisplaySetFrameBuf_patched);
    if (display_hook < 0) {
        destroy_memspace();
        return 0;
    }
    return 1;
}

void menu_draw_release_hooks(void) { taiHookRelease(display_hook, display_ref); }

void menu_end(void)
{
    // The catalogues and names stay owned by the mods. Only our array of
    // references is dynamic. Home, Controls and the tab headers are static.
    if (loaderTabs[PANEL_MODS].entries) free(loaderTabs[PANEL_MODS].entries);
    destroy_memspace();
}


