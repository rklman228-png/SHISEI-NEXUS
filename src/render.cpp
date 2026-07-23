#include "render.h"
#include "entity.h"
#include "offsets.h"
#include "memory.h"
#include "math.h"
#include "config.h"
#include "imgui.h"
#include <windows.h>
#include <string>
#include <vector>
#include <cstdio>
#include <cstdarg>

namespace render {

static bool WorldToScreen(const Vec3& world, Vec2& screen, float vm[16], int sw, int sh) {
    float w = vm[3]*world.x + vm[7]*world.y + vm[11]*world.z + vm[15];
    if (w < 0.001f) return false;
    float x = vm[0]*world.x + vm[4]*world.y + vm[8]*world.z + vm[12];
    float y = vm[1]*world.x + vm[5]*world.y + vm[9]*world.z + vm[13];
    x /= w; y /= w;
    screen.x = (sw * 0.5f) + (x * sw * 0.5f);
    screen.y = (sh * 0.5f) - (y * sh * 0.5f);
    return true;
}

// Win32 clipboard с ретраем: винда иногда на кадр держит клипборд
static bool SetClipboard(const std::string& s) {
    for (int attempt = 0; attempt < 8; ++attempt) {
        if (OpenClipboard(nullptr)) {
            EmptyClipboard();
            HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, s.size() + 1);
            bool ok = false;
            if (h) {
                char* p = (char*)GlobalLock(h);
                if (p) { memcpy(p, s.c_str(), s.size() + 1); GlobalUnlock(h);
                         ok = (SetClipboardData(CF_TEXT, h) != nullptr); }
                if (!ok) GlobalFree(h);
            }
            CloseClipboard();
            return ok;
        }
        Sleep(15);
    }
    return false;
}

