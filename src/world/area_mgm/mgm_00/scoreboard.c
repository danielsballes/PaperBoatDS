#include "mgm_00.h"
#include "port/lang/GameLanguage.h"

#define MINIGAME_TYPE_JUMP      1
#define MINIGAME_TYPE_SMASH     2

#define FADE_IN_TIME  5
#define FADE_OUT_TIME 5

typedef enum RecordDisplayState {
    RECORD_START_SHOW       = 0,
    RECORD_STATE_FADE_IN    = 1,
    RECORD_STATE_VISIBLE    = 2,
    RECORD_START_HIDE       = 3,
    RECORD_STATE_FADE_OUT   = 4,
    RECORD_STATE_DONE       = 5
} RecordDisplayState;

typedef struct RecordDisplayData {
    /* 0x00 */ RecordDisplayState state;
    /* 0x04 */ s32 stateTimer;
    /* 0x08 */ s32 gameType;
    /* 0x0C */ s32 alpha;
    /* 0x10 */ s32 curAlpha;
    /* 0x14 */ s32 workerID;
} RecordDisplayData; /* size = 0x18 */

EvtScript N(D_80243C40_E123E0) = {
    Return
    End
};

// The PAL game sizes the record box per language and picks singular or plural
// unit labels; the US game uses one box and plural labels. With the PAL ROM the
// box follows the text language (English keeps the US size).
s32 N(RecordBox_Widths)[] = {
    230, 238, 234, 246,
};

s32 N(RecordBox_OffsetsX)[] = {
    45, 41, 43, 37,
};

// PAL-only section 0x08 messages: the singular "Coin" and "Time".
#define PAL_MSG_MGM_COIN 0x21
#define PAL_MSG_MGM_TIME 0x24

Gfx N(Gfx_RecordDisplay_Init)[] = {
    gsDPSetCycleType(G_CYC_1CYCLE),
    gsDPSetRenderMode(G_RM_XLU_SURF, G_RM_XLU_SURF2),
    gsDPSetCombineMode(G_CC_PRIMITIVE, G_CC_PRIMITIVE),
    gsDPSetColorDither(G_CD_DISABLE),
    gsDPSetAlphaDither(G_AD_DISABLE),
    gsDPSetCombineKey(G_CK_NONE),
    gsDPSetAlphaCompare(G_AC_NONE),
    gsDPNoOp(),
    gsSPEndDisplayList(),
};

// The unit label after a record: the US message, or the PAL singular when the
// PAL ROM shows a count of one.
static intptr_t N(record_unit_msg)(s32 count, s32 usMsg, s32 palSingular) {
    if (GameLanguage_IsPalRom() && count == 1) {
        u8* msg = GameLanguage_LoadPalMessage(0x08, palSingular);
        if (msg != nullptr) {
            return (intptr_t) msg;
        }
    }
    return usMsg;
}

