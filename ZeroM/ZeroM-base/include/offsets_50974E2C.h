/*
 * offsets_50974E2C.h - Minecraft: PlayStation Vita Edition, module Minecraft_Client, NID 0x50974E2C
 * Game v1.84 (final update). Same eboot for EU PCSB00560, JP PCSG00302 and US PCSE00491.
 * Generated 2026-12-20 by ZeroM-RE tools/gen_offsets.py from eboot_eu_patch.elf.
 * Do not edit by hand: change tools/zerom_symbols.txt and regenerate.
 *
 * Offsets are relative to segment 0 (code). Use them with
 *   taiHookFunctionOffset(&ref, modid, 0, OFF_X, OFF_X_THUMB, hook)
 *   module_get_offset(modid, 0, OFF_X | OFF_X_THUMB, &ptr)
 * Call zerom_verify_50974E2C(text_base) once at startup before hooking.
 * The table and zerom_verify_50974E2C() are compiled in the one .c file that defines
 * ZEROM_OFFSETS_IMPLEMENTATION before including this header.
 */
#ifndef ZEROM_OFFSETS_50974E2C_H
#define ZEROM_OFFSETS_50974E2C_H

#include <stdint.h>

#define ZEROM_BUILD_50974E2C_NID 0x50974E2Cu

/* Player::Player  [zerom]
 * pattern: 2D E9 F0 4F 97 B0 ?? ?? ?? ?? ?? ?? ?? ?? 1B 68 15 93 8B 46 07 1C 15 1C  (1 match in this build) */
#define OFF_PLAYER_CTOR                  0x0032E5A8u
#define OFF_PLAYER_CTOR_THUMB            1

/* ServerPlayer::ServerPlayer  [zerom]
 * pattern: 2D E9 F0 4F 2D ED 02 8A A3 B0 ?? ?? ?? ?? ?? ?? ?? ?? 24 68 21 94 82 46  (1 match in this build) */
#define OFF_SERVERPLAYER_CTOR            0x0083458Cu
#define OFF_SERVERPLAYER_CTOR_THUMB      1

/* MultiplayerLocalPlayer::tick  [zerom]
 * pattern: F0 B5 9B B0 ?? ?? ?? ?? ?? ?? ?? ?? 39 68 19 91 06 1C D6 ED 46 1B D6 F8  (1 match in this build) */
#define OFF_MP_LOCALPLAYER_TICK          0x007EDCCAu
#define OFF_MP_LOCALPLAYER_TICK_THUMB    1

/* MinecraftServer::tick  [srcstring]
 * pattern: 2D E9 F0 4F B5 B0 ?? ?? ?? ?? ?? ?? ?? ?? 09 68 33 91 00 21 CD E9 10 11  (1 match in this build) */
#define OFF_MINECRAFTSERVER_TICK         0x0080A11Eu
#define OFF_MINECRAFTSERVER_TICK_THUMB   1

/* Minecraft::run_middle  [srcstring]
 * pattern: 2D E9 F0 4F 2D ED 02 8A AF B0 ?? ?? ?? ?? ?? ?? ?? ?? 09 68 2D 91 4B F6  (1 match in this build) */
#define OFF_MINECRAFT_RUN_MIDDLE         0x007D5F70u
#define OFF_MINECRAFT_RUN_MIDDLE_THUMB   1

/* Entity::tick  [vtable]
 * pattern: 2D E9 F0 41 05 1C D5 F8 FC 00 90 F8 70 01 00 28 2A D1 29 68 28 1C D1 F8  (1 match in this build) */
#define OFF_ENTITY_TICK                  0x0016F00Eu
#define OFF_ENTITY_TICK_THUMB            1

/* ServerPlayer::tick  [vtable]
 * pattern: 2D E9 F0 4F A7 B0 ?? ?? ?? ?? ?? ?? ?? ?? DB F8 00 10 25 91 05 1C D5 F8  (1 match in this build) */
#define OFF_SERVERPLAYER_TICK            0x00849F48u
#define OFF_SERVERPLAYER_TICK_THUMB      1

/* ServerPlayer::~ServerPlayer  [vtable]
 * pattern: 2D E9 F0 41 ?? ?? ?? ?? ?? ?? ?? ?? 06 1C D6 F8 7C 09 11 F1 08 02 32 60  (1 match in this build) */
