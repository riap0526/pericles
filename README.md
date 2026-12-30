**English** | [繁體中文](docs/zh-TW/README.md) | [简体中文](docs/zh-CN/README.md)

# <img src="icon/icon.png" width="48" align="absmiddle" alt=""> Pericles

**Modern display and quality-of-life improvements for *Zeus: Master of Olympus* and *Poseidon* (2000–2001).**

| Platform        | Latest release                                                                                                                                             |
| --------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Windows 10 / 11 | [![Download](https://img.shields.io/github/v/release/riap0526/pericles?label=Download&color=0a7bbb)](https://github.com/riap0526/pericles/releases/latest) |

On the release page, download **`pericles-<version>.zip`**, not "Source code (zip)": the source code has no `ddraw.dll`. Then see [Installation](#installation).

Pericles adapts the original game to modern computers without changing its installed files. It works at any resolution, with features such as larger text and menus, city zoom, and much larger cities. You can adjust most features in the Options window, and future versions will add more.

Like other community projects for this series of city-building games, it is named after a historical leader: Pericles, the Athenian statesman who had the Parthenon built.

**Languages:** English, Traditional Chinese and Simplified Chinese. The [translation progress](docs/TRANSLATIONS.md) page shows how much of each is translated.

If you also play *Emperor: Rise of the Middle Kingdom*, you may like the sister project, [Yongle](https://github.com/riap0526/yongle): it is built on the same engine and with the same approach as Pericles.

![A city at 2560×1440 with Pericles (display scale 100%)](screenshots/city-1440p.webp)
*A city at 2560×1440 with Pericles, display scale 100%. Click any screenshot for full size.*

<details>
<summary>For comparison: the original game at 1024×768</summary>

![The original game at 1024×768](screenshots/compare-1024.webp)

</details>

## Features and Roadmap

See **[docs/FEATURES.md](docs/FEATURES.md)** for details and screenshots of each feature.

See **[docs/ROADMAP.md](docs/ROADMAP.md)** for what is planned next and what comes later.

See **[CHANGELOG.md](CHANGELOG.md)** for what changed in each release.

- **No display mode changes:** the game runs in a borderless full-screen window at your desktop resolution, scaled up sharply.
- **Smooth frame rate** at your monitor's refresh rate. The game's own timing doesn't change.
- **Any resolution:** the side panel, top bar, city and dialogs fit your screen, and a display scale (100–300% or *Auto*) makes everything bigger, menus and loading screens included.
- **A side panel modeled on Emperor's**, with a box at the bottom that shows the minimap or the city's messages (press Tab to switch). If you prefer the game's own side panel, switch back in Options > General > Interface.
- **Game speed, pause and info below the side panel**, when the game is drawn taller than about 820 pixels.
- **Colorblind mode** for the building preview: colors that are easier to tell apart (Options > Video > City).
- **Animations at their designed speed** for every building and person. On today's computers, the original moves the gods too slowly and some buildings far too fast; Pericles fixes both.
- **Menus, loading screens and the world map** are shown in a frame, over a blurred picture of your city.
- **Windowed mode** (F5 or Alt+Enter). You can resize the window, and its size and position are remembered.
- **Smooth scrolling** of the city, with a steady speed for each scroll speed setting.
- **City zoom** with the mouse wheel (50–150%, less on small maps), toward the cursor. The middle mouse button goes back to 100%.
- **Drag scrolling** with the middle mouse button.
- **Options window** (F6) with the game's settings and Pericles's together.
- **Language packs:** play in Traditional or Simplified Chinese, or put another translation in the `languages` folder. You choose the language in the Options window and can switch while you play.
- **Key rebinding** for almost every key, with two keys per action, and **overlay keys**.
- **Esc closes windows** and opens a **Pause menu** in the city.
- **Larger cities:** room for far more than 4,000 buildings, and for about four times as many people and animals out on the map at once.
- **Better saved game management:** a bigger load, save and delete window with sorting and a filter, a preview of the selected game (its map, date, population and funds), copy and paste in the name box, deleted games go to the Recycle Bin, and saves can be exported for the original game.
- **Difficulty and auto defend** in Options, too.
- **Optional gameplay changes**, all off by default, such as how the gods behave. See Options > Gameplay in the game.
- **Steady game speed:** a big city at a high resolution no longer runs slower than the speed you set, and 100% is a steady speed, one step above 90%, instead of as fast as your computer can draw.
- **Sound:** a master volume, music and sounds that pause when you switch to another program, ambient sounds at a steady rate, and the game's 3D nature sounds without the stutters they caused.
- **Screenshots** (F11), **full city and minimap screenshots** (F10, Shift+F10) and **problem reports** (F12).
- **The adventure editor's world map** at your resolution too.

## How it works

Pericles's code is in a single file, `ddraw.dll`, which the game loads from its own folder when it starts. The other files you copy with it are a settings file, the language packs, and a file that lets the log show more detail about errors. While you play, Pericles also creates files of its own, such as the log and your screenshots (see [where they are](docs/FAQ.md#where-are-pericless-files)).

Pericles replaces the game's DirectDraw with its own (Direct3D 11 or 9 through SDL3) and changes the original `Zeus.exe` in memory only. The game's installed files are never modified. When you save, Pericles writes a file in its own format (`.svx`). In the load window, you can export most saves as a `.sav` copy for the original game, but not a city that has ever gone past the original game's limits, even if you make it smaller again. If one of Pericles's features runs into an error, that feature turns itself off and the game carries on as the original would.

To go back to the original game, first export the saves you want to keep, then delete `ddraw.dll` (the [FAQ](docs/FAQ.md#are-my-saved-games-safe-can-i-go-back-to-the-original-game) has all the steps). A full reimplementation that no longer needs `Zeus.exe` is a long-term goal.

**The original art stays as it is:** Pericles uses only the game's own images, and no AI-generated or AI-upscaled ones. Text that the game's own fonts can't show, such as Chinese, is drawn with open-source fonts that come with the language packs.

## Requirements

- The **English** *Zeus + Poseidon* (*Zeus: Master of Olympus* with its expansion *Poseidon*), `Zeus.exe` version 2.1.4.0, as sold by **GOG** and **Steam**: both have the same `Zeus.exe` (SHA256 `382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57`). They only sell the English edition. Other languages were only sold on the original retail CDs: Pericles may work with them, but it may have problems, or some of its features may not work.
- Use an unmodified `Zeus.exe`: an exe changed by another tool (a widescreen patch, say) may not work or may cause problems. With any `Zeus.exe` other than the one above, Pericles shows "Untested Zeus.exe" at the top of the screen for 20 seconds at the start (see the [FAQ](docs/FAQ.md#which-versions-of-zeus-does-pericles-work-with)).
- Windows 10 or 11 and a graphics card with Direct3D 11.

## Installation

1. Download `pericles-<version>.zip` from the [latest release](https://github.com/riap0526/pericles/releases/latest) (not "Source code (zip)") and unpack it. `ddraw.dll` has no digital signature, so antivirus or SmartScreen may warn about it; you can check the zip against the SHA256 on the release page.
2. Copy `ddraw.dll`, `ddraw.syms` (it helps the log describe errors), `zeus_engine.ini` (the settings) and the `languages` folder (the Chinese language packs) into the game folder (the folder with `Zeus.exe`; on Steam: right-click the game > Manage > Browse local files). If the folder already has a `ddraw.dll` from another tool (cnc-ddraw, dgVoodoo and so on), back it up first: only one can be used.
3. Start the game as usual (from GOG Galaxy and Steam too).

**Upgrade:** copy `ddraw.dll`, `ddraw.syms` and the `languages` folder from the new zip into the game folder, and replace the old files. Keep your `zeus_engine.ini`; Pericles brings it up to date at the first start. This doesn't change other language packs that you have added.

**Uninstall:** export the saves you want to keep (see the [FAQ](docs/FAQ.md#are-my-saved-games-safe-can-i-go-back-to-the-original-game)), then delete `ddraw.dll`. The **[FAQ](docs/FAQ.md)** says which other files Pericles creates and where they are.

## Keys

Pericles's keys (the defaults):

| Key             | Action                                                                                                                      |
| --------------- | --------------------------------------------------------------------------------------------------------------------------- |
| Esc             | Close a window or go back. In the city: drop the building tool, or open the Pause menu. On the main menu: quit (asks first) |
| F6              | Open / close Options                                                                                                        |
| F5 or Alt+Enter | Switch between full screen and a window                                                                                     |
| F10             | Full city screenshot to `shots\`                                                                                            |
| Shift+F10       | Minimap screenshot to `shots\`                                                                                              |
| F11             | Screenshot to `shots\`                                                                                                      |
| F12             | Problem report (when something looks wrong)                                                                                 |
| Insert          | Open / close the debug panel                                                                                                |
| Tab             | With Pericles's side panel: switch its box between the minimap and the messages                                             |
| Mouse wheel     | Over the city: zoom in and out. Over the side panel: change the building category, as in the original                       |
| Middle button   | Over the city: hold and move to drag the city; click to zoom back to 100%                                                   |

The game's own keys work as in the original, and the overlays have keys of their own (see [FEATURES](docs/FEATURES.md#controls)). Almost all of them, and Pericles's keys above, can be changed in **Options > Hotkeys**, with a second key for each action. You can't change the game's developer and cheat keys, the keys used for typing text, or Esc, Enter, F5, Alt+Enter, the mouse wheel and the middle button.

## Settings

Most settings are in **Options** (on the main menu, in the Options menu of the city and the editor, or F6), together with the game's own options. The **debug panel** (Insert) has the settings for testing and for fixing the display when something goes wrong. All of Pericles's settings are also in `zeus_engine.ini`, which explains each one; a missing file or setting means the default.

## Known issues

Questions about where Pericles's files are, the intro movie or the renderer? See the **[FAQ](docs/FAQ.md)** first.

The full list is in **[docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md)**. The main points:

- On laptops and slower computers, a **higher display scale** (or *Auto*) helps performance most, because the game is then drawn at a lower resolution.
- Game copied under `C:\Program Files (x86)` by hand: Pericles's files are in **`Documents\My Games\Pericles`**, not in the game folder. GOG Galaxy and Steam installs keep them in the game folder (see the [FAQ](docs/FAQ.md)).
- Tested on AMD graphics and Intel integrated graphics so far; NVIDIA graphics, real 4K monitors and more than one monitor have not been tested yet.

## Reporting problems

Please open an issue on GitHub with the [**Bug report** form](https://github.com/riap0526/pericles/issues/new/choose). In short: close the game, delete `ddraw_proxy.log` in Pericles's folder (the game folder, or `Documents\My Games\Pericles`; see the [FAQ](docs/FAQ.md)), start the game again, reproduce the problem and press **F12** the moment you see it, then send the new `ddraw_proxy.log`, the pictures in the `shots` folder whose names begin with `report`, and your `zeus_engine.ini`, with what you did, what you saw, your screen resolution, Windows version and graphics card.

## Building and Contributing

See **[docs/BUILDING.md](docs/BUILDING.md)** for the tools, the build steps, the offline tests and the code layout.

See **[CONTRIBUTING.md](CONTRIBUTING.md)** for how to propose changes and the rules contributions follow.

See **[docs/LANGUAGE_PACKS.md](docs/LANGUAGE_PACKS.md)** for how to translate the game and Pericles into your language.

## Credits

- **[Augustus](https://github.com/Keriew/augustus)** and **[Julius](https://github.com/bvschaik/julius)** (both AGPL-3.0): Pericles uses code from both, for smooth scrolling and for saved games. Many features were modeled on Augustus.
- **[OpenRCT2](https://github.com/OpenRCT2/OpenRCT2)** and **[Akhenaten](https://github.com/dalerank/Akhenaten)**: the approach of starting inside the original program, and how to read the game's own images.
- *Zeus: Master of Olympus* and *Poseidon* were made by Impressions Games and published by Sierra.

**[docs/CREDITS.md](docs/CREDITS.md)** has the full list: other projects and libraries, the icon, the translators, and everyone who reported problems or suggested improvements.

## Disclaimer

Pericles is an unofficial fan project. It is not affiliated with or endorsed by the owners of *Zeus: Master of Olympus* and *Poseidon*. You need your own copy of the game; Pericles contains none of its files.

Developed with AI assistance. Every stage of development is playtested in the game before release. Use it at your own risk and keep backups of your saves.

## License

Pericles is licensed under the **GNU Affero General Public License v3.0** — see [LICENSE](LICENSE). Third-party components keep their own licenses; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
