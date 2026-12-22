<!-- SPDX-License-Identifier: MPL-2.0 -->
# Aura · Changelog

This fork tracks its own [VERSION](VERSION). The development packages use [`tg-aura`](release/package.args) to keep catalog installations separate.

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
