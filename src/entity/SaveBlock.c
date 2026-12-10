#include "common.h"
#include "vars_access.h"
#include "fio.h"
#include "entity.h"
#include "ld_addrs.h"
#include "message_ids.h"
#include "assets/entities.h"
#include "assets/pal_languages.h"
#include "port/lang/GameLanguage.h"
#include "Engine.h"

extern EntityScript Entity_SaveBlock_ScriptResume;

BSS bool SaveBlockTutorialPrinterClosed;
BSS bool SaveBlockResultPrinterClosed;
BSS MessagePrintState* SaveBlockTutorialPrinter;
BSS MessagePrintState* SaveBlockResultPrinter;

// The PAL save block's Spanish "G" (Guardar), drawn where the other languages
// draw the "S": pmret/papermario's Entity_SaveBlock_RenderLetterG, which is the
// "S" letter's display list with the "G" image (IA8 64x32). Its geometry is the
// "S" letter's vertices (vtx_6C0, then vtx_880), so it is drawn here with them.
static const ALIGN_ASSET(2) char SaveBlockLetterVertices[] = "__OTR__entities/SaveBlock/vtx_6C0";
static const ALIGN_ASSET(2) char SaveBlockLetterEdgeVertices[] = "__OTR__entities/SaveBlock/vtx_880";

static void save_block_draw_letter_g(Gfx** gfxPos) {
    Vtx* vertices = (Vtx*) LOAD_ASSET(SaveBlockLetterVertices);
    Vtx* edgeVertices = (Vtx*) LOAD_ASSET(SaveBlockLetterEdgeVertices);
    Gfx* gfx = *gfxPos;

    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);
    gDPSetTextureLUT(gfx++, G_TT_NONE);
    gSPTexture(gfx++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPSetCombineMode(gfx++, G_CC_MODULATEIA, G_CC_MODULATEIA);
    gDPSetTextureDetail(gfx++, G_TD_CLAMP);
    gDPSetTextureLOD(gfx++, G_TL_TILE);
    gDPLoadTextureBlock(gfx++, es_entity_model_SaveBlock_letterG_png, G_IM_FMT_IA, G_IM_SIZ_8b, 64, 32, 0,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, 6, 5, G_TX_NOLOD, G_TX_NOLOD);
    gDPSetTexturePersp(gfx++, G_TP_PERSP);
    gDPSetTextureFilter(gfx++, G_TF_BILERP);
    gSPClearGeometryMode(gfx++, G_LIGHTING);
    gSPSetGeometryMode(gfx++, G_CULL_BACK | G_SHADING_SMOOTH);
    gSPVertex(gfx++, vertices, 31, 0);
    gSP2Triangles(gfx++, 0, 1, 2, 0, 0, 2, 3, 0);
    gSP2Triangles(gfx++, 4, 5, 0, 0, 4, 0, 3, 0);
    gSP2Triangles(gfx++, 2, 6, 7, 0, 2, 7, 3, 0);
    gSP2Triangles(gfx++, 8, 4, 3, 0, 8, 3, 7, 0);
    gSP2Triangles(gfx++, 9, 10, 11, 0, 9, 11, 12, 0);
    gSP2Triangles(gfx++, 13, 14, 9, 0, 13, 9, 12, 0);
    gSP2Triangles(gfx++, 12, 11, 15, 0, 12, 15, 16, 0);
    gSP2Triangles(gfx++, 17, 13, 12, 0, 17, 12, 16, 0);
    gSP2Triangles(gfx++, 18, 19, 20, 0, 18, 20, 21, 0);
    gSP2Triangles(gfx++, 20, 22, 23, 0, 20, 23, 21, 0);
    gSP2Triangles(gfx++, 24, 25, 21, 0, 24, 21, 23, 0);
    gSP2Triangles(gfx++, 25, 26, 18, 0, 25, 18, 21, 0);
    gSP2Triangles(gfx++, 27, 28, 29, 0, 27, 29, 30, 0);
    gSPVertex(gfx++, edgeVertices, 8, 0);
    gSP2Triangles(gfx++, 0, 3, 4, 0, 0, 4, 1, 0);
    gSP2Triangles(gfx++, 4, 6, 5, 0, 4, 5, 1, 0);
    gSP2Triangles(gfx++, 5, 7, 2, 0, 5, 2, 1, 0);
    *gfxPos = gfx;
}

