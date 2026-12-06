#include "global.h"
#include "battle.h"
#include "battle_interface.h"
#include "decompress.h"
#include "graphics.h"
#include "mp.h"
#include "palette.h"
#include "sprite.h"

// MP system: the battle MP bar.
//
// A blue bar labelled "MP" that sits just under the player's healthbox in single battles.
// It is its own sprite that follows the healthbox's HP bar sprite around (position, visibility and
// priority), and redraws itself whenever the battler's MP changes, so no other battle code needs to
// tell it when to update. It is kept out of battle_interface.c so updates to that file merge cleanly.

#define TAG_MPBAR_TILE 0xD708
#define TAG_MPBAR_PAL  0xD70D

#define MP_BAR_Y_OFFSET   22 // Pixels below the HP bar; puts the bar right under the healthbox.
#define MP_BAR_FILL_TILES 6
#define MP_BAR_PIXELS     (MP_BAR_FILL_TILES * 8)

// Must match battle_interface.c's healthbox sprite data fields.
#define hMain_HealthBarSpriteId data[5]
#define hMain_Battler           data[6]

// Data fields for the MP bar sprite.
#define sHealthboxSpriteId data[0]
#define sDrawnPixels       data[1]

// HP bar fill tiles in gHealthboxElementsGfxTable: 9 tiles showing 0 to 8 filled pixels.
// The MP bar uses the green ones; its palette turns green into blue.
#define HEALTHBOX_GFX_HP_BAR_GREEN 3

// Tiles: [M][P] label, then the fill tiles, then the right end cap.
#define MP_BAR_TILE_LABEL 0
#define MP_BAR_TILE_FILL  2
#define MP_BAR_TILE_CAP   (MP_BAR_TILE_FILL + MP_BAR_FILL_TILES)
#define MP_BAR_NUM_TILES  (MP_BAR_TILE_CAP + 1)

static void SpriteCB_MPBar(struct Sprite *sprite);

static const u32 sMPBarLabelGfx[] = INCGFX_U32("graphics/battle_interface/mpbar_label.png", ".4bpp");
static const u16 sMPBarPal[] = INCGFX_U16("graphics/battle_interface/mpbar.pal", ".gbapal");

static const struct CompressedSpriteSheet sSpriteSheet_MPBar = {gBlankGfxCompressed, MP_BAR_NUM_TILES * TILE_SIZE_4BPP, TAG_MPBAR_TILE};
static const struct SpritePalette sSpritePalette_MPBar = {sMPBarPal, TAG_MPBAR_PAL};

static const struct OamData sOamData_MPBar =
{
    .affineMode = ST_OAM_AFFINE_OFF,
    .objMode = ST_OAM_OBJ_NORMAL,
    .bpp = ST_OAM_4BPP,
    .shape = SPRITE_SHAPE(32x8),
    .size = SPRITE_SIZE(32x8),
    .priority = 1,
};

/*  v-- Origin
[0  +  ][1     ][2]   64x8 + 8x8
*/
static const struct Subsprite sMPBar_Subsprites[] =
{
    {
        .x = -16,
        .y = 0,
        .shape = SPRITE_SHAPE(32x8),
        .size = SPRITE_SIZE(32x8),
        .tileOffset = 0,
        .priority = 1
    },
    {
        .x = 16,
        .y = 0,
        .shape = SPRITE_SHAPE(32x8),
        .size = SPRITE_SIZE(32x8),
        .tileOffset = 4,
        .priority = 1
    },
    {
        .x = 48,
        .y = 0,
        .shape = SPRITE_SHAPE(8x8),
        .size = SPRITE_SIZE(8x8),
        .tileOffset = MP_BAR_TILE_CAP,
        .priority = 1
    },
};

static const struct SubspriteTable sMPBar_SubspriteTable = {ARRAY_COUNT(sMPBar_Subsprites), sMPBar_Subsprites};

static const struct SpriteTemplate sSpriteTemplate_MPBar =
{
    .tileTag = TAG_MPBAR_TILE,
    .paletteTag = TAG_MPBAR_PAL,
    .oam = &sOamData_MPBar,
    .anims = gDummySpriteAnimTable,
    .images = NULL,
    .affineAnims = gDummySpriteAffineAnimTable,
    .callback = SpriteCB_MPBar,
};

