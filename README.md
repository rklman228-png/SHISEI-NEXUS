# WinBridge

WinBridge is an iPhone + Windows file bridge designed to feel like Windows File Explorer on iPhone.

## What it does
- Browse Windows drives and folders remotely from iPhone.
- Upload files from iPhone to Windows from anywhere.
- Download files from Windows to iPhone from anywhere.
- Keep a familiar File Explorer-inspired UI: sidebar, tabs, address bar, list/details view, search and navigation controls.
- Browse metadata only: the iPhone receives file/folder names, paths, dates, types and sizes. File contents move only when the user explicitly uploads or downloads them.

## Remote connection: ZeroTier
WinBridge uses ZeroTier for remote reachability instead of requiring a public IP or a custom relay.

1. Install ZeroTier One on the Windows PC and iPhone.
2. Join and authorize both devices in the same ZeroTier network.
3. Run `WinBridge.exe` on Windows.
4. On first launch WinBridge detects the ZeroTier adapter and writes `%LOCALAPPDATA%\WinBridge\pairing.txt`.
5. Copy the `Server` and `Access token` values from that file into WinBridge on the iPhone.

The Windows companion listens on TCP port `45123` and requires the generated bearer token for filesystem API calls.

## Windows behavior
- Runs as a single self-contained EXE.
- Adds itself to the current user's Windows startup list on first run.
- Detects active ZeroTier IPv4 addresses.
- Refreshes connection information periodically, so starting ZeroTier after WinBridge also updates `pairing.txt`.
- Stores its token and connection files under `%LOCALAPPDATA%\WinBridge`.

## Architecture
- `iOS/` — SwiftUI iPhone client.
- `Windows/` — Windows companion service.
- `shared/` — protocol notes and shared API schema.
- `.github/workflows/` — CI for unsigned IPA packaging and standalone Windows EXE builds.

## Security model
The file API requires a random local pairing token. ZeroTier provides the private network path between the phone and PC; WinBridge does not expose or mirror the PC filesystem into iPhone storage.
