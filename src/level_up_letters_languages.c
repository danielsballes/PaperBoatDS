#include "common.h"
#include "entity.h"
#include "assets/pal_languages.h"
#include "port/lang/GameLanguage.h"
#include "port/patches/Patches.h"

// The big PAL "Level up!" letters in French ("NIVEAU SUPERIEUR!") and Spanish
// ("SUBES NIVEL!"), after pmret/papermario's level_up_letters_fr.c and _es.c.
// German uses the English letters (EMS_level_up), as the PAL ROM does.
//
// Each syllable is a textured pair of quads with its own vertices. Its display
// list repeats the PAL one: the load display list (same modes in every language,
// decoded from the ROM: IA8 64x64, clamp, masks 6/6; the French "PE" is IA16
// 64x32, masks 6/5) and the draw display list (lights, 1-cycle XLU, 8 vertices,
// 4 triangles). They are self-contained because a static display list can't
// call another one by its asset path.

static Lights1 LevelUpLettersLights = gdSPDefLights1(0, 0, 0, 0, 0, 0, 0, 0, 0);

#define LEVEL_UP_LETTER_GFX_BEGIN                                                                         \
    gsSPSetLights1(LevelUpLettersLights), gsDPPipeSync(), gsDPSetCycleType(G_CYC_1CYCLE),                 \
        gsDPSetRenderMode(G_RM_XLU_SURF, G_RM_XLU_SURF2), gsDPSetTextureLUT(G_TT_NONE),                   \
        gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),                                            \
        gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA), gsDPSetTextureDetail(G_TD_CLAMP),       \
        gsDPSetTextureLOD(G_TL_TILE)

#define LEVEL_UP_LETTER_GFX_END(vertices)                                                                 \
    gsDPSetTexturePersp(G_TP_PERSP), gsDPSetTextureFilter(G_TF_BILERP), gsSPClearGeometryMode(G_LIGHTING), \
        gsSPSetGeometryMode(G_CULL_BACK | G_SHADING_SMOOTH), gsSPVertex(vertices, 8, 0),                  \
        gsSP2Triangles(0, 1, 2, 0, 0, 2, 3, 0), gsSP2Triangles(4, 5, 6, 0, 4, 6, 7, 0), gsSPEndDisplayList()

// An IA8 64x64 syllable.
#define LEVEL_UP_LETTER_GFX(image, vertices)                                                              \
    {                                                                                                     \
        LEVEL_UP_LETTER_GFX_BEGIN,                                                                        \
        gsDPLoadTextureBlock(image, G_IM_FMT_IA, G_IM_SIZ_8b, 64, 64, 0, G_TX_CLAMP, G_TX_CLAMP, 6, 6,    \
                             G_TX_NOLOD, G_TX_NOLOD),                                                     \
        LEVEL_UP_LETTER_GFX_END(vertices),                                                                \
    }

static Gfx LevelUpLetterGfx_fr_NI[] = LEVEL_UP_LETTER_GFX(fr_level_up_big_NI_png, fr_level_up_draw_NI_vtx);
static Gfx LevelUpLetterGfx_fr_VE[] = LEVEL_UP_LETTER_GFX(fr_level_up_big_VE_png, fr_level_up_draw_VE_vtx);
static Gfx LevelUpLetterGfx_fr_AU[] = LEVEL_UP_LETTER_GFX(fr_level_up_big_AU_png, fr_level_up_draw_AU_vtx);
static Gfx LevelUpLetterGfx_fr_SU[] = LEVEL_UP_LETTER_GFX(fr_level_up_big_SU_png, fr_level_up_draw_SU_vtx);
static Gfx LevelUpLetterGfx_fr_PE[] = {
    LEVEL_UP_LETTER_GFX_BEGIN,
    gsDPLoadTextureBlock(fr_level_up_big_PE_png, G_IM_FMT_IA, G_IM_SIZ_16b, 64, 32, 0, G_TX_CLAMP, G_TX_CLAMP, 6, 5,
                         G_TX_NOLOD, G_TX_NOLOD),
    LEVEL_UP_LETTER_GFX_END(fr_level_up_draw_PE_vtx),
};
static Gfx LevelUpLetterGfx_fr_RI[] = LEVEL_UP_LETTER_GFX(fr_level_up_big_RI_png, fr_level_up_draw_RI_vtx);
static Gfx LevelUpLetterGfx_fr_EU[] = LEVEL_UP_LETTER_GFX(fr_level_up_big_EU_png, fr_level_up_draw_EU_vtx);
static Gfx LevelUpLetterGfx_fr_R[] =
    LEVEL_UP_LETTER_GFX(fr_level_up_big_R_exclamation_mark_png, fr_level_up_draw_R_exclamation_mark_vtx);

