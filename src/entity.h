#pragma once
#include "memory.h"
#include "offsets.h"
#include "math.h"

struct PlayerData {
    bool valid = false;
    int  health = 0;
    int  team   = 0;
    Vec3 origin;
    Vec3 head;
};

uintptr_t GetEntityFromIndex(int index);
PlayerData ReadPlayer(uintptr_t entity);