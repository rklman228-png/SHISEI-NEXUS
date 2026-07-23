#include "hooks.h"
#include "render.h"
#include "config.h"
#include "offsets.h"

#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>

#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include <cstdio>

using Present_t       = HRESULT(__stdcall*)(IDXGISwapChain*, UINT, UINT);
using ResizeBuffers_t = HRESULT(__stdcall*)(IDXGISwapChain*, UINT, UINT, UINT,
                                             DXGI_FORMAT, UINT);

static Present_t       oPresent       = nullptr;
static ResizeBuffers_t oResizeBuffers = nullptr;

static ID3D11Device*           g_device  = nullptr;
static ID3D11DeviceContext*    g_context = nullptr;
static ID3D11RenderTargetView* g_rtv     = nullptr;
static HWND                    g_hwnd    = nullptr;
static bool                    g_init    = false;

static void** g_vtable = nullptr;
static constexpr int IDX_PRESENT        = 8;
static constexpr int IDX_RESIZE_BUFFERS = 13;

extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
static WNDPROC oWndProc = nullptr;

static LRESULT CALLBACK hkWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp))
        return 1;
    return CallWindowProcW(oWndProc, hwnd, msg, wp, lp);
}

static void CreateRTV(IDXGISwapChain* swap) {
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    ID3D11Texture2D* backbuf = nullptr;
    swap->GetBuffer(0, IID_PPV_ARGS(&backbuf));
    if (backbuf) {
        g_device->CreateRenderTargetView(backbuf, nullptr, &g_rtv);
        backbuf->Release();
    }
}

static HRESULT __stdcall hkPresent(IDXGISwapChain* swap, UINT sync, UINT flags) {
    if (!g_init) {
        DXGI_SWAP_CHAIN_DESC desc{};
        swap->GetDesc(&desc);
        g_hwnd = desc.OutputWindow;

        swap->GetDevice(IID_PPV_ARGS(&g_device));
        g_device->GetImmediateContext(&g_context);

        CreateRTV(swap);

        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;

        ImGui_ImplWin32_Init(g_hwnd);
        ImGui_ImplDX11_Init(g_device, g_context);

        oWndProc = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(g_hwnd, GWLP_WNDPROC,
                              reinterpret_cast<LONG_PTR>(hkWndProc)));

        g_init = true;
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    static bool menuOpen = false;
    if (GetAsyncKeyState(cfg::KEY_TOGGLE) & 1)
        menuOpen = !menuOpen;

    static bool debugOpen = true;
    if (GetAsyncKeyState(VK_F1) & 1)
        debugOpen = !debugOpen;

    // ---- маркер (всегда) ----
    {
        ImGui::SetNextWindowPos(ImVec2(8, 8), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.35f);
        ImGui::Begin("##eni_hud", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.6f, 1.0f),
            "ENI CS2 ESP  |  INSERT: menu  |  F1: diag  |  END: unload");
        ImGui::Text("ESP: %s", cfg::espEnabled ? "ON" : "off");
        ImGui::End();
    }

    // ---- рентген + строка OFF (отпечаток скомпилированных оффсетов) ----
    if (debugOpen) {
        const render::Diag& d = render::g_diag;
        ImGui::SetNextWindowPos(ImVec2(8, 56), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.55f);
        ImGui::Begin("##eni_diag", nullptr,
            ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "DIAG (F1 to hide)");
        ImGui::Text("client 0x%llX  localTeam %d  vm00 %.3f",
                    (unsigned long long)d.clientBase, d.localTeam, d.vm00);
        ImGui::Text("nonNull %d | hp>0 %d | alive %d | team23 %d | !local %d | w2s %d | drawn %d",
                    d.entNonNull, d.hpPos, d.alive, d.teamValid,
                    d.notLocal, d.w2sOk, d.drawn);
        ImGui::Text("first idx %d  hp %d  team %d  life %d  sn %d  dorm %d",
                    d.firstIdx, d.firstHealth, d.firstTeam, d.firstLife,
                    (int)d.firstSceneNode, (int)d.firstDormant);
        ImGui::Text("OFF h%llX t%llX l%llX sn%llX o%llX d%llX vo%llX",
                    (unsigned long long)off::m_iHealth, (unsigned long long)off::m_iTeamNum,
                    (unsigned long long)off::m_lifeState, (unsigned long long)off::m_pGameSceneNode,
                    (unsigned long long)off::m_vecOrigin, (unsigned long long)off::m_bDormant,
                    (unsigned long long)off::m_vecViewOffset);
        ImGui::End();
    }

    // ---- меню ----
    if (menuOpen) {
        ImGui::SetNextWindowSize(ImVec2(240, 160), ImGuiCond_FirstUseEver);
        ImGui::Begin("ENI ESP", &menuOpen);
        ImGui::Checkbox("ESP (boxes)", &cfg::espEnabled);
        ImGui::Checkbox("Box outline", &cfg::drawBox);
        ImGui::Checkbox("Health bar",  &cfg::drawHealth);
        ImGui::Checkbox("HP text",     &cfg::drawName);
        ImGui::Separator();
        ImGui::TextDisabled("INSERT closes this window");
        ImGui::End();
    }

    if (cfg::espEnabled)
        render::DrawESP();

    ImGui::Render();
    g_context->OMSetRenderTargets(1, &g_rtv, nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    return oPresent(swap, sync, flags);
}

