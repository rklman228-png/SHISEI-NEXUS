#include "entity.h"
#include <cstdio>

// ============================================================
// Вариант A (текущий, возможно сломан):
//   chunk = Read(entityList + 0x10 + 8*(idx>>9))
//   ent   = Read(chunk + 0x78*(idx & 0x1FF))
//
// Вариант B (доп. индирекция):
//   cap   = Read(entityList + 0x10)
//   chunk = Read(cap + 8*(idx>>9))
//   ent   = Read(chunk + 0x78*(idx & 0x1FF))
//
// Вариант C (другой base offset):
//   chunk = Read(entityList + 0x8 + 8*(idx>>9))
//   ent   = Read(chunk + 0x78*(idx & 0x1FF))
// ============================================================

static int g_listMode = -1;  // -1 = авто, 0=A, 1=B, 2=C

uintptr_t GetEntityFromIndex(int index) {
    uintptr_t entityList = mem::Read<uintptr_t>(
        mem::clientBase + off::dwEntityList);
    if (!entityList) return 0;

    if (g_listMode == 1) {
        // Вариант B: доп. индирекция
        uintptr_t cap = mem::Read<uintptr_t>(entityList + 0x10);
        if (!cap) return 0;
        uintptr_t chunk = mem::Read<uintptr_t>(
            cap + 8 * ((index >> 9) & 0x1FF));
        if (!chunk) return 0;
        return mem::Read<uintptr_t>(
            chunk + off::chunkStride * (index & 0x1FF));
    }
    if (g_listMode == 2) {
        // Вариант C: base offset 0x8
        uintptr_t chunk = mem::Read<uintptr_t>(
            entityList + 0x8 + 8 * ((index >> 9) & 0x1FF));
        if (!chunk) return 0;
        return mem::Read<uintptr_t>(
            chunk + off::chunkStride * (index & 0x1FF));
    }
    // Вариант A (оригинал)
    uintptr_t chunk = mem::Read<uintptr_t>(
        entityList + off::listEntryOffset
        + 8 * ((index >> 9) & 0x1FF));
    if (!chunk) return 0;
    return mem::Read<uintptr_t>(
        chunk + off::chunkStride * (index & 0x1FF));
}

PlayerData ReadPlayer(uintptr_t entity) {
    PlayerData pd{};
    if (!entity) return pd;

    pd.health = mem::Read<int>(entity + off::m_iHealth);
    if (pd.health <= 0) return pd;

    if (mem::Read<uint8_t>(entity + off::m_lifeState) != 0)
        return pd;

    pd.team = mem::Read<uint8_t>(entity + off::m_iTeamNum);

    uintptr_t sceneNode = mem::Read<uintptr_t>(
        entity + off::m_pGameSceneNode);
    if (!sceneNode) return pd;

    if (mem::Read<uint8_t>(sceneNode + off::m_bDormant))
        return pd;

    pd.origin = mem::Read<Vec3>(sceneNode + off::m_vecOrigin);
    pd.head = pd.origin + mem::Read<Vec3>(entity + off::m_vecViewOffset);

    pd.valid = true;
    return pd;
}