void entity_SaveBlock_setupGfx(s32 index) {
    Gfx* gfxPos = gMainGfxPos;
    Entity* entity = get_entity_by_index(index);
    SaveBlockData* blockData = entity->dataBuf.saveBlock;
    s32 alpha = 128;
    Matrix4f sp18;
    Matrix4f sp58;

    guMtxL2F(sp18, (Mtx*) LOAD_ASSET(Entity_SaveBlock_Mtx));
    sp18[3][1] += 12.5f;
    guRotateF(sp58, blockData->angle, 0.0f, 1.0f, 0.0f);
    guMtxCatF(sp58, sp18, sp58);
    guMtxF2L(sp58, &gDisplayContext->matrixStack[gMatrixListPos]);

    gSPMatrix(gfxPos++, &gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);
    gDPSetRenderMode(gfxPos++, G_RM_ZB_CLD_SURF, G_RM_ZB_CLD_SURF2);
    gDPSetCombineMode(gfxPos++, PM_CC_01, PM_CC_02);
    gDPSetPrimColor(gfxPos++, 0, 0, 0, 0, 0, alpha);
    // Port fix: only draw the star in the rotating block.
    // On N64, RenderContent drew everything rotating and the static block overwrote via z-buffer,
    // but the port's z-buffer doesn't support same-depth overdraw with XLU modes.
    gSPDisplayList(gfxPos++, Entity_SaveBlock_RenderStar);
    gSPPopMatrix(gfxPos++, G_MTX_MODELVIEW);

    guMtxL2F(sp58, (Mtx*) LOAD_ASSET(Entity_SaveBlock_Mtx));
    sp58[3][1] += 12.5f;
    gDPPipeSync(gfxPos++);
    guMtxF2L(sp58, &gDisplayContext->matrixStack[gMatrixListPos]);

    gSPMatrix(gfxPos++, &gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);
    gDPSetRenderMode(gfxPos++, G_RM_AA_XLU_SURF | Z_CMP, G_RM_AA_XLU_SURF2 | Z_CMP);
    gDPSetCombineMode(gfxPos++, PM_CC_01, PM_CC_02);
    gDPSetPrimColor(gfxPos++, 0, 0, 0, 0, 0, alpha);
    // Static block: block edges + S letter
    gSPDisplayList(gfxPos++, Entity_SaveBlock_RenderBlock);
    if (GameLanguage_PalImageLanguage() == LANGUAGE_ES) {
        save_block_draw_letter_g(&gfxPos);
    } else {
        gSPDisplayList(gfxPos++, Entity_SaveBlock_RenderLetterS);
    }
    gSPPopMatrix(gfxPos++, G_MTX_MODELVIEW);

    gMainGfxPos = gfxPos;
}

void entity_SaveBlock_idle(Entity* entity) {
    SaveBlockData* data;

    data = entity->dataBuf.saveBlock;
    data->angle = clamp_angle(data->angle + 6);
    entity_base_block_idle(entity);
}

void entity_SaveBlock_pause_game(void) {
    set_time_freeze_mode(TIME_FREEZE_PARTIAL);
    disable_player_input();
    gPlayerStatusPtr->curSpeed = 0.0f;
}

void entity_SaveBlock_resume_game(void) {
    set_time_freeze_mode(TIME_FREEZE_NONE);
    enable_player_input();
}

void entity_SaveBlock_save_data(void) {
    gGameStatusPtr->savedPos.x = gPlayerStatusPtr->pos.x;
    gGameStatusPtr->savedPos.y = gPlayerStatusPtr->pos.y;
    gGameStatusPtr->savedPos.z = gPlayerStatusPtr->pos.z;
    fio_save_game(gGameStatusPtr->saveSlot);
}

void entity_SaveBlock_show_tutorial_message(Entity* entity) {
    if (!get_global_flag(GF_Tutorial_SaveBlock)) {
        SaveBlockTutorialPrinterClosed = false;
        msg_get_printer_for_msg(MSG_Menus_Tutorial_SaveBlock, &SaveBlockTutorialPrinterClosed);
        set_global_flag(GF_Tutorial_SaveBlock);
        return;
    }

    exec_entity_commandlist(entity);
    exec_entity_commandlist(entity);
}

