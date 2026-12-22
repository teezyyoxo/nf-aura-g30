<!-- SPDX-License-Identifier: MPL-2.0 -->
<p align="center">
  <img src="docs/hero.jpg" alt="Aura · G30 edition for NBT Evo" width="1200" />
</p>

<p align="center">
  <a href="CHANGELOG.md"><img src="docs/status.svg" alt="Preview 0.1.2 · NBT Evo · Bridge 1.7 · MPL-2.0" width="491" /></a>
</p>

<p align="center">
  <strong>Settle in for a minute.</strong><br />
  Choose a fireplace, a waterfall or a ribbon of color for the center screen while parked.
</p>

<p align="center">
  <a href="#pick-a-scene">Pick a scene</a> &nbsp;·&nbsp;
  <a href="#screenshots">Screenshots</a> &nbsp;·&nbsp;
  <a href="#build">Build</a> &nbsp;·&nbsp;
  <a href="#roadmap">Roadmap</a> &nbsp;·&nbsp;
  <a href="CHANGELOG.md">Changelog</a>
</p>

> [!IMPORTANT]
> **Developer preview.** This fork uses [`tg-aura`](release/package.args) and appears as **Aura Dev**. No signed build has been published. Modifying the head unit can disable it and require professional recovery. Read the [disclaimer](DISCLAIMER.md) before testing. Use the controls only while parked.

## Pick a scene

| Scene | Picture | Audio |
| --- | --- | --- |
| **Spectrum** | Animated bars with reflections and a color you can save | Generated motion, no microphone input |
| **Fireplace** | A looping hearth | Wood crackle, on by default |
| **Waterfall** | A stream falling over red rock | Running water, on by default |

Turn the controller to browse and push to open a scene. Turn or push again to reveal its controls. **BACK** returns to the gallery. Hold **BACK** to quit.

## Screenshots

These 0.1.2 desktop captures show the gallery and the Spectrum controls. Turn to choose a scene and press to open it. In Spectrum, select **Colour** to bring up the strip below the bars.

**Scene gallery**

![Waterfall, Spectrum and Fireplace with centered navigation hints](docs/screens/aura-gallery.png)

**Spectrum · color selection**

![Spectrum bars above the manual color selector and its centered instructions](docs/screens/aura-colors.png)

Original scene previews · [Spectrum](docs/screenshots/spectrum.jpg) · [Fireplace](docs/screenshots/fireplace.jpg) · [Waterfall](docs/screenshots/waterfall.jpg)

## Sound and screen focus

Fireplace and Waterfall temporarily take over audio while their sound is on. Switch sound off or leave the scene to give the audio back. Spectrum uses a generated signal, so it can run without a microphone.

This preview gives Aura a separate installation and settings space. An unexpected switch back to FM or iDrive is still under investigation. The first comparison is the same scene with sound off, then on, while parked.

## Build

Use the [pinned SDK](https://github.com/NBTFoundry/sdk/tree/1c89b17162843991188926f11808a03bb4c6a52a) in `../sdk` with its submodules. The full Linux build needs Python 3, GCC and the X11, EGL and GLES development headers.

```sh
git submodule update --init --recursive
make host test
./build/nbt-aura-host
```

For the head unit, run `make -C ../sdk toolchain` once, then `make module`. Signing is a separate step. See the [original build and usage notes](https://github.com/avitek-software/nf-aura/blob/2aca6f0f2570025c2bdeed40ac96a1f515fc1b1f/README.md) for additional dependencies and background.

## Roadmap

- [x] Separate the development package and its settings from the catalog app.
- [ ] Record screen focus during an audio handoff on NBT Evo.
- [ ] Verify that reopening the gallery restores the selected color after a restart.

## Credits

This independent [NBT Manager](https://github.com/NBTFoundry/manager) fork starts from [avitek-software/nf-aura](https://github.com/avitek-software/nf-aura/tree/2aca6f0f2570025c2bdeed40ac96a1f515fc1b1f) · [MPL-2.0](LICENSE). Fireplace adapts Larvis’s *Kaminfeuer* under [CC BY-SA 4.0](legal/fireplace.txt). [Waterfall footage](legal/waterfall.txt) is MPL-2.0. Both sounds are CC0 recordings by Joseph Sardin, BigSoundBank. See [all notices](legal/NOTICE.txt).

---

<p align="center">
  <strong>G30 &nbsp; / &nbsp; NBT Evo</strong><br />
  <a href="https://github.com/teezyyoxo/mdeck-engine-codes-g30">MDeck Engine Codes</a> &nbsp;·&nbsp; <a href="https://github.com/teezyyoxo/mdeck-gauges-g30">MDeck Gauges</a> &nbsp;·&nbsp; <a href="https://github.com/teezyyoxo/mdeck-shift-g30">MDeck Shift</a> &nbsp;·&nbsp; <a href="https://github.com/teezyyoxo/nbt-manager-decks-g30">NBT Manager Decks</a><br />
  <a href="https://github.com/teezyyoxo/bmw-evo-compass-g30">Compass</a> &nbsp;·&nbsp; <a href="https://github.com/teezyyoxo/nf-gauges-g30">Gauges</a> &nbsp;·&nbsp; <a href="https://github.com/teezyyoxo/nf-diagnostics-g30">Diagnostics</a> &nbsp;·&nbsp; <strong>Aura</strong>
</p>
