# Standoff 2 Lab standalone layout

The standalone IPA uses two separate dynamic libraries:

- `SO2Bootstrap.dylib` is the only library injected into the game executable. It uses UIKit/Foundation only and performs no IL2CPP resolution, Dobby hooking, ESP work, JavaScript execution, or Metal overlay creation on normal launch.
- `SO2LabEngine.dylib` contains the existing Lab/ESP implementation and is bundled in `Frameworks/` but is not a Mach-O dependency of the game executable. It is loaded with `dlopen` only after an explicit 4-finger triple tap.

After the engine is loaded, double-tap with 3 fingers to open the Lab menu. The Lab menu still requires explicit activation before `SO2ESP_Start()` is called.

A normal app relaunch returns to Clean Start because the engine-loaded state is process-local only.

The hot-reload script is created at `Documents/SO2Lab/esp.js` once the Lab menu is initialized. File sharing is enabled in the standalone app Info.plist so the Documents directory can be accessed from Files-compatible tools.

This separation reduces what runs during registration/login, but it does not make a modified/sideloaded build equivalent to the official App Store build and cannot guarantee account safety.
