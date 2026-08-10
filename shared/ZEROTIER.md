# ZeroTier transport for WinBridge

WinBridge uses ZeroTier as the private network path between iPhone and Windows.

- Both devices join the same ZeroTier network.
- The Windows companion detects the active ZeroTier IPv4 address and exposes it in `%LOCALAPPDATA%\WinBridge\pairing.txt`.
- The iOS client connects to `http://<PC-ZeroTier-IP>:45123`.
- Filesystem API calls additionally require the WinBridge pairing token.
- Directory browsing is metadata-only. File content is transferred only for explicit upload/download requests.
