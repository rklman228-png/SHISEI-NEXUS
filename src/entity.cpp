#include "entity.h"

// Chunked Source 2 entity list:
//   chunk ptr  = entityList + 0x10 + 8 * ((index >> 9) & 0x1FF)
//   entity ptr = chunk      + 0x78 * (index & 0x1FF)
// ВАЖНО: маска внутри чанка 0x1FF (512 слотов), НЕ 0x7FFF —
//        со старой маской индексы >= 512 читались в никуда.
uintptr_t GetEntityFromIndex(int index) {
    uintptr_t entityList = mem::Read<uintptr_t>(
        mem::clientBase + off::dwEntityList);
    if (!entityList) return 0;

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

    pd.team = mem::Read<uint8_t>(entity + off::m_iTeamNum);   // один байт

    uintptr_t sceneNode = mem::Read<uintptr_t>(
        entity + off::m_pGameSceneNode);
    if (!sceneNode) return pd;

    if (mem::Read<uint8_t>(sceneNode + off::m_bDormant))
        return pd;

    pd.origin = mem::Read<Vec3>(sceneNode + off::m_vecOrigin);
    pd.head   = pd.origin + mem::Read<Vec3>(entity + off::m_vecViewOffset);

    pd.valid = true;
    return pd;
}