#define OFF_SERVERPLAYER_DTOR            0x008492DAu
#define OFF_SERVERPLAYER_DTOR_THUMB      1

/* LocalPlayer::~LocalPlayer  [vtable]
 * pattern: 70 B5 ?? ?? ?? ?? 04 1C D4 F8 F8 58 ?? ?? ?? ?? 11 F1 08 00 20 60 1D B1  (1 match in this build) */
#define OFF_LOCALPLAYER_DTOR             0x007E1A7Eu
#define OFF_LOCALPLAYER_DTOR_THUMB       1

/* L10N::GetString  [zerom]
 * pattern: 10 B5 01 1C ?? ?? ?? ?? ?? ?? ?? ?? 00 68 ?? ?? ?? ?? ?? ?? ?? ?? 10 B1  (1 match in this build) */
#define OFF_L10N_GETSTRING               0x0067E580u
#define OFF_L10N_GETSTRING_THUMB         1

/* UIScene_CreativeMenu::staticCtor  [srcstring]
 * pattern: 2D E9 F0 4F D5 B0 ?? ?? ?? ?? ?? ?? ?? ?? 00 68 53 90 ?? ?? ?? ?? 45 F2  (1 match in this build) */
#define OFF_CREATIVE_STATIC_CTOR         0x00667B86u
#define OFF_CREATIVE_STATIC_CTOR_THUMB   1

/* Item::byId  [zerom]
 * pattern: 10 B5 04 1C 00 2C 1A DB ?? ?? ?? ?? ?? ?? ?? ?? C1 6F D0 F8 80 00 42 1A  (1 match in this build) */
#define OFF_ITEM_BYID                    0x0020DBF8u
#define OFF_ITEM_BYID_THUMB              1

/* TextureAtlas::stitch  [srcstring]
 * pattern: 2D E9 F0 4F 2D ED 04 8A B5 B0 ?? ?? ?? ?? ?? ?? ?? ?? 09 68 34 91 05 1C  (1 match in this build) */
#define OFF_TEXTUREATLAS_STITCH          0x0089AA06u
#define OFF_TEXTUREATLAS_STITCH_THUMB    1

/* Texture::transferFromImage  [zerom]
 * pattern: 2D E9 F0 4F A5 B0 ?? ?? ?? ?? ?? ?? ?? ?? 12 68 23 92 0D 1C 0F 95 06 1C  (1 match in this build) */
#define OFF_TEXTURE_TRANSFERFROMIMAGE    0x0089766Au
#define OFF_TEXTURE_TRANSFERFROMIMAGE_THUMB 1

/* GameWString_ctor_cstr  [zerom]
 * pattern: 70 B5 05 1C 00 20 A8 80 0C 1C 68 61 07 21 A9 61 21 88 11 B1 20 1C 93 F1  (1 match in this build) */
#define OFF_GAME_WSTRING_CTOR            0x00972508u
#define OFF_GAME_WSTRING_CTOR_THUMB      1

/* GameWString_dtor  [zerom]
 * pattern: 10 B5 04 1C A0 69 08 28 02 D3 60 68 ?? ?? ?? ?? 00 21 61 61 07 20 A0 61  (3 matches in this build) */
#define OFF_GAME_WSTRING_DTOR            0x00972530u
#define OFF_GAME_WSTRING_DTOR_THUMB      1

/* TextureAtlas::addIconWithName  [zerom]
 * pattern: 2D E9 F0 4F 2D ED 02 8A 81 B0 00 90 C8 B2 DD F8 30 B0 ?? ?? ?? ?? 00 25  (1 match in this build) */
#define OFF_TEXTUREATLAS_ADDICONWITHNAME 0x0089A3D0u
#define OFF_TEXTUREATLAS_ADDICONWITHNAME_THUMB 1

/* TextureAtlas::addIconSize  [zerom]
 * pattern: 2D E9 F0 4F 2D ED 02 8A 83 B0 01 90 DD F8 38 90 C8 B2 ?? ?? ?? ?? 00 25  (1 match in this build) */
