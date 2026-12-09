#include "mgm_02.h"
#include "port/lang/GameLanguage.h"

// With the PAL ROM, as in the PAL game, there is no tattle during the game.
s32 N(get_tattle)(void) {
    s32 msgID = MSG_MapTattle_mgm_02;
    if (GameLanguage_IsPalRom() && N(GameInProgress) != 0) {
        msgID = MSG_NONE;
    }
    return msgID;
}

EntryList N(Entrances) = {
    [mgm_02_ENTRY_0]    { -300.0,  200.0,  200.0,   90.0 },
};

MapSettings N(settings) = {
    .main = &N(EVS_Main),
    .entryList = &N(Entrances),
    .entryCount = ENTRY_COUNT(N(Entrances)),
    .tattle = { .get = &N(get_tattle) },
};