void entity_SaveBlock_wait_for_close_tutorial(Entity* entity) {
    if (SaveBlockTutorialPrinterClosed) {
        exec_entity_commandlist(entity);
    }
}

void entity_SaveBlock_show_choice_message(void) {
    SaveBlockTutorialPrinterClosed = false;
    SaveBlockResultPrinterClosed = false;
    SaveBlockResultPrinter = msg_get_printer_for_msg(MSG_Menus_SavePrompt, &SaveBlockResultPrinterClosed);
    SaveBlockTutorialPrinter = msg_get_printer_for_msg(MSG_Choice_000A, &SaveBlockTutorialPrinterClosed);
}

void entity_SaveBlock_show_result_message(void) {
    msg_printer_load_msg(MSG_Menus_SaveComplete, SaveBlockResultPrinter);
    sfx_play_sound(SOUND_SAVE_CONFIRM);
}

void entity_SaveBlock_wait_for_close_result(Entity* entity) {
    if (SaveBlockResultPrinterClosed) {
        exec_entity_commandlist(entity);
    }
}

void entity_SaveBlock_wait_for_close_choice(Entity* entity) {
    if (SaveBlockTutorialPrinterClosed) {
        if (SaveBlockTutorialPrinter->curOption == 1) {
            set_entity_commandlist(entity, Entity_SaveBlock_ScriptResume);
        } else {
            exec_entity_commandlist(entity);
        }
        close_message(SaveBlockResultPrinter);
    }
}

void entity_SaveBlock_init(Entity* entity) {
    SaveBlockData* data = entity->dataBuf.saveBlock;

    entity_base_block_init(entity);
    entity->renderSetupFunc = entity_SaveBlock_setupGfx;
    data->angle = 8;
}

EntityScript Entity_SaveBlock_Script = {
    es_SetCallback(entity_SaveBlock_idle, 0)
    es_PlaySound(SOUND_HIT_BLOCK)
    es_Call(entity_SaveBlock_pause_game)
    es_Call(entity_block_hit_init_scale)
    es_SetCallback(entity_block_hit_animate_scale, 6)
    es_SetCallback(nullptr, 2)
    es_Call(entity_SaveBlock_show_tutorial_message)
    es_SetCallback(entity_SaveBlock_wait_for_close_tutorial, 0)
    es_SetCallback(nullptr, 14)
    es_Call(entity_SaveBlock_show_choice_message)
    es_SetCallback(entity_SaveBlock_wait_for_close_choice, 0)
    es_Call(entity_SaveBlock_save_data)
    es_Call(entity_SaveBlock_show_result_message)
    es_SetCallback(entity_SaveBlock_wait_for_close_result, 0)
    es_Call(entity_SaveBlock_resume_game)
    es_SetCallback(nullptr, 12)
    es_Restart
    es_End
};

EntityScript Entity_SaveBlock_ScriptResume = {
    es_Call(entity_SaveBlock_resume_game)
    es_SetCallback(nullptr, 2)
    es_Jump(Entity_SaveBlock_Script)
    es_End
};

extern Gfx Entity_RenderNone[];

EntityModelScript Entity_SaveBlock_RenderScript = STANDARD_ENTITY_MODEL_SCRIPT(Entity_RenderNone, RENDER_MODE_SURFACE_XLU_LAYER3);

EntityBlueprint Entity_SavePoint = {
    .flags = ENTITY_FLAG_4000 | ENTITY_FLAG_FIXED_SHADOW_SIZE,
    .typeDataSize = sizeof(SaveBlockData),
    .renderCommandList = Entity_SaveBlock_RenderScript,
    .modelAnimationNodes = 0,
    .fpInit = entity_SaveBlock_init,
    .updateEntityScript = Entity_SaveBlock_Script,
    .fpHandleCollision = entity_block_handle_collision,
    { .dma = ENTITY_ROM(SaveBlock) },
    .entityType = ENTITY_TYPE_SAVE_POINT,
    .aabbSize = { 25, 25, 25 }
};
