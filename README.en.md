<div align="center">

# WuWaCamera

### See Wuthering Waves from a different perspective.

First person · Over the shoulder · Immersive UI

**by BEILV123**

[简体中文](README.md) · [Installation (中文)](docs/INSTALL.md) · [Compatibility & FAQ (中文)](docs/FAQ.md)

</div>

---

> **Private preview draft.** This repository is not public and contains no downloadable mod package yet. Gameplay media will be added after selection.

WuWaCamera is a ReShade camera add-on for Wuthering Waves. Explore in first person, adjust your over-the-shoulder view, and reduce screen clutter with configurable immersive UI.

## Features

- First-person camera with configurable height, field of view, and head visibility.
- Over-the-shoulder camera with adjustable framing, distance, and field of view.
- Optional dynamic flight and vehicle cameras, including banking and elastic follow. Disabled by default.
- Immersive UI with configurable visibility and HUD layout.
- In-game settings via `F11`. The latest maintenance candidate also includes a ReShade settings tab.
- Keyboard/mouse and controller support; validation coverage is recorded per release.

## Quick start

Requires **Windows x64**, **DirectX 12**, and **ReShade with full add-on support**.

1. Download a confirmed release when packages become available here.
2. Close the game and place both package files in the game's `Client/Binaries/Win64` directory.
3. Launch the game, check that ReShade has enabled WuWaCamera, and allow initialization to finish.
4. Default shortcuts: `Z` to cycle views, `F11` for settings. Existing custom bindings are preserved.

See the [installation guide](docs/INSTALL.md) for upgrades and removal.

## Version status

- Confirmed stable baseline: **V1.0 / `v1.0.2-38-stable`**, targeting Wuthering Waves 3.8.
- One Universal package targets CN, Bilibili, and Global clients. The stable baseline has in-game confirmation on CN; Bilibili and Global still need client-specific confirmation.
- Latest maintenance candidate: **`compat-1.0.3.3`**. Reported working on CN; it has not been designated a new stable release.
- Candidate changes cover multi-plugin compatibility, embedded ReShade settings, and stamina-bar restoration.

## Feedback

Open an [issue](https://github.com/jingtiangangyi-ship-it/WuWaCamera/issues/new/choose) with your game version, client, mod version, input device, other add-ons, and reproduction steps. Screenshots or short clips help with visual issues. Check attachments for personal information before sharing.

## Credits

Created by **BEILV123**, with thanks to players providing testing feedback and the [ReShade](https://reshade.me/) project.

Gemini and Codex assisted with development and documentation. The author directs the work and performs in-game acceptance testing.

An unofficial community project. This repository currently contains presentation and user documentation; source availability and licensing will be decided separately.
