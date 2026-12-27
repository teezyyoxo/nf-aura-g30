<!-- SPDX-License-Identifier: MPL-2.0 -->
# Aura · Changelog

This fork tracks its own [VERSION](VERSION). The development packages use [`tg-aura`](release/package.args) to keep catalog installations separate.

## 0.2.0 · December 27, 2026

Based on [Aura 0.4.0](https://github.com/avitek-software/nf-aura/tree/2da8fa50cd3645589b6e7b1b594a513a96a57d34) · Dev sequence **2000** · NBT Evo ARMv7

- Integrate the software renderer for original NBT and desktop builds. The ARMv7 Evo build continues to use OpenGL.
- Keep the G30 gallery and colour-strip hints centered. The Evo graphics path, audio defaults, settings and bridge 1.7 declaration stay the same.
- Include upstream tests that compare software-rendered scenes with the graphics path. The intermittent return to FM still needs an in-car check.

Use the existing Dev signing key. Hardware validation is pending.

## 0.1.2 · December 22, 2026

- Centered the scene selection controls below the gallery.
- Centered the edit and close instructions in the [Spectrum color selector](docs/screens/aura-colors.png).

![Waterfall, Spectrum and Fireplace with centered navigation hints](docs/screens/aura-gallery.png)

[View all screenshots](README.md#screenshots) · Developer preview 0.1.2 · Sequence 1002

Desktop simulation. In-car testing is pending.

## 0.1.0 · Unreleased

Development started December 21, 2026. Hardware validation is pending.

### Development package

- Gave Aura Dev its own install ID and updated the package test to check the new identity.
- Updated the source link shown during installation. Kept the original three scenes, sound defaults and artwork credits.

### Open issue

- The observed return to iDrive during audio playback is unresolved. This version preserves the existing audio and screen-focus behavior for a controlled comparison.

### Fork history

- Started the independent preview series with a new [README](README.md), original banner, build steps and roadmap. The package build defaults to the version in VERSION and sequence `1000` for this preview.
- Based on [avitek-software/nf-aura · 0.3.1](https://github.com/avitek-software/nf-aura/tree/2aca6f0f2570025c2bdeed40ac96a1f515fc1b1f) at [`2aca6f0f`](https://github.com/avitek-software/nf-aura/commit/2aca6f0f2570025c2bdeed40ac96a1f515fc1b1f). [Earlier history](https://github.com/avitek-software/nf-aura/commits/2aca6f0f2570025c2bdeed40ac96a1f515fc1b1f/) stays with the original project.
