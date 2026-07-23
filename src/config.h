#pragma once
// ============================================================
//  Тумблеры, цвета, горячие клавиши
//  (тянем imgui.h сюда сами — нам нужны ImU32 / IM_COL32)
// ============================================================
#include <windows.h>
#include <imgui.h>

namespace cfg {
    inline bool espEnabled = true;
    inline bool drawBox    = true;
    inline bool drawHealth = true;
    inline bool drawName   = true;

    constexpr int KEY_TOGGLE = VK_INSERT;   // вкл/выкл ESP
    constexpr int KEY_UNLOAD = VK_END;      // выгрузка DLL

    constexpr ImU32 colEnemyT  = IM_COL32(255, 60, 60, 255);
    constexpr ImU32 colEnemyCT = IM_COL32(60, 140, 255, 255);
    constexpr ImU32 colText    = IM_COL32(255, 255, 255, 230);
}