@echo off
setlocal
set GPP=g++
echo [*] Checking compiler...
%GPP% --version >nul 2>&1
if errorlevel 1 ( echo [!] g++ not found. & pause & exit /b 1 )
echo [*] Building CS2_Internal_ESP.dll ...
%GPP% -O2 -s -shared -m64 -DUNICODE -D_UNICODE -DWIN32 -static-libgcc -static-libstdc++ -I src -I libs/imgui src/dllmain.cpp src/hooks.cpp src/render.cpp src/entity.cpp libs/imgui/imgui.cpp libs/imgui/imgui_draw.cpp libs/imgui/imgui_tables.cpp libs/imgui/imgui_widgets.cpp libs/imgui/imgui_impl_dx11.cpp libs/imgui/imgui_impl_win32.cpp -ld3d11 -ldxgi -ld3dcompiler -luser32 -lgdi32 -limm32 -ldwmapi -o CS2_Internal_ESP.dll
if errorlevel 1 ( echo [!] DLL build FAILED & pause & exit /b 1 )
echo [+] DLL OK
echo [*] Building injector.exe ...
%GPP% -O2 -s -m64 -DUNICODE -D_UNICODE -static-libgcc -static-libstdc++ injector/injector.cpp -luser32 -o injector.exe
if errorlevel 1 ( echo [!] Injector build FAILED & pause & exit /b 1 )
echo [+] Injector OK
echo.
echo [DONE] Launch CS2 then as Admin: injector.exe CS2_Internal_ESP.dll
pause