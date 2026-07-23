#pragma once
#include <cstdint>

namespace render {

// Рентген-панель: воронка по шагам + сырьё первой сущности
struct Diag {
    int  entNonNull = 0;
    int  hpPos      = 0;
    int  alive      = 0;
    int  teamValid  = 0;
    int  notLocal   = 0;
    int  w2sOk      = 0;
    int  drawn      = 0;
    int  firstIdx   = -1;
    int  firstHealth = 0;
    int  firstTeam   = 0;
    int  firstLife   = 0;
    bool firstSceneNode = false;
    bool firstDormant   = false;
    float vm00      = 0.0f;
    int   localTeam = 0;
    uintptr_t clientBase = 0;
};

inline Diag g_diag;

void DrawESP();

} // namespace render