#pragma once
// ============================================================
//  CS2 OFFSETS — синхронизировано с дампом 2026-07-23 (байт в байт)
//  Глобалки (dw*) и парсинг НЕ ТРОГАТЬ — панель их доказала.
//  Поля (m_*) сверены с client_dll.hpp.
// ============================================================
#include <cstdint>

namespace off {
    // ---- client.dll globals (из offsets.hpp, проверено панелью) ----
    constexpr uintptr_t dwEntityList      = 0x254FE70;
    constexpr uintptr_t dwLocalPlayerPawn = 0x23A5238;
    constexpr uintptr_t dwViewMatrix = 0x23AA340;  // было 0x23AA348
    // ---- C_BaseEntity ----
    constexpr uintptr_t m_pGameSceneNode  = 0x330;   // CGameSceneNode*
    constexpr uintptr_t m_iHealth         = 0x34C;   // int32
    constexpr uintptr_t m_lifeState       = 0x354;   // uint8  (0 = жив)
    constexpr uintptr_t m_iTeamNum        = 0x3E7;   // uint8  (2=T, 3=CT)  ← ОДИН БАЙТ

    // ---- C_BaseModelEntity ----
    constexpr uintptr_t m_vecViewOffset   = 0xE78;   // 3 float (view offset)

    // ---- CGameSceneNode ----
    // Ноги = m_vecAbsOrigin (0xC8, VectorWS, 3 чистых float).
    // Дамповый m_vecOrigin @0x80 квантованный — как Vec3 НЕЛЬЗЯ.
    // @0xD0 в этом билде = m_angRotation (углы), не координаты.
    constexpr uintptr_t m_vecOrigin       = 0xC8;    // = m_vecAbsOrigin
    constexpr uintptr_t m_bDormant        = 0x103;   // bool

    // ---- entity list chunked parsing (реверс, НЕ из дампа, НЕ ТРОГАТЬ) ----
    constexpr uintptr_t listEntryOffset   = 0x10;
    constexpr uintptr_t chunkStride       = 0x78;
    constexpr int       maxEntities       = 64;
}