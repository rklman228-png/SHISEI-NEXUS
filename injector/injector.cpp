// ============================================================
//  LoadLibrary-инжектор под MinGW-w64
//  Usage: injector.exe <path_to_dll>   (запуск от Админа)
// ============================================================
#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstring>

static DWORD FindProcess(const wchar_t* name) {
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, name) == 0) { pid = pe.th32ProcessID; break; }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        wprintf(L"Usage: injector.exe <path_to_dll>\n");
        return 1;
    }

    // argv[1] (ANSI из cmd) -> wide
    int wlen = MultiByteToWideChar(CP_ACP, 0, argv[1], -1, nullptr, 0);
    if (wlen <= 0) { wprintf(L"[-] bad path\n"); return 1; }
    wchar_t* wpath = new wchar_t[wlen];
    MultiByteToWideChar(CP_ACP, 0, argv[1], -1, wpath, wlen);

    DWORD pid = FindProcess(L"cs2.exe");
    if (!pid) {
        wprintf(L"[-] cs2.exe not found. Launch the game first.\n");
        delete[] wpath; return 1;
    }
    wprintf(L"[+] cs2.exe found, PID %lu\n", pid);

    HANDLE proc = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (!proc) {
        wprintf(L"[-] OpenProcess failed. Run as Admin.\n");
        delete[] wpath; return 1;
    }

    wchar_t fullPath[MAX_PATH]{};
    GetFullPathNameW(wpath, MAX_PATH, fullPath, nullptr);
    delete[] wpath;
    size_t len = (wcslen(fullPath) + 1) * sizeof(wchar_t);

    void* remoteMem = VirtualAllocEx(proc, nullptr, len,
                                     MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remoteMem) {
        wprintf(L"[-] VirtualAllocEx failed.\n");
        CloseHandle(proc); return 1;
    }
    WriteProcessMemory(proc, remoteMem, fullPath, len, nullptr);

    HANDLE thread = CreateRemoteThread(proc, nullptr, 0,
        reinterpret_cast<LPTHREAD_START_ROUTINE>(
            GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW")),
        remoteMem, 0, nullptr);

    if (!thread) {
        wprintf(L"[-] CreateRemoteThread failed.\n");
    } else {
        wprintf(L"[+] Injected. INSERT = toggle, END = unload.\n");
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }

    VirtualFreeEx(proc, remoteMem, 0, MEM_RELEASE);
    CloseHandle(proc);
    return 0;
}