#define OFF_TEXTUREATLAS_ADDICONSIZE     0x0089A4AAu
#define OFF_TEXTUREATLAS_ADDICONSIZE_THUMB 1

/* AbstractTexturePack::getImageResource  [vtable]
 * pattern: 2D E9 F0 47 98 B0 ?? ?? ?? ?? ?? ?? ?? ?? DA F8 00 00 17 90 20 9D 00 20  (1 match in this build) */
#define OFF_TEXTUREPACK_GETIMAGE         0x006AAF7Eu
#define OFF_TEXTUREPACK_GETIMAGE_THUMB   1

/* DLCTexturePack::getImageResource  [vtable]
 * pattern: 2D E9 F0 4F 8B B0 ?? ?? ?? ?? ?? ?? ?? ?? 24 68 0A 94 05 1C D5 F8 F4 00  (1 match in this build) */
#define OFF_DLCTEXTUREPACK_GETIMAGE      0x007571DCu
#define OFF_DLCTEXTUREPACK_GETIMAGE_THUMB 1

/* ItemRenderer::buildItemDisplayLists  [zerom]
 * pattern: 2D E9 F0 47 2D ED 0E 8A 80 46 5F F0 00 09 C8 F8 04 90 ?? ?? ?? ?? C8 F8  (1 match in this build) */
#define OFF_ITEMRENDERER_BUILDLISTS      0x007B2BEEu
#define OFF_ITEMRENDERER_BUILDLISTS_THUMB 1

/* ArmorLayer::getArmorLocation  [zerom]
 * pattern: 2D E9 F0 4F D1 B0 ?? ?? ?? ?? ?? ?? ?? ?? 00 68 4F 90 00 26 C9 6F 49 F6  (1 match in this build) */
#define OFF_ARMOR_GETLOCATION            0x006C6942u
#define OFF_ARMOR_GETLOCATION_THUMB      1

/* UILayer::render  [srcstring]
 * pattern: 2D E9 F0 4F 89 B0 ?? ?? ?? ?? ?? ?? ?? ?? 24 68 08 94 04 1C CD E9 05 32  (1 match in this build) */
#define OFF_UILAYER_RENDER               0x00619B2Cu
#define OFF_UILAYER_RENDER_THUMB         1

/* FJ_Hud::SetBossBarCount  [zerom]
 * pattern: 70 B5 05 1C 0E 1C C5 F8 A4 63 05 2E 11 DA 05 EB 86 04 D4 F8 A8 13 21 B9  (1 match in this build) */
#define OFF_HUD_BOSS_COUNT               0x00501FEAu
#define OFF_HUD_BOSS_COUNT_THUMB         1

/* Item::registerItem  [zerom]
 * pattern: 2D E9 F0 4F AD B0 ?? ?? ?? ?? ?? ?? ?? ?? 1B 68 2C 93 07 AB 2B 90 93 46  (1 match in this build) */
#define OFF_ITEM_REGISTER                0x002244E4u
#define OFF_ITEM_REGISTER_THUMB          1

/* Item vtable (address point)  [rtti] */
#define OFF_ITEM_VTABLE                  0x00D21F00u
#define OFF_ITEM_VTABLE_THUMB            0

/* ResourceLocation::ResourceLocation  [zerom]
 * pattern: 2D E9 F0 4F 8B B0 ?? ?? ?? ?? ?? ?? ?? ?? 12 68 09 92 81 46 00 24 A9 F8  (1 match in this build) */
#define OFF_RESOURCELOCATION_CTOR        0x00810706u
#define OFF_RESOURCELOCATION_CTOR_THUMB  1

/* TextureAtlas::addIcon  [zerom]
 * pattern: 2D E9 F0 4F 2D ED 02 8A 81 B0 9A 46 ?? ?? ?? ?? 00 26 C9 B2 0C 9C C3 F6  (1 match in this build) */
#define OFF_TEXTUREATLAS_ADDICON         0x0089A2F8u
#define OFF_TEXTUREATLAS_ADDICON_THUMB   1

/* TextureAtlas::loadUVs  [srcstring]
 * pattern: 2D E9 F0 4F 2D ED 04 8A B9 B0 ?? ?? ?? ?? ?? ?? ?? ?? 09 68 37 91 06 1C  (1 match in this build) */
