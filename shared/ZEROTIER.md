# Embedded ZeroTier transport

WinBridge embeds libzt on both iPhone and Windows. A separate ZeroTier One app is not required for WinBridge traffic.

## Pairing
1. Enter the same 16-character ZeroTier Network ID in WinBridge on Windows and iPhone.
2. Each app creates and persists its own ZeroTier identity in app-local storage.
3. If the ZeroTier network is private, authorize the generated Windows and iPhone node IDs once in the network controller.
4. The Windows companion writes its assigned ZeroTier IPv4 address and the independent WinBridge access token to `%LOCALAPPDATA%\WinBridge\pairing.txt`.
5. Enter that Windows ZeroTier IPv4 address and WinBridge token on iPhone.

## Transport
The Windows companion listens on TCP port `45123` using `ZeroTier.Sockets`. The iPhone client opens a libzt TCP socket directly to the Windows ZeroTier IPv4 address. This traffic stays inside the embedded ZeroTier virtual network.

## Filesystem model
Directory browsing is metadata-only. WinBridge returns names, Windows paths, directory flags, timestamps, extensions, sizes, and hidden flags on demand. It does not mirror the PC filesystem into iPhone storage.

File bytes are streamed only when the user explicitly downloads a file from Windows or uploads a file from iPhone.
