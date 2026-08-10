# WinBridge

WinBridge is an iPhone + Windows file bridge designed to feel like Windows File Explorer on iPhone.

## Goal
- Browse Windows drives and folders remotely from iPhone without mirroring them locally.
- Upload files from iPhone to Windows and download files from Windows to iPhone.
- Keep a familiar File Explorer-inspired UI: sidebar, tabs, breadcrumb path, details view, search, back/up controls.
- Run the Windows companion at user logon.
- Embed ZeroTier/libzt in both apps so a separate ZeroTier One app is not required for WinBridge traffic.

## Transport
Both endpoints run their own libzt node and join the same ZeroTier network. The filesystem protocol is a small framed TCP protocol carried over libzt sockets. The iPhone receives directory metadata on demand; file bytes move only for explicit upload/download operations.

## First-run pairing
A ZeroTier Network ID is entered on both devices. Private ZeroTier networks still require the two generated node IDs to be authorized by the network owner once. The Windows app shows its assigned ZeroTier IPv4 address and WinBridge access token; those are saved on iPhone for future connections.

## Architecture
- `iOS/` — SwiftUI client + embedded ZeroTier Apple framework.
- `Windows/` — .NET companion + `ZeroTier.Sockets` package.
- `shared/` — protocol notes.
- `.github/workflows/` — one-at-a-time CI for unsigned IPA and standalone EXE artifacts.

## Build discipline
GitHub Actions uses a concurrency group with cancellation so only one WinBridge build for the same PR/ref can run at a time. IPA fixes are committed first and compiled in one sequential validation run rather than starting duplicate iOS builds in parallel.