void N(draw_record_display)(RecordDisplayData* data, s32 alpha) {
    s32 isPal = GameLanguage_IsPalRom();
    s32 language = GameLanguage_PalImageLanguage();
    s32 posX = N(RecordBox_OffsetsX)[language];
    s32 width = N(RecordBox_Widths)[language];
    // French has no unit labels; its numbers move right instead.
    s32 frenchOffset = language == LANGUAGE_FR ? 36 : 0;
    s32 numberX = posX + 174 + frenchOffset;
    s32 plays, total, record;
    s32 titleMsg, titleWidth;

    if (alpha > 0) {
        if (data->gameType == MINIGAME_TYPE_JUMP) {
            titleMsg = MSG_MGM_001C;
            titleWidth = isPal ? get_msg_width(titleMsg, 0) : 188;
            plays = gPlayerData.jumpGamePlays;
            total = gPlayerData.jumpGameTotal;
            record = gPlayerData.jumpGameRecord;
        } else {
            titleMsg = MSG_MGM_001D;
            titleWidth = isPal ? get_msg_width(titleMsg, 0) : 192;
            plays = gPlayerData.smashGamePlays;
            total = gPlayerData.smashGameTotal;
            record = gPlayerData.smashGameRecord;
        }

        gSPDisplayList(gMainGfxPos++, N(Gfx_RecordDisplay_Init));
        gDPSetPrimColor(gMainGfxPos++, 0, 0, 255, 0, 0, 0);
        gDPFillRectangle(gMainGfxPos++, posX - 1,         49, posX + width + 1,  51);
        gDPFillRectangle(gMainGfxPos++, posX - 1,         49, posX + 1,         133);
        gDPFillRectangle(gMainGfxPos++, posX + width,     49, posX + width + 1, 133);
        gDPFillRectangle(gMainGfxPos++, posX - 1,        132, posX + width + 1, 133);
        gDPPipeSync(gMainGfxPos++);
        gDPSetPrimColor(gMainGfxPos++, 0, 0, 16, 120, 24, alpha * 0.65);
        gDPFillRectangle(gMainGfxPos++, posX + 3, 53, posX + width - 3, 129);
        gDPPipeSync(gMainGfxPos++);
        msg_draw_frame(posX, 50, width, 82, MSG_STYLE_INSPECT, 0, 1, (s32)(alpha * 0.55), alpha); // cast needed if signature isn't present
        draw_msg(titleMsg, posX + (width - titleWidth) / 2, 57, alpha, MSG_PAL_TEAL, 0);
        draw_number(plays,  numberX, 78,  DRAW_NUMBER_CHARSET_THIN, MSG_PAL_WHITE, alpha, DRAW_NUMBER_STYLE_MONOSPACE | DRAW_NUMBER_STYLE_ALIGN_RIGHT);
        draw_number(total,  numberX, 93,  DRAW_NUMBER_CHARSET_THIN, MSG_PAL_WHITE, alpha, DRAW_NUMBER_STYLE_MONOSPACE | DRAW_NUMBER_STYLE_ALIGN_RIGHT);
        draw_number(record, numberX, 108, DRAW_NUMBER_CHARSET_THIN, MSG_PAL_WHITE, alpha, DRAW_NUMBER_STYLE_MONOSPACE | DRAW_NUMBER_STYLE_ALIGN_RIGHT);

        draw_msg(MSG_MGM_001E, posX + 13, 78,  alpha, MSG_PAL_WHITE, DRAW_MSG_STYLE_MENU);
        draw_msg(MSG_MGM_001F, posX + 13, 93,  alpha, MSG_PAL_WHITE, DRAW_MSG_STYLE_MENU);
        draw_msg(MSG_MGM_0020, posX + 13, 108, alpha, MSG_PAL_WHITE, DRAW_MSG_STYLE_MENU);
        if (language != LANGUAGE_FR) {
            s32 unitX = posX + 178 + frenchOffset;

            draw_msg(N(record_unit_msg)(plays, MSG_MGM_0023, PAL_MSG_MGM_TIME), unitX, 78, alpha, MSG_PAL_WHITE, DRAW_MSG_STYLE_MENU);
            draw_msg(N(record_unit_msg)(total, MSG_MGM_0021, PAL_MSG_MGM_COIN), unitX, 93, alpha, MSG_PAL_WHITE, DRAW_MSG_STYLE_MENU);
            draw_msg(N(record_unit_msg)(record, MSG_MGM_0021, PAL_MSG_MGM_COIN), unitX, 108, alpha, MSG_PAL_WHITE, DRAW_MSG_STYLE_MENU);
        }
    }
}

