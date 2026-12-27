// The 8×8 pictograms stay available before the first atlas upload. Each hex
// digit is a colour (1..6) within the row's palette, 0 is transparent.
#include "workshop_atlas.h"
typedef struct RecipeGlyph {
    uint16_t id;
    uint8_t colors[6];
    uint32_t pixels[8];
} RecipeGlyph;

static const RecipeGlyph recipeGlyphs[] = {
    {5, {WB_BROWN, WB_ORANGE, WB_GOLD}, // planks
        {0x11111111,0x12213221,0x11111111,0x13222121,0x11111111,0x12123221,0x11111111,0}},
    {280, {WB_BROWN, WB_AMBER}, // stick
        {0x00000001,0x00000021,0x00000210,0x00002100,0x00021000,0x00210000,0x02100000,0x11000000}},
    {336, {WB_BROWN, WB_ORANGE, WB_ROSE, WB_GOLD}, // brick
        {0,0x00001210,0x00123321,0x12332111,0x14111221,0x12222100,0x01210000,0}},
    {4, {WB_LINE, WB_STEEL, WB_DIM, WB_MIST}, // cobblestone
        {0x00122110,0x01343231,0x12323132,0x13211232,0x11322111,0x12331432,0x13211321,0x01122110}},
    {61, {WB_LINE, WB_DIM, WB_MIST, WB_INK, WB_ORANGE, WB_GOLD}, // furnace
        {0x00111110,0x01333331,0x13111132,0x12444422,0x12222222,0x12456421,0x12566521,0x01111110}},
    {265, {WB_STEEL, WB_DIM, WB_MIST, WB_WHITE}, // iron
        {0,0x00011110,0x00134431,0x01344321,0x13443211,0x13332110,0x01111000,0}},
    {266, {WB_BROWN, WB_ORANGE, WB_AMBER, WB_GOLD}, // gold
        {0,0x00011110,0x00134431,0x01344321,0x13443211,0x13332110,0x01111000,0}},
    {331, {WB_BROWN, WB_ORANGE, WB_ROSE, WB_WHITE}, // redstone
        {0,0x00000300,0x00020000,0x00013200,0x00134210,0x01333221,0x13223211,0x01111110}},
    {20, {WB_TEAL, WB_ICE, WB_WHITE}, // glass
        {0x00222222,0x02000021,0x20000301,0x20003001,0x20030201,0x20302001,0x22000001,0x11111111}},
    {264, {WB_BLUE, WB_TEAL, WB_ICE, WB_WHITE}, // diamond
        {0,0x00222200,0x02344320,0x23433332,0x01233210,0x00122100,0x00011000,0}},
    {388, {WB_EMERALD, WB_TEAL, WB_GREEN, WB_WHITE}, // emerald
        {0x00011000,0x00133100,0x01343210,0x01433210,0x01332210,0x01222110,0x00122100,0x00011000}},
    {325, {WB_STEEL, WB_DIM, WB_MIST, WB_WHITE}, // bucket
        {0x00011000,0x00100100,0x01333310,0x13444221,0x12333211,0x01232110,0x01232110,0x00111100}},
    {33, {WB_BROWN, WB_AMBER, WB_GOLD, WB_STEEL, WB_MIST}, // piston
        {0x00111110,0x01233221,0x11111111,0x00055000,0x00054000,0x15255251,0x14444441,0x01111110}},
    {368, {WB_EMERALD, WB_TEAL, WB_GREEN, WB_WHITE}, // pearl
        {0,0x00022100,0x00233210,0x02342221,0x02322211,0x01222111,0x00111110,0}},
    {288, {WB_STEEL, WB_MIST, WB_WHITE}, // feather
        {0x00000110,0x00001331,0x00013321,0x00133210,0x00132000,0x00121200,0x01210000,0x10000000}},
    {58, {WB_BROWN, WB_AMBER, WB_GOLD, WB_STEEL, WB_WHITE}, // crafting table
        {0x00111110,0x01313131,0x11111111,0x13131311,0x12222221,0x11455511,0x11444411,0x11000011}},
    {154, {WB_LINE, WB_STEEL, WB_DIM, WB_MIST}, // hopper
        {0,0x00333330,0x03444443,0x12222221,0x01233210,0x00122100,0x00021000,0x00011000}},
    {158, {WB_LINE, WB_DIM, WB_MIST, WB_INK}, // dropper
        {0x00222220,0x02333332,0x13111132,0x13242232,0x13244232,0x13242232,0x13111132,0x01111110}},
    {54, {WB_BROWN, WB_AMBER, WB_GOLD, WB_MIST, WB_WHITE}, // chest
        {0,0x00111110,0x01333321,0x12244221,0x11154111,0x12244221,0x13222221,0x01111110}},
    {310, {WB_BLUE, WB_TEAL, WB_ICE, WB_WHITE}, // helmet
        {0,0x00222200,0x02344320,0x23433332,0x23322222,0x23200212,0x12000011,0}},
    {311, {WB_BLUE, WB_TEAL, WB_ICE, WB_WHITE}, // chestplate
        {0,0x02200220,0x23322332,0x23433332,0x12333321,0x02333220,0x02322210,0x00111100}},
    {312, {WB_BLUE, WB_TEAL, WB_ICE, WB_WHITE}, // leggings
        {0x00222200,0x02344320,0x02333320,0x02322220,0x02300220,0x02300220,0x02200120,0x01100110}},
    {313, {WB_BLUE, WB_TEAL, WB_ICE, WB_WHITE}, // boots
        {0,0x02200220,0x02300230,0x02300230,0x23200232,0x34200242,0x22200222,0}},
    {278, {WB_BROWN, WB_AMBER, WB_TEAL, WB_ICE}, // pickaxe
        {0x00033000,0x00344300,0x00034430,0x00023430,0x00210330,0x02100030,0x21000000,0x10000000}},
    {276, {WB_BROWN, WB_AMBER, WB_TEAL, WB_ICE}, // sword
        {0x00000003,0x00000043,0x00000433,0x01004330,0x00243300,0x00123000,0x02101000,0x11000000}}
};

static int recipeStampScaled(int x, int y, int id, int scale)
{
    const uint32_t *sprite = workshopSprite(id);
    if (sprite) {
        int drawn = 0;
        for (int i = 0; i < 256; ++i) {
            uint32_t pixel = __atomic_load_n(sprite + i, __ATOMIC_RELAXED);
            if (!pixel) continue;
            bookFill(x + (i & 15)*scale, y + (i >> 4)*scale, scale, scale, bookInk(pixel));
            drawn = 1;
        }
        if (drawn) return 1;
    }
    for (unsigned i = 0; i < sizeof recipeGlyphs / sizeof recipeGlyphs[0]; ++i) {
        const RecipeGlyph *glyph = &recipeGlyphs[i];
        if (glyph->id != id) continue;
        for (int row = 0; row < 8; ++row) {
            uint32_t pixels = glyph->pixels[row];
            for (int col = 7; col >= 0; --col, pixels >>= 4) {
                int ink = pixels & 15;
                BOOK_ASSERT(ink <= 6);
                if (ink) bookFill(x + col*2*scale, y + row*2*scale, 2*scale, 2*scale, glyph->colors[ink - 1]);
            }
        }
        return 1;
    }
    return 0;
}

static int recipeStamp(int x, int y, int id)
{
    return recipeStampScaled(x,y,id,1);
}