void DrawESP() {
    auto& d = g_diag;
    d = Diag{};
    if (!mem::clientBase) return;
    d.clientBase = mem::clientBase;

    // ---- view matrix: все 16, чтобы видеть сдвиг на 4 байта ----
    float vm[16];
    for (int i = 0; i < 16; i++)
        vm[i] = mem::Read<float>(mem::clientBase + off::dwViewMatrix + i*4);
    d.vm00 = vm[0];

    int sw = (int)ImGui::GetIO().DisplaySize.x;
    int sh = (int)ImGui::GetIO().DisplaySize.y;

    uintptr_t localPawn = mem::Read<uintptr_t>(mem::clientBase + off::dwLocalPlayerPawn);
    d.localTeam = localPawn ? mem::Read<uint8_t>(localPawn + off::m_iTeamNum) : 0;

    uintptr_t entityList = mem::Read<uintptr_t>(mem::clientBase + off::dwEntityList);
    if (!entityList) return;

    // ---- читаем весь список один раз в вектор (нужно и для main loop, и для диаг) ----
    struct Slot { int idx; uintptr_t ptr; };
    std::vector<Slot> slots;
    slots.reserve(512);
    for (int i = 1; i <= 4096; i++) {
        uintptr_t chunk = mem::Read<uintptr_t>(
            entityList + off::listEntryOffset + 8 * ((i >> 9) & 0x1FF));
        if (!chunk) continue;
        uintptr_t ent = mem::Read<uintptr_t>(
            chunk + off::chunkStride * (i & 0x1FF));
        if (!ent) continue;
        slots.push_back({i, ent});
        d.entNonNull++;
    }

    // ---- localIndex: где в списке лежит сам localPawn (ключ наружу из круга) ----
    int localIndex = -1;
    for (auto& s : slots) if (s.ptr == localPawn) { localIndex = s.idx; break; }

    // ---- MAIN LOOP (логика рисования без изменений) ----
    for (auto& s : slots) {
        uintptr_t entity = s.ptr;
        int hp = mem::Read<int>(entity + off::m_iHealth);
        if (hp > 0) d.hpPos++; else continue;
        uint8_t life = mem::Read<uint8_t>(entity + off::m_lifeState);
        if (life == 0) d.alive++; else continue;
        uint8_t team = mem::Read<uint8_t>(entity + off::m_iTeamNum);
        if (team == 2 || team == 3) d.teamValid++; else continue;
        if (team == d.localTeam) continue;
        d.notLocal++;
        uintptr_t sceneNode = mem::Read<uintptr_t>(entity + off::m_pGameSceneNode);
        if (!sceneNode) continue;
        if (mem::Read<uint8_t>(sceneNode + off::m_bDormant)) continue;
        Vec3 origin = mem::Read<Vec3>(sceneNode + off::m_vecOrigin);
        Vec3 viewOff = mem::Read<Vec3>(entity + off::m_vecViewOffset);
        Vec3 head = origin + viewOff;
        Vec2 sHead, sFeet;
        if (!WorldToScreen(head, sHead, vm, sw, sh)) continue;
        if (!WorldToScreen(origin, sFeet, vm, sw, sh)) continue;
        d.w2sOk++;
        float boxH = sFeet.y - sHead.y;
        if (boxH < 4.0f) continue;
        float boxW = boxH * 0.45f;
        ImU32 col = (team == 2) ? IM_COL32(255,60,60,255) : IM_COL32(60,120,255,255);
        auto* dl = ImGui::GetBackgroundDrawList();
        dl->AddRect({sHead.x - boxW*0.5f, sHead.y},
                    {sHead.x + boxW*0.5f, sFeet.y}, col, 0.0f, 0, 2.0f);
        float hpFrac = (float)hp / 100.0f; if (hpFrac > 1.0f) hpFrac = 1.0f;
        float barX = sHead.x - boxW*0.5f - 5.0f;
        dl->AddLine({barX, sFeet.y}, {barX, sFeet.y - boxH*hpFrac}, IM_COL32(0,255,0,255), 2.0f);
        char buf[16]; snprintf(buf, sizeof(buf), "%d", hp);
        dl->AddText({sHead.x - 8, sHead.y - 14}, IM_COL32(255,255,255,255), buf);
        d.drawn++;
    }

    // ===== СБОР ДИАГ-СТРОКИ ЦЕЛИКОМ *ДО* ОКНА (чтобы кнопка видела всё) =====
    struct DLine { ImVec4 col; std::string text; };
    std::vector<DLine> lines;
    std::string diag;
    auto emit = [&](ImVec4 c, const char* fmt, ...) {
        char buf[512]; va_list ap; va_start(ap, fmt);
        vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
        lines.push_back({c, buf}); diag += buf; diag += '\n';
    };
    auto dumpPawn = [&](const char* tag, uintptr_t base) {
        emit({1,1,0.6f,1}, "%s ptr %016llX", tag, (unsigned long long)base);
        for (int b = 0x300; b < 0x440; b += 0x20) {
            char row[256]; int n = snprintf(row, sizeof(row), "  %03X:", b);
            for (int j = 0; j < 8; j++) {
                int v = mem::Read<int>(base + b + j*4);
                n += snprintf(row+n, sizeof(row)-n, " %9d", v);
            }
            emit({0.85f,0.85f,0.85f,1}, "%s", row);
        }
    };

    emit({1,1,0,1}, "DIAG nonNull %d hp>0 %d alive %d team23 %d !local %d w2s %d drawn %d",
         d.entNonNull, d.hpPos, d.alive, d.teamValid, d.notLocal, d.w2sOk, d.drawn);
    emit({1,1,0,1}, "localTeam %d  localPawn %016llX  localIndex %d  client %llX",
         d.localTeam, (unsigned long long)localPawn, localIndex, (unsigned long long)d.clientBase);

    // вся view matrix 4x4
    emit({1,0.7f,0.3f,1}, "VM row0 % .3f % .3f % .3f % .3f", vm[0],vm[1],vm[2],vm[3]);
    emit({1,0.7f,0.3f,1}, "VM row1 % .3f % .3f % .3f % .3f", vm[4],vm[5],vm[6],vm[7]);
    emit({1,0.7f,0.3f,1}, "VM row2 % .3f % .3f % .3f % .3f", vm[8],vm[9],vm[10],vm[11]);
    emit({1,0.7f,0.3f,1}, "VM row3 % .3f % .3f % .3f % .3f", vm[12],vm[13],vm[14],vm[15]);

    emit({0.5f,1,0.5f,1}, "--- DUMP localPawn (etalon: team=%d, hp~100, life=0) ---", d.localTeam);
    if (localPawn) dumpPawn("localPawn", localPawn);
    else emit({1,0.4f,0.4f,1}, "(localPawn null)");

    if (localIndex >= 0) {
        emit({0.5f,1,0.5f,1}, "--- DUMP entity[localIndex=%d] (must match localPawn byte-for-byte) ---", localIndex);
        dumpPawn("listLocal", localPawn);
    } else {
        emit({1,0.4f,0.4f,1}, "!!! localPawn NOT found in entity list -> list read is broken or dwLocalPlayerPawn wrong");
    }

    // пара non-pawn non-null для контраста
    int shown = 0;
    for (auto& s : slots) {
        if (s.ptr == localPawn) continue;
        if (shown >= 2) break;
        char tag[32]; snprintf(tag, sizeof(tag), "slot#%d", s.idx);
        emit({0.6f,0.8f,1,1}, "--- DUMP %s (compare vs localPawn) ---", tag);
        dumpPawn(tag, s.ptr);
        shown++;
    }

    // автодетект по localPawn: где лежит team(=2) и где hp-подобное
    if (localPawn) {
        std::string tCand, hCand;
        for (int o = 0x300; o < 0x440; o += 1) {
            uint8_t b = mem::Read<uint8_t>(localPawn + o);
            if (b == d.localTeam && d.localTeam != 0) {
                char x[16]; snprintf(x, sizeof(x), "0x%X ", o); tCand += x;
            }
        }
        for (int o = 0x300; o < 0x440; o += 4) {
            int v = mem::Read<int>(localPawn + o);
            if (v >= 1 && v <= 100) {
                char x[24]; snprintf(x, sizeof(x), "0x%X=%d ", o, v); hCand += x;
            }
        }
        emit({0.4f,1,0.8f,1}, "AUTO team(==%d) byte-offs: %s", d.localTeam, tCand.empty()?"(none)":tCand.c_str());
        emit({0.4f,1,0.8f,1}, "AUTO hp(int32 1..100): %s", hCand.empty()?"(none)":hCand.c_str());
    }

    emit({0.7f,0.7f,0.7f,1}, "OFF h%llX t%llX l%llX sn%llX o%llX d%llX vo%llX vm%llX le%llX cs%llX",
         (unsigned long long)off::m_iHealth,(unsigned long long)off::m_iTeamNum,
         (unsigned long long)off::m_lifeState,(unsigned long long)off::m_pGameSceneNode,
         (unsigned long long)off::m_vecOrigin,(unsigned long long)off::m_bDormant,
         (unsigned long long)off::m_vecViewOffset,(unsigned long long)off::dwViewMatrix,
         (unsigned long long)off::listEntryOffset,(unsigned long long)off::chunkStride);

    // ===== ОКНО: кнопка ТЕПЕРЬ видит полную diag =====
    static float copiedUntil = 0.0f;
    ImGui::SetNextWindowPos({10, 10}, ImGuiCond_Always);
    ImGui::Begin("##eni_diag", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);

    if (ImGui::Button("Copy diag")) {
        if (SetClipboard(diag)) copiedUntil = (float)ImGui::GetTime() + 1.5f;
    }
    ImGui::SameLine();
    if ((float)ImGui::GetTime() < copiedUntil)
        ImGui::TextColored({0.3f,1,0.3f,1}, "copied!");
    else
        ImGui::TextColored({1,1,0,1}, "DIAG (F1 hide)");

    ImGui::Separator();
    for (auto& ln : lines) ImGui::TextColored(ln.col, "%s", ln.text.c_str());
    ImGui::End();
}

} // namespace render