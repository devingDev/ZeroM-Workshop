// Where the game keeps an item's tiles. Included after the plumbing.
#include "pictures.h"
#include "../../common/include/zerom_packs.h"

namespace pictures {
static void *(*packBlock)(int, const void *);
static const uint32_t FN_SPRITE_U0 = 0x818A5EB8;      // TextureAtlasSprite::getU0, slot 6: says that it is one
static const uint32_t DIRECTIONS = 0x81DA5728;        // Direction *: down, up, north, south, west, east
enum { SPRITE_SHEET = 0x3C, SPRITE_X = 0x54, SPRITE_Y = 0x58, SPRITE_W = 0x5C, SPRITE_H = 0x60,
       SHEET_WIDTH = 0x0C, SHEET_HEIGHT = 0x10, SHEET_FORMAT = 0x18, SHEET_DATA = 0x58, BUFFER_PIXELS = 0x18,
       ITEM_COLOR = 24, ITEM_LAYERS = 41, ITEM_LAYER_ICON = 42, ITEM_ICON = 44,
       BLOCKITEM_BLOCK = 0x70, BLOCKITEM_ICON = 0x74, BLOCK_STATE_OF = 8, BLOCK_SHAPE = 28, BLOCK_COLOR = 91, BLOCK_ICON = 132 };

static Tile tileOf(void *icon)
{
    Tile t = {};
    if (!icon || (*static_cast<void ***>(icon))[6] != static_cast<void *>(static_cast<char *>(gameText(FN_SPRITE_U0))+1)) return t;
    void *sheet = field<void *>(icon,SPRITE_SHEET), *buffer = sheet ? field<void *>(sheet,SHEET_DATA) : nullptr;
    if (!buffer) return t;
    t.pixels = field<const uint8_t *>(buffer,BUFFER_PIXELS);
    t.sheetWidth = field<int>(sheet,SHEET_WIDTH);
    t.sheetHeight = field<int>(sheet,SHEET_HEIGHT);
    t.bgra = field<int>(sheet,SHEET_FORMAT) == 1;
    t.x = field<int>(icon,SPRITE_X);
    t.y = field<int>(icon,SPRITE_Y);
    t.w = field<int>(icon,SPRITE_W);
    t.h = field<int>(icon,SPRITE_H);
    return t;
}

// Potions, eggs and tipped arrows get their colour from the renderer, by what
// their stack carries. The functions are the only slot of a small class each
// (0x81D95F5C, 68 and 80) and never look at their object.
static uint32_t tintOf(void *item, int id, SharedPtr &stack, int layer)
{
    typedef int (*Tint)(void *, SharedPtr *, int);
    const uint32_t own = id == 373 || id == 438 || id == 441 ? 0x817A79E2 : id == 383 ? 0x817A7B1E : id == 440 ? 0x817A7D50 : 0;
    return uint32_t((own ? gameFn<Tint>(own) : vslot<Tint>(item,ITEM_COLOR))(item,&stack,layer)) & 0xFFFFFF;
}

static Tile blockTile(int id, int aux)
{
    void *item = itemById(id), *block = item && itemIdOf(item) == id ? field<void *>(item,BLOCKITEM_BLOCK) : nullptr;
    void *state = block ? vslot<void *(*)(void *, int)>(block,BLOCK_STATE_OF)(block,aux) : nullptr;
    return state ? tileOf(vslot<void *(*)(void *, void *, void *)>(block,BLOCK_ICON)(block,*static_cast<void **>(gameData(DIRECTIONS + 4*3)),state)) : Tile();
}

static bool lookOf(Look &look, int id, int aux, SharedPtr &stack)
{
    look = Look();
    for (auto &t : look.tint) t = 0xFFFFFF;
    void *item = itemById(id);
    if (!item || itemIdOf(item) != id) return false;
    const Build build = buildOf(id,aux);
    if (build.model.n) {
        for (auto &t : look.tile) t = blockTile(build.of[0].id,build.of[0].aux);
        for (int k = 0; k < 2; ++k) look.spare[k] = blockTile(build.of[k+1].id,build.of[k+1].aux);
        look.boxes = build.model.boxes;
        look.nBoxes = build.model.n;
        look.front = id == BANNER;
        return there(look.tile[0]) && there(look.spare[0]) && there(look.spare[1]);
    }
    // The Wireless Grid is a tool. Extra block families may have a separate
    // item anywhere outside the vanilla range. Ask the owner before reading
    // BlockItem fields on what could be a shorter, unrelated item object.
    const bool standard = id < 256 || (id >= 1024 && id < 1087 && id != 1030);
    void *block = standard ? field<void *>(item,BLOCKITEM_BLOCK) : packBlock ? packBlock(wsids::gameItem(id),item) : nullptr;
    if (block && !field<void *>(item,BLOCKITEM_ICON)) {
        const uint32_t tint = uint32_t(vslot<int (*)(void *)>(block,BLOCK_COLOR)(block)) & 0xFFFFFF;
        // Render shape depends on state for e.g. Kitchen saplings. A
        // one-argument call left the state register undefined.
        void *state = vslot<void *(*)(void *, int)>(block,BLOCK_STATE_OF)(block,aux);
        const Model m = state ? modelOf(id,vslot<int (*)(void *,void *)>(block,BLOCK_SHAPE)(block,state)) : Model{};
        if (state && m.n) {
            void *icon[6];
            for (int d = 0; d < 6; ++d)
                icon[d] = vslot<void *(*)(void *, void *, void *)>(block,BLOCK_ICON)(block,*static_cast<void **>(gameData(DIRECTIONS + 4*d)),state);
            const bool faced = icon[2] != icon[3] && icon[3] == icon[5];   // a furnace looks north, its item to us
            look.tile[TOP] = tileOf(icon[1]);
            look.tile[FRONT] = tileOf(icon[faced ? 2 : 3]);
            look.tile[RIGHT] = tileOf(icon[icon[5] == icon[3] && icon[4] != icon[3] ? 4 : 5]);
            for (auto &t : look.tint) t = tint;
            if (id >= 219 && id <= 234) {       // the tile is grey, the lid stands off
                for (auto &t : look.tint) t = dye(id-219);
                look.spare[0] = blockTile(251,15);
            }
            if (id == 2) look.tint[FRONT] = look.tint[RIGHT] = 0xFFFFFF;    // grass is green on top only
            look.boxes = m.boxes;
            look.nBoxes = m.n;
            if (there(look.tile[TOP])) return true;
            look = Look();
            for (auto &t : look.tint) t = 0xFFFFFF;
        }
        look.tint[0] = tint;
        look.tile[0] = tileOf(vslot<void *(*)(void *, int)>(item,ITEM_ICON)(item,aux));
        return there(look.tile[0]);
    }
    if (!block && stack.ptr && vslot<bool (*)(void *)>(item,ITEM_LAYERS)(item))
        for (int layer = 0; layer < 2; ++layer) {
            look.tile[layer] = tileOf(vslot<void *(*)(void *, int, int, SharedPtr *)>(item,ITEM_LAYER_ICON)(item,aux,layer,&stack));
            look.tint[layer] = id != BED ? tintOf(item,id,stack,layer) : layer ? 0xFFFFFF : dye(aux);   // the blanket comes first
        }
    else {
        look.tile[0] = tileOf(vslot<void *(*)(void *, int)>(item,ITEM_ICON)(item,aux));
        if (!block && stack.ptr) look.tint[0] = tintOf(item,id,stack,0);
    }
    return there(look.tile[0]);
}

static bool picture(int id, int aux, SharedPtr &stack, WorkshopPicture &out)
{
    static Pixel canvas[SIZE];     // only the server thread draws
    Look look;
    const bool known = lookOf(look,id,aux,stack);
    if (known) draw(look,canvas);
    else for (auto &p : canvas) p = 0;
    pack(canvas,out);
    return known;
}
} // namespace pictures