void N(animate_and_draw_record)(void* renderData) {
    RecordDisplayData* data = (RecordDisplayData*)evt_get_variable(nullptr, MV_RecordDisplayData);

    switch (data->state) {
        case RECORD_START_SHOW:
            data->stateTimer = 0;
            data->state = RECORD_STATE_FADE_IN;
            snd_start_sound(SOUND_APPROVE, 0, 0);
            // fallthrough
        case RECORD_STATE_FADE_IN:
            data->stateTimer++;
            data->alpha = update_lerp(EASING_LINEAR, 32.0f, 255.0f, data->stateTimer, FADE_IN_TIME);
            data->curAlpha = data->alpha;
            if (data->stateTimer >= FADE_IN_TIME) {
                data->state = RECORD_STATE_VISIBLE;
                data->alpha = 255;
                data->curAlpha = 255;
            }
            break;
        case RECORD_STATE_VISIBLE:
            data->alpha = 255;
            data->curAlpha = 255;
            if (gGameStatusPtr->curButtons[0] & (BUTTON_A | BUTTON_B)) {
                data->state = RECORD_START_HIDE;
            }
            if (data->state != RECORD_START_HIDE) {
                break;
            }
            // fallthrough
        case RECORD_START_HIDE:
            data->stateTimer = 0;
            data->state = RECORD_STATE_FADE_OUT;
            snd_start_sound(SOUND_MENU_BACK, 0, 0);
            // fallthrough
        case RECORD_STATE_FADE_OUT:
            data->stateTimer++;
            data->alpha = update_lerp(EASING_LINEAR, data->curAlpha, 0.0f, data->stateTimer, FADE_OUT_TIME);
            if (data->stateTimer >= FADE_OUT_TIME) {
                data->state = RECORD_STATE_DONE;
            }
            break;
        case RECORD_STATE_DONE:
            break;
    }
    N(draw_record_display)(data, data->alpha);
}

void N(work_draw_record)(void) {
    RenderTask task;

    task.renderMode = RENDER_MODE_CLOUD_NO_ZCMP;
    task.appendGfxArg = 0;
    task.appendGfx = &N(animate_and_draw_record);
    task.dist = 0;

    queue_render_task(&task);
}

API_CALLABLE(N(UpdateRecordDisplay)) {
    RecordDisplayData* data;
    Bytecode* args = script->ptrReadPos;
    s32 gameType = evt_get_variable(script, *args++);

    if (isInitialCall) {
        data = heap_malloc(sizeof(*data));
        script->functionTempPtr[0] = data;
        data->state = RECORD_START_SHOW;
        data->alpha = 255;
        data->workerID = create_worker_scene(nullptr, &N(work_draw_record));
        data->gameType = gameType;
        evt_set_variable(script, MV_RecordDisplayData, (Bytecode)data);
    }
    data = script->functionTempPtr[0];
    if (data->state == RECORD_STATE_DONE) {
        free_worker(data->workerID);
        heap_free(data);
        return ApiStatus_DONE1;
    }
    return ApiStatus_BLOCK;
}

EvtScript N(EVS_OnInteract_JumpRecords) = {
    Call(DisablePlayerInput, true)
    Call(DisablePlayerPhysics, true)
    Call(N(UpdateRecordDisplay), MINIGAME_TYPE_JUMP)
    Call(DisablePlayerInput, false)
    Call(DisablePlayerPhysics, false)
    Return
    End
};

EvtScript N(EVS_OnInteract_SmashRecords) = {
    Call(DisablePlayerInput, true)
    Call(DisablePlayerPhysics, true)
    Call(N(UpdateRecordDisplay), MINIGAME_TYPE_SMASH)
    Call(DisablePlayerInput, false)
    Call(DisablePlayerPhysics, false)
    Return
    End
};

EvtScript N(EVS_BindInteractTriggers) = {
    BindTrigger(Ref(N(EVS_OnInteract_JumpRecords)), TRIGGER_WALL_PRESS_A, COLLIDER_score1, 1, 0)
    BindTrigger(Ref(N(EVS_OnInteract_SmashRecords)), TRIGGER_WALL_PRESS_A, COLLIDER_score2, 1, 0)
    Return
    End
};
