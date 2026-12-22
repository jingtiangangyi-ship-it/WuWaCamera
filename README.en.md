<div align="center">

# WuWaCamera

### See Wuthering Waves from a different perspective.

First person · Over the shoulder · Immersive UI

[Download](https://github.com/jingtiangangyi-ship-it/WuWaCamera/releases/tag/compat-1.0.3.3) · [简体中文](README.md) · [Installation (中文)](docs/INSTALL.md) · [Compatibility & FAQ (中文)](docs/FAQ.md)

</div>

**New 1.1 source** · [Code](source) · [Build and version mapping](BUILD.md) · [GPL-3.0-only](LICENSE)

This snapshot targets `1.0.3.84`. The previous GameBanana 1.1 used `1.0.3.19`. The GitHub download below is the older 1.0 binary. Game version 4.0 has not been tested.

---

WuWaCamera is a ReShade camera add-on for Wuthering Waves. Explore in first person, adjust your over-the-shoulder view, and reduce screen clutter with configurable immersive UI.

> **Risk notice: Using third-party mods may carry a risk of an account ban. Please consider this before use.**

![First-person gameplay example overlooking the city, with the character's hands and idle animation visible](assets/screenshots/first-person.png)

*First-person gameplay example*

## Features

- First-person camera with configurable height, field of view, and head visibility.
- Over-the-shoulder camera with adjustable framing, distance, and field of view.
- Optional dynamic flight and vehicle cameras, including banking and elastic follow. Disabled by default.
- Immersive UI with configurable visibility and HUD layout.
- In-game settings via `F11` or the WuWaCamera tab in ReShade.
- Keyboard/mouse and controller support; validation coverage is recorded per release.

## Gameplay examples

### Over-the-shoulder camera

![Over-the-shoulder gameplay example with a close character view and the street ahead](assets/screenshots/over-the-shoulder.png)

### Immersive UI

![Immersive UI gameplay example showing party information, status bars and skill icons](assets/screenshots/immersive-ui.png)

## Quick start

Requires **Windows x64**, **DirectX 12**, and **ReShade with full add-on support**.

1. [Download the Universal package](https://github.com/jingtiangangyi-ship-it/WuWaCamera/releases/download/compat-1.0.3.3/WuWaCamera-1.0-Universal.zip). CN, Bilibili and Global clients use the same ZIP.
2. Close the game and place both package files in the game's `Client/Binaries/Win64` directory.
3. Launch the game, check that ReShade has enabled WuWaCamera, and allow initialization to finish.
4. Default shortcuts: `Z` to cycle views, `F11` for settings. Existing custom bindings are preserved.

See the [installation guide](docs/INSTALL.md) for upgrades and removal.

## Version status

- Latest download: **V1.0 / `compat-1.0.3.3`**, targeting Wuthering Waves 3.8.
- One Universal package targets CN, Bilibili and Global clients. Reported working on CN; Bilibili and Global still need client-specific confirmation.
- This update improves multi-plugin compatibility, adds embedded ReShade settings, and fixes stamina-bar restoration.

## Feedback

Open an [issue](https://github.com/jingtiangangyi-ship-it/WuWaCamera/issues/new/choose) with your game version, client, mod version, input device, other add-ons, and reproduction steps. Screenshots or short clips help with visual issues. Check attachments for personal information before sharing.