void CreateBattlerMPBar(enum BattlerId battler, u8 healthboxSpriteId)
{
    u8 spriteId;
    struct Sprite *sprite;
    u32 tileBase;

    // Only the player's Pokémon get an MP bar, and only with the singles healthbox layout.
    if (!IsOnPlayerSide(battler) || GetBattlerCoordsIndex(battler) != BATTLE_COORDS_SINGLES)
        return;

    if (GetSpriteTileStartByTag(TAG_MPBAR_TILE) == 0xFFFF)
        LoadCompressedSpriteSheet(&sSpriteSheet_MPBar);
    LoadSpritePalette(&sSpritePalette_MPBar);

    spriteId = CreateSpriteAtEnd(&sSpriteTemplate_MPBar, 0, 0, 0);
    if (spriteId == MAX_SPRITES)
        return;

    sprite = &gSprites[spriteId];
    SetSubspriteTables(sprite, &sMPBar_SubspriteTable);
    sprite->subspriteMode = SUBSPRITES_IGNORE_PRIORITY;
    sprite->invisible = TRUE;
    sprite->sHealthboxSpriteId = healthboxSpriteId;
    sprite->sDrawnPixels = -1;

    tileBase = OBJ_VRAM0 + sprite->oam.tileNum * TILE_SIZE_4BPP;
    CpuCopy32(sMPBarLabelGfx, (void *)(tileBase + MP_BAR_TILE_LABEL * TILE_SIZE_4BPP), 2 * TILE_SIZE_4BPP);
    CpuCopy32((const u8 *)sMPBarLabelGfx + 2 * TILE_SIZE_4BPP, (void *)(tileBase + MP_BAR_TILE_CAP * TILE_SIZE_4BPP), TILE_SIZE_4BPP);
}

static s32 GetMPBarFilledPixels(enum BattlerId battler)
{
    u32 mp = gBattleMons[battler].mp;
    u32 maxMP = gBattleMons[battler].maxMP;
    u32 pixels;

    if (maxMP == 0 || mp == 0)
        return 0;
    if (mp >= maxMP)
        return MP_BAR_PIXELS;

    pixels = (mp * MP_BAR_PIXELS) / maxMP;
    if (pixels == 0)
        pixels = 1; // Show a sliver while there is any MP left.
    return pixels;
}

static void DrawMPBar(struct Sprite *sprite, s32 filledPixels)
{
    u32 tileBase = OBJ_VRAM0 + (sprite->oam.tileNum + MP_BAR_TILE_FILL) * TILE_SIZE_4BPP;
    s32 i, tilePixels;

    for (i = 0; i < MP_BAR_FILL_TILES; i++)
    {
        tilePixels = filledPixels - i * 8;
        if (tilePixels < 0)
            tilePixels = 0;
        else if (tilePixels > 8)
            tilePixels = 8;
        const void *src = gHealthboxElementsGfxTable[HEALTHBOX_GFX_HP_BAR_GREEN + tilePixels];
        CpuCopy32(src, (void *)(tileBase + i * TILE_SIZE_4BPP), TILE_SIZE_4BPP);
    }
}

static void SpriteCB_MPBar(struct Sprite *sprite)
{
    struct Sprite *healthbox = &gSprites[sprite->sHealthboxSpriteId];
    struct Sprite *healthbar = &gSprites[healthbox->hMain_HealthBarSpriteId];
    enum BattlerId battler = healthbox->hMain_Battler;
    s32 filledPixels;

    sprite->x = healthbar->x;
    sprite->y = healthbar->y + MP_BAR_Y_OFFSET;
    sprite->x2 = healthbar->x2;
    sprite->y2 = healthbar->y2;
    sprite->invisible = healthbar->invisible;
    sprite->oam.priority = healthbar->oam.priority;

    filledPixels = GetMPBarFilledPixels(battler);
    if (filledPixels != sprite->sDrawnPixels)
    {
        DrawMPBar(sprite, filledPixels);
        sprite->sDrawnPixels = filledPixels;
    }
}
