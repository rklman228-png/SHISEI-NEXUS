// ============================================================
//  CS2 Internal ESP — DLL entry point
//  Compile: MSVC x64, Release → .dll
//  Inject:  LoadLibrary injector (см. injector/)
//  Keys:    INSERT = toggle ESP, END = unload DLL
// ============================================================
#include <windows.h>
#include "hooks.h"
#include "memory.h"
#include "config.h"

static HMODULE g_module = nullptr;

DWORD WINAPI MainThread(LPVOID) {
    // Ждём client.dll
    mem::Init();

    // Ставим хуки
    hooks::Init();

    // Держим DLL, пока не нажмут END
    while (!(GetAsyncKeyState(cfg::KEY_UNLOAD) & 1)) {
        Sleep(100);
    }

    // Снимаем хуки, чистим
    hooks::Shutdown();
    Sleep(200);   // даём последнему кадру дорисоваться

    FreeLibraryAndExitThread(g_module, 0);
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = hModule;
        DisableThreadLibraryCalls(hModule);
        HANDLE t = CreateThread(nullptr, 0, MainThread, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return TRUE;
}