#define OFF_TEXTUREATLAS_LOADUVS         0x0089B47Au
#define OFF_TEXTUREATLAS_LOADUVS_THUMB   1

/* MinecraftWorld_RunStaticCtors  [zerom]
 * pattern: 2D E9 F0 4F A9 B0 ?? ?? ?? ?? ?? ?? ?? ?? DB F8 00 00 28 90 ?? ?? ?? ??  (1 match in this build) */
#define OFF_MINECRAFTWORLD_STATIC_CTORS  0x002C904Au
#define OFF_MINECRAFTWORLD_STATIC_CTORS_THUMB 1

/* LocalPlayer::tick  [vtable]
 * pattern: 2D E9 F0 4F 2D ED 0C 8A 9F B0 ?? ?? ?? ?? ?? ?? ?? ?? 09 68 1D 91 81 46  (1 match in this build) */
#define OFF_LOCALPLAYER_TICK             0x007E2746u
#define OFF_LOCALPLAYER_TICK_THUMB       1

/* Player::tick  [vtable]
 * pattern: 2D E9 F0 4F 2D ED 0A 8A AD F5 39 7D ?? ?? ?? ?? ?? ?? ?? ?? 09 68 B7 91  (1 match in this build) */
#define OFF_PLAYER_TICK                  0x0032FE14u
#define OFF_PLAYER_TICK_THUMB            1

/* LivingEntity::tick  [vtable]
 * pattern: F0 B5 2D ED 08 8A 85 B0 ?? ?? ?? ?? ?? ?? ?? ?? 39 68 03 91 ?? ?? ?? ??  (3 matches in this build) */
#define OFF_LIVINGENTITY_TICK            0x00289684u
#define OFF_LIVINGENTITY_TICK_THUMB      1

/* Item::staticCtor  [srcstring]
 * pattern: 2D E9 F0 4F B7 B0 ?? ?? ?? ?? ?? ?? ?? ?? 00 68 35 90 ?? ?? ?? ?? C8 F2  (1 match in this build) */
#define OFF_ITEM_STATIC_CTOR             0x0025475Eu
#define OFF_ITEM_STATIC_CTOR_THUMB       1

#ifndef ZEROM_SYM_T_DEFINED
#define ZEROM_SYM_T_DEFINED
typedef struct zerom_sym {
    const char *name;
    uint32_t    offset;
    uint8_t     kind;   /* 0 = code bytes, 1 = two vtable pointers relative to segment 0 */
    uint8_t     len;
    uint16_t    mask;   /* kind 0: bit k set = compare byte k (relocated bytes are skipped) */
    uint8_t     bytes[12];
} zerom_sym_t;
#endif

#define ZEROM_SYMS_50974E2C_COUNT 34u
extern const zerom_sym_t zerom_syms_50974E2C[ZEROM_SYMS_50974E2C_COUNT];

/* Returns 0 if every target matches this build, otherwise 1 + index of the first mismatch.
 * text_base: runtime address of segment 0 (e.g. SceKernelModuleInfo.segments[0].vaddr). */
int zerom_verify_50974E2C(const uint8_t *text_base);

#endif /* ZEROM_OFFSETS_50974E2C_H */