static HRESULT __stdcall hkResizeBuffers(IDXGISwapChain* swap, UINT count,
                                          UINT w, UINT h, DXGI_FORMAT fmt,
                                          UINT flags) {
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    HRESULT hr = oResizeBuffers(swap, count, w, h, fmt, flags);
    CreateRTV(swap);
    return hr;
}

bool hooks::Init() {
    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = DefWindowProcW;
    wc.lpszClassName = L"ENI_Dummy";
    wc.hInstance      = GetModuleHandleW(nullptr);
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowW(L"ENI_Dummy", L"", WS_OVERLAPPEDWINDOW,
                              0, 0, 100, 100, nullptr, nullptr,
                              wc.hInstance, nullptr);

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount        = 1;
    sd.BufferDesc.Format  = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage        = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow       = hwnd;
    sd.SampleDesc.Count   = 1;
    sd.Windowed           = TRUE;
    sd.SwapEffect         = DXGI_SWAP_EFFECT_DISCARD;

    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    IDXGISwapChain* swap = nullptr;

    D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                  0, nullptr, 0, D3D11_SDK_VERSION,
                                  &sd, &swap, &dev, nullptr, &ctx);

    g_vtable = *reinterpret_cast<void***>(swap);

    oPresent       = reinterpret_cast<Present_t>(g_vtable[IDX_PRESENT]);
    oResizeBuffers = reinterpret_cast<ResizeBuffers_t>(g_vtable[IDX_RESIZE_BUFFERS]);

    DWORD oldProtect = 0;
    SIZE_T span = sizeof(void*) * (IDX_RESIZE_BUFFERS - IDX_PRESENT + 1);
    VirtualProtect(&g_vtable[IDX_PRESENT], span, PAGE_READWRITE, &oldProtect);
    g_vtable[IDX_PRESENT]        = reinterpret_cast<void*>(&hkPresent);
    g_vtable[IDX_RESIZE_BUFFERS] = reinterpret_cast<void*>(&hkResizeBuffers);
    VirtualProtect(&g_vtable[IDX_PRESENT], span, oldProtect, &oldProtect);

    swap->Release();
    dev->Release();
    ctx->Release();
    DestroyWindow(hwnd);
    UnregisterClassW(L"ENI_Dummy", wc.hInstance);

    return true;
}

void hooks::Shutdown() {
    if (g_vtable && oPresent && oResizeBuffers) {
        DWORD oldProtect = 0;
        SIZE_T span = sizeof(void*) * (IDX_RESIZE_BUFFERS - IDX_PRESENT + 1);
        VirtualProtect(&g_vtable[IDX_PRESENT], span, PAGE_READWRITE, &oldProtect);
        g_vtable[IDX_PRESENT]        = reinterpret_cast<void*>(oPresent);
        g_vtable[IDX_RESIZE_BUFFERS] = reinterpret_cast<void*>(oResizeBuffers);
        VirtualProtect(&g_vtable[IDX_PRESENT], span, oldProtect, &oldProtect);
        g_vtable = nullptr;
    }

    Sleep(200);

    if (g_init) {
        SetWindowLongPtrW(g_hwnd, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(oWndProc));
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        g_init = false;
    }

    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
}