static Gfx LevelUpLetterGfx_es_UB[] = LEVEL_UP_LETTER_GFX(es_level_up_big_UB_png, es_level_up_draw_UB_vtx);
static Gfx LevelUpLetterGfx_es_ES[] = LEVEL_UP_LETTER_GFX(es_level_up_big_ES_png, es_level_up_draw_ES_vtx);
static Gfx LevelUpLetterGfx_es_UN[] = LEVEL_UP_LETTER_GFX(es_level_up_big_UN_png, es_level_up_draw_UN_vtx);
static Gfx LevelUpLetterGfx_es_S[] =
    LEVEL_UP_LETTER_GFX(es_level_up_big_inverted_excl_mark_S_png, es_level_up_draw_inverted_excl_mark_S_vtx);
static Gfx LevelUpLetterGfx_es_NI[] = LEVEL_UP_LETTER_GFX(es_level_up_big_NI_png, es_level_up_draw_NI_vtx);
static Gfx LevelUpLetterGfx_es_L[] =
    LEVEL_UP_LETTER_GFX(es_level_up_big_L_exclamation_mark_png, es_level_up_draw_L_exclamation_mark_vtx);
static Gfx LevelUpLetterGfx_es_VE[] = LEVEL_UP_LETTER_GFX(es_level_up_big_VE_png, es_level_up_draw_VE_vtx);

// The syllables in the PAL drawing order.
static Gfx LevelUpLettersGfx_fr[] = {
    gsSPSetLights1(LevelUpLettersLights),
    gsSPDisplayList(LevelUpLetterGfx_fr_NI),
    gsSPDisplayList(LevelUpLetterGfx_fr_VE),
    gsSPDisplayList(LevelUpLetterGfx_fr_AU),
    gsSPDisplayList(LevelUpLetterGfx_fr_SU),
    gsSPDisplayList(LevelUpLetterGfx_fr_PE),
    gsSPDisplayList(LevelUpLetterGfx_fr_RI),
    gsSPDisplayList(LevelUpLetterGfx_fr_EU),
    gsSPDisplayList(LevelUpLetterGfx_fr_R),
    gsSPEndDisplayList(),
};

static Gfx LevelUpLettersGfx_es[] = {
    gsSPSetLights1(LevelUpLettersLights),
    gsSPDisplayList(LevelUpLetterGfx_es_UB),
    gsSPDisplayList(LevelUpLetterGfx_es_ES),
    gsSPDisplayList(LevelUpLetterGfx_es_UN),
    gsSPDisplayList(LevelUpLetterGfx_es_S),
    gsSPDisplayList(LevelUpLetterGfx_es_NI),
    gsSPDisplayList(LevelUpLetterGfx_es_L),
    gsSPDisplayList(LevelUpLetterGfx_es_VE),
    gsSPEndDisplayList(),
};

EntityModelScript EMS_level_up_fr = STANDARD_ENTITY_MODEL_SCRIPT(LevelUpLettersGfx_fr, RENDER_MODE_CLOUD_NO_ZCMP);
EntityModelScript EMS_level_up_es = STANDARD_ENTITY_MODEL_SCRIPT(LevelUpLettersGfx_es, RENDER_MODE_CLOUD_NO_ZCMP);

extern EntityModelScript EMS_level_up;

// The "Level up!" letters' model in the language of the PAL images
// (GameLanguage_PalImageLanguage): French and Spanish have their own, English and
// German share the English one.
EntityModelScript* level_up_letters_model(void) {
    static b32 sVerticesResolved = false;
    s32 language = GameLanguage_PalImageLanguage();

    if (language != LANGUAGE_FR && language != LANGUAGE_ES) {
        return &EMS_level_up;
    }
    if (!sVerticesResolved) {
        // Turn the vertices' asset paths into their data, once; the walk follows
        // the sub-display lists.
        port_patch_dl(LevelUpLettersGfx_fr);
        port_patch_dl(LevelUpLettersGfx_es);
        sVerticesResolved = true;
    }
    return language == LANGUAGE_FR ? &EMS_level_up_fr : &EMS_level_up_es;
}