/* Define ZEROM_OFFSETS_IMPLEMENTATION in exactly one .c file before including this header. */
#if defined(ZEROM_OFFSETS_IMPLEMENTATION) && !defined(ZEROM_OFFSETS_50974E2C_IMPL)
#define ZEROM_OFFSETS_50974E2C_IMPL
/* First bytes of every target in this build. */
const zerom_sym_t zerom_syms_50974E2C[ZEROM_SYMS_50974E2C_COUNT] = {
    { "Player::Player", 0x0032E5A8u, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x97, 0xB0, 0x49, 0xF6, 0x08, 0x13, 0xC8, 0xF2 } },
    { "ServerPlayer::ServerPlayer", 0x0083458Cu, 0, 12, 0x03FFu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x2D, 0xED, 0x02, 0x8A, 0xA3, 0xB0, 0x49, 0xF6 } },
    { "MultiplayerLocalPlayer::tick", 0x007EDCCAu, 0, 12, 0x000Fu, { 0xF0, 0xB5, 0x9B, 0xB0, 0x49, 0xF6, 0x08, 0x17, 0xC8, 0xF2, 0xB0, 0x17 } },
    { "MinecraftServer::tick", 0x0080A11Eu, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x4F, 0xB5, 0xB0, 0x49, 0xF6, 0x08, 0x11, 0xC8, 0xF2 } },
    { "Minecraft::run_middle", 0x007D5F70u, 0, 12, 0x03FFu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x2D, 0xED, 0x02, 0x8A, 0xAF, 0xB0, 0x49, 0xF6 } },
    { "Entity::tick", 0x0016F00Eu, 0, 12, 0x0FFFu, { 0x2D, 0xE9, 0xF0, 0x41, 0x05, 0x1C, 0xD5, 0xF8, 0xFC, 0x00, 0x90, 0xF8 } },
    { "ServerPlayer::tick", 0x00849F48u, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x4F, 0xA7, 0xB0, 0x49, 0xF6, 0x08, 0x1B, 0xC8, 0xF2 } },
    { "ServerPlayer::~ServerPlayer", 0x008492DAu, 0, 12, 0x000Fu, { 0x2D, 0xE9, 0xF0, 0x41, 0x4A, 0xF6, 0xA0, 0x71, 0xC8, 0xF2, 0xD9, 0x11 } },
    { "LocalPlayer::~LocalPlayer", 0x007E1A7Eu, 0, 12, 0x0FC3u, { 0x70, 0xB5, 0x47, 0xF2, 0xD4, 0x01, 0x04, 0x1C, 0xD4, 0xF8, 0xF8, 0x58 } },
    { "L10N::GetString", 0x0067E580u, 0, 12, 0x000Fu, { 0x10, 0xB5, 0x01, 0x1C, 0x4A, 0xF6, 0x94, 0x50, 0xC8, 0xF2, 0xDA, 0x10 } },
    { "UIScene_CreativeMenu::staticCtor", 0x00667B86u, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x4F, 0xD5, 0xB0, 0x49, 0xF6, 0x08, 0x10, 0xC8, 0xF2 } },
    { "Item::byId", 0x0020DBF8u, 0, 12, 0x00FFu, { 0x10, 0xB5, 0x04, 0x1C, 0x00, 0x2C, 0x1A, 0xDB, 0x40, 0xF2, 0xB4, 0x00 } },
    { "TextureAtlas::stitch", 0x0089AA06u, 0, 12, 0x03FFu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x2D, 0xED, 0x04, 0x8A, 0xB5, 0xB0, 0x49, 0xF6 } },
    { "Texture::transferFromImage", 0x0089766Au, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x4F, 0xA5, 0xB0, 0x49, 0xF6, 0x08, 0x12, 0xC8, 0xF2 } },
    { "GameWString_ctor_cstr", 0x00972508u, 0, 12, 0x0FFFu, { 0x70, 0xB5, 0x05, 0x1C, 0x00, 0x20, 0xA8, 0x80, 0x0C, 0x1C, 0x68, 0x61 } },
    { "GameWString_dtor", 0x00972530u, 0, 12, 0x0FFFu, { 0x10, 0xB5, 0x04, 0x1C, 0xA0, 0x69, 0x08, 0x28, 0x02, 0xD3, 0x60, 0x68 } },
    { "TextureAtlas::addIconWithName", 0x0089A3D0u, 0, 12, 0x0FFFu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x2D, 0xED, 0x02, 0x8A, 0x81, 0xB0, 0x00, 0x90 } },
    { "TextureAtlas::addIconSize", 0x0089A4AAu, 0, 12, 0x0FFFu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x2D, 0xED, 0x02, 0x8A, 0x83, 0xB0, 0x01, 0x90 } },
    { "AbstractTexturePack::getImageResource", 0x006AAF7Eu, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x47, 0x98, 0xB0, 0x49, 0xF6, 0x08, 0x1A, 0xC8, 0xF2 } },
    { "DLCTexturePack::getImageResource", 0x007571DCu, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x8B, 0xB0, 0x49, 0xF6, 0x08, 0x14, 0xC8, 0xF2 } },
    { "ItemRenderer::buildItemDisplayLists", 0x007B2BEEu, 0, 12, 0x0FFFu, { 0x2D, 0xE9, 0xF0, 0x47, 0x2D, 0xED, 0x0E, 0x8A, 0x80, 0x46, 0x5F, 0xF0 } },
    { "ArmorLayer::getArmorLocation", 0x006C6942u, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x4F, 0xD1, 0xB0, 0x49, 0xF6, 0x08, 0x10, 0xC8, 0xF2 } },
    { "UILayer::render", 0x00619B2Cu, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x89, 0xB0, 0x49, 0xF6, 0x08, 0x14, 0xC8, 0xF2 } },
    { "FJ_Hud::SetBossBarCount", 0x00501FEAu, 0, 12, 0x0FFFu, { 0x70, 0xB5, 0x05, 0x1C, 0x0E, 0x1C, 0xC5, 0xF8, 0xA4, 0x63, 0x05, 0x2E } },
    { "Item::registerItem", 0x002244E4u, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x4F, 0xAD, 0xB0, 0x49, 0xF6, 0x08, 0x13, 0xC8, 0xF2 } },
    { "ITEM_VTABLE", 0x00D21F00u, 1, 8, 0x00FFu, { 0xAD, 0x39, 0x22, 0x00, 0xFF, 0x3A, 0x22, 0x00 } },
    { "ResourceLocation::ResourceLocation", 0x00810706u, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x8B, 0xB0, 0x49, 0xF6, 0x08, 0x12, 0xC8, 0xF2 } },
    { "TextureAtlas::addIcon", 0x0089A2F8u, 0, 12, 0x0FFFu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x2D, 0xED, 0x02, 0x8A, 0x81, 0xB0, 0x9A, 0x46 } },
    { "TextureAtlas::loadUVs", 0x0089B47Au, 0, 12, 0x03FFu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x2D, 0xED, 0x04, 0x8A, 0xB9, 0xB0, 0x49, 0xF6 } },
    { "MinecraftWorld_RunStaticCtors", 0x002C904Au, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x4F, 0xA9, 0xB0, 0x49, 0xF6, 0x08, 0x1B, 0xC8, 0xF2 } },
    { "LocalPlayer::tick", 0x007E2746u, 0, 12, 0x03FFu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x2D, 0xED, 0x0C, 0x8A, 0x9F, 0xB0, 0x49, 0xF6 } },
    { "Player::tick", 0x0032FE14u, 0, 12, 0x0FFFu, { 0x2D, 0xE9, 0xF0, 0x4F, 0x2D, 0xED, 0x0A, 0x8A, 0xAD, 0xF5, 0x39, 0x7D } },
    { "LivingEntity::tick", 0x00289684u, 0, 12, 0x00FFu, { 0xF0, 0xB5, 0x2D, 0xED, 0x08, 0x8A, 0x85, 0xB0, 0x49, 0xF6, 0x08, 0x17 } },
    { "Item::staticCtor", 0x0025475Eu, 0, 12, 0x003Fu, { 0x2D, 0xE9, 0xF0, 0x4F, 0xB7, 0xB0, 0x49, 0xF6, 0x08, 0x10, 0xC8, 0xF2 } },
};

int zerom_verify_50974E2C(const uint8_t *text_base)
{
    unsigned i, k;
    for (i = 0; i < ZEROM_SYMS_50974E2C_COUNT; i++) {
        const zerom_sym_t *s = &zerom_syms_50974E2C[i];
        if (s->kind == 1) {
            for (k = 0; k + 4 <= s->len; k += 4) {
                const uint8_t *p = text_base + s->offset + k;
                uint32_t v = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
                uint32_t want = (uint32_t)s->bytes[k] | ((uint32_t)s->bytes[k + 1] << 8) | ((uint32_t)s->bytes[k + 2] << 16) | ((uint32_t)s->bytes[k + 3] << 24);
                if (v - (uint32_t)(uintptr_t)text_base != want)
                    return (int)i + 1;
            }
            continue;
        }
        for (k = 0; k < s->len; k++)
            if (((s->mask >> k) & 1u) && text_base[s->offset + k] != s->bytes[k])
                return (int)i + 1;
    }
    return 0;
}
#endif /* ZEROM_OFFSETS_IMPLEMENTATION */
