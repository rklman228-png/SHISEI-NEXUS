# UNDERFORGE

Landscape-first iOS workshop/tycoon game built in SwiftUI.

## Current vertical slice

- Start menu, local save/continue and assist mode.
- 18-step action-driven onboarding designed to fill the first substantial play session without idle timers.
- Scrap inspection, dismantling and sorting loop.
- Six fictional vector-rendered devices with distinct silhouettes and emissive details.
- Material market and mixed warehouse lots.
- Three bench levels and recipe gating.
- Separate assembly and test stages.
- Infinite order board: a replacement order is generated immediately after delivery.
- Urgent orders, reputation, cash, heat, shift clock and event log.
- Landscape-only interface for iPhone/iPad.

All device designs and recipes are fictional game systems and are not intended as real-world construction instructions.

## Build locally

Requires macOS with Xcode and XcodeGen:

```bash
brew install xcodegen
xcodegen generate
xcodebuild -project Underforge.xcodeproj -scheme Underforge -configuration Release -sdk iphoneos -destination 'generic/platform=iOS' CODE_SIGNING_ALLOWED=NO CODE_SIGNING_REQUIRED=NO build
```

## IPA

The GitHub Actions workflow builds exactly one unsigned arm64 iOS app and packages it as `UNDERFORGE-unsigned.ipa`. A sideloading tool can sign that IPA with the user's own Apple credentials/certificate during installation.
