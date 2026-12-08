#include "common.h"
#include "entity.h"
#include "assets/misc/starpoint.h"
#include "assets/pal_languages.h"
#include "port/lang/GameLanguage.h"
#include "port/patches/Patches.h"

// The PAL "Star Point!" / "Star Points!" labels shown after a battle, in German,
// French and Spanish (pmret/papermario's starpoint_de.c, _fr.c and _es.c).
//
// In the PAL ROM their display lists and geometry are the same in every
// language; only the image changes. So each one repeats the English label's
// display list (misc/starpoint/render_starpoint and load_starpoint: same modes,
// same texture settings) with the language's image, and draws the English
// vertices. The display lists are self-contained because a static display list
// can't call another one by its asset path.

static Lights1 StarpointPalLights = gdSPDefLights1(0, 0, 0, 0, 0, 0, 0, 0, 0);

#define STARPOINT_PAL_LABEL_GFX(image, vertices)                                                          \
    {                                                                                                     \
        gsSPSetLights1(StarpointPalLights),                                                               \
        gsDPPipeSync(),                                                                                   \
        gsDPSetCycleType(G_CYC_1CYCLE),                                                                   \
        gsDPSetRenderMode(G_RM_XLU_SURF, G_RM_XLU_SURF2),                                                 \
        gsDPSetTextureLUT(G_TT_NONE),                                                                     \
        gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),                                            \
        gsDPSetCombineMode(G_CC_MODULATERGBA, G_CC_MODULATERGBA),                                         \
        gsDPSetTextureDetail(G_TD_CLAMP),                                                                 \
        gsDPSetTextureLOD(G_TL_TILE),                                                                     \
        gsDPLoadTextureBlock(image, G_IM_FMT_IA, G_IM_SIZ_8b, 128, 32, 0, G_TX_CLAMP, G_TX_CLAMP, 7, 5,  \
                             G_TX_NOLOD, G_TX_NOLOD),                                                     \
        gsDPSetTexturePersp(G_TP_PERSP),                                                                  \
        gsDPSetTextureFilter(G_TF_BILERP),                                                                \
        gsSPClearGeometryMode(G_LIGHTING),                                                                \
        gsSPSetGeometryMode(G_CULL_BACK | G_SHADING_SMOOTH),                                              \
        gsSPVertex(vertices, 4, 0),                                                                       \
        gsSP2Triangles(0, 1, 2, 0, 0, 2, 3, 0),                                                           \
        gsSPEndDisplayList(),                                                                             \
    }

// English vertices: D_802A2090_7A9A30 (one star point), D_802A2198_7A9B38 (several).
static Gfx StarpointPalGfx_de[] = STARPOINT_PAL_LABEL_GFX(de_starpoint_starpoint_png, D_802A2090_7A9A30);
static Gfx StarpointsPalGfx_de[] = STARPOINT_PAL_LABEL_GFX(de_starpoint_starpoints_png, D_802A2198_7A9B38);
static Gfx StarpointPalGfx_fr[] = STARPOINT_PAL_LABEL_GFX(fr_starpoint_starpoint_png, D_802A2090_7A9A30);
static Gfx StarpointsPalGfx_fr[] = STARPOINT_PAL_LABEL_GFX(fr_starpoint_starpoints_png, D_802A2198_7A9B38);
static Gfx StarpointPalGfx_es[] = STARPOINT_PAL_LABEL_GFX(es_starpoint_starpoint_png, D_802A2090_7A9A30);
static Gfx StarpointsPalGfx_es[] = STARPOINT_PAL_LABEL_GFX(es_starpoint_starpoints_png, D_802A2198_7A9B38);

EntityModelScript EMS_starpoint_starpoint_de = STANDARD_ENTITY_MODEL_SCRIPT(StarpointPalGfx_de, RENDER_MODE_CLOUD_NO_ZCMP);
EntityModelScript EMS_starpoint_starpoints_de = STANDARD_ENTITY_MODEL_SCRIPT(StarpointsPalGfx_de, RENDER_MODE_CLOUD_NO_ZCMP);
EntityModelScript EMS_starpoint_starpoint_fr = STANDARD_ENTITY_MODEL_SCRIPT(StarpointPalGfx_fr, RENDER_MODE_CLOUD_NO_ZCMP);
EntityModelScript EMS_starpoint_starpoints_fr = STANDARD_ENTITY_MODEL_SCRIPT(StarpointsPalGfx_fr, RENDER_MODE_CLOUD_NO_ZCMP);
EntityModelScript EMS_starpoint_starpoint_es = STANDARD_ENTITY_MODEL_SCRIPT(StarpointPalGfx_es, RENDER_MODE_CLOUD_NO_ZCMP);
EntityModelScript EMS_starpoint_starpoints_es = STANDARD_ENTITY_MODEL_SCRIPT(StarpointsPalGfx_es, RENDER_MODE_CLOUD_NO_ZCMP);

extern EntityModelScript EMS_starpoint_starpoint;
extern EntityModelScript EMS_starpoint_starpoints;

// Each label's model per language (LANGUAGE_EN..ES).
static EntityModelScript* const StarpointLabelModels[][4] = {
    { &EMS_starpoint_starpoint, &EMS_starpoint_starpoint_de, &EMS_starpoint_starpoint_fr, &EMS_starpoint_starpoint_es },
    { &EMS_starpoint_starpoints, &EMS_starpoint_starpoints_de, &EMS_starpoint_starpoints_fr,
      &EMS_starpoint_starpoints_es },
};

// The model of the "Star Point!" (plural false) or "Star Points!" label in the
// language of the PAL images (GameLanguage_PalImageLanguage): English unless the
// PAL ROM shows another language.
EntityModelScript* starpoint_label_model(b32 plural) {
    static b32 sVerticesResolved = false;
    s32 language = GameLanguage_PalImageLanguage();

    if (language != LANGUAGE_EN && !sVerticesResolved) {
        // Turn the English vertices' asset paths into their data, once.
        port_patch_dl(StarpointPalGfx_de);
        port_patch_dl(StarpointsPalGfx_de);
        port_patch_dl(StarpointPalGfx_fr);
        port_patch_dl(StarpointsPalGfx_fr);
        port_patch_dl(StarpointPalGfx_es);
        port_patch_dl(StarpointsPalGfx_es);
        sVerticesResolved = true;
    }
    return StarpointLabelModels[plural ? 1 : 0][language];
}
