#pragma once
// ============================================================
//  Прямое чтение памяти — мы внутри процесса
//  Переносимый guard под g++/MinGW (замена MSVC __try/__except):
//  векторный обработчик + setjmp/longjmp ловит AV на битом указателе
// ============================================================
#include <windows.h>
#include <cstdint>
#include <csetjmp>

namespace mem {

inline uintptr_t clientBase = 0;

// ---- guard state (per-thread) ----
inline thread_local jmp_buf* g_jmp      = nullptr;
inline thread_local bool     g_guarding = false;

inline LONG CALLBACK VehGuard(PEXCEPTION_POINTERS ep) {
    if (g_guarding &&
        ep->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) {
        g_guarding = false;
        std::longjmp(*g_jmp, 1);   // вылетаем из упавшего чтения
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

inline void InstallGuard() {
    static bool installed = false;
    if (!installed) {
        AddVectoredExceptionHandler(1, VehGuard);
        installed = true;
    }
}

inline void Init() {
    InstallGuard();
    // Ждём, пока client.dll загрузится
    while (!(clientBase = reinterpret_cast<uintptr_t>(
                 GetModuleHandleW(L"client.dll")))) {
        Sleep(500);
    }
}

template<typename T>
inline T Read(uintptr_t addr) {
    T buf{};
    jmp_buf jb;
    jmp_buf* prev = g_jmp;
    g_jmp = &jb;
    g_guarding = true;
    if (setjmp(jb) == 0) {
        buf = *reinterpret_cast<T*>(addr);   // может упасть → VEH → longjmp
    }
    g_guarding = false;
    g_jmp = prev;
    return buf;
}

inline bool ReadArray(uintptr_t addr, void* buf, size_t size) {
    jmp_buf jb;
    jmp_buf* prev = g_jmp;
    g_jmp = &jb;
    g_guarding = true;
    bool ok = false;
    if (setjmp(jb) == 0) {
        memcpy(buf, reinterpret_cast<void*>(addr), size);
        ok = true;
    }
    g_guarding = false;
    g_jmp = prev;
    return ok;
}

} // namespace mem