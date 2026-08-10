# WinBridge

WinBridge is an iPhone + Windows file bridge designed to feel like Windows File Explorer on iPhone.

## Goal
- Browse Windows drives and folders remotely from iPhone.
- Upload files from iPhone to Windows from anywhere.
- Download files from Windows to iPhone from anywhere.
- Keep a familiar File Explorer-inspired UI: sidebar, tabs, breadcrumb path, list/details view, search, back/forward/up controls.
- Secure pairing between the iPhone app and the user's own Windows PC.

## Architecture
- `ios/` — SwiftUI iPhone client.
- `windows/` — Windows companion service.
- `shared/` — protocol notes and shared API schema.
- `.github/workflows/` — CI for unsigned IPA packaging and Windows companion builds.

## Security model
The Windows companion only exposes folders explicitly allowed by the user and requires a pairing token. Remote access is intended to run through an encrypted tunnel / relay rather than exposing an unauthenticated filesystem service directly to the internet.

## Current status
Initial project scaffold. The repository is being rebuilt from the previous project into WinBridge.
