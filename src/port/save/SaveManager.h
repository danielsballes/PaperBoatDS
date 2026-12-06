#ifndef SAVE_MANAGER_H
#define SAVE_MANAGER_H
#include "ship/Context.h"
#include <string>

void SaveManager_Init();

// The folder of the loaded ROM's saves (saves/us/ or saves/pal/), with a
// trailing separator. Created, and legacy saves moved in, on first use.
std::string SaveManager_SaveDir();

#endif // SAVE_MANAGER_H
