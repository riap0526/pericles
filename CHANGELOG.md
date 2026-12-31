# Changelog

All notable changes to Pericles. Downloads, with the SHA256 of each zip, are on the [Releases](https://github.com/riap0526/pericles/releases) page. To upgrade, copy `ddraw.dll`, `ddraw.syms` and the `languages` folder from the zip into the game folder, and replace the old files. This doesn't change other language packs that you have added. Keep your `zeus_engine.ini`: new settings take their defaults when they are missing, and the file's descriptions are brought up to date at the first start, with your values kept.

## 0.3.0 (2027-01-01)

### Added

- **The game's limits are raised, so cities can grow much larger.** A city can have 16,000 buildings (was 4,000), about 8,000 people and animals at once (was 2,000) and 4,000 walker routes (was 1,000). Storehouses, granaries and similar buildings still share a limit of 200. The army limit (100, including enemies) is unchanged, to keep the game balanced. You can have up to 20 armies. The original save format has no room for larger cities, so Pericles now uses its own format (`.svx`).
- **Ares can now defend your city against invasions.** With a new option on, he goes to the enemy soldiers in your city and fights them when he is out walking. The Dragon attacks them too when it is with him. Invasions become much easier to beat, so the option is off by default. Turn it on in Options > Gameplay > Gods. ([#9](https://github.com/riap0526/pericles/issues/9) by [jokermedia07](https://github.com/jokermedia07))
- **You can export your saves for the original game.** Select a save in the load window and click "Export for the original game". A copy that ends in `.sav` is written to the same folder. A city that has ever gone past the original game's limits can't be exported.
- **A bigger window for loading, saving and deleting games.** It shows 20 saved games at a time, newest first or by name, with a filter box, and each file's name and save time on the right. Saving starts with your city's name, and names can be up to 50 letters. Deleted games go to the Recycle Bin.
- **The load and save window shows the selected game's map, date, population and funds.** The map is drawn as the side panel's small map draws it, next to the city's name and the adventure. The file is read in the background, and this doesn't change it.
- **Copy and paste text in the load and save window's name and filter boxes.** Ctrl+A selects everything; Ctrl+C, Ctrl+X and Ctrl+V (or Ctrl+Insert, Shift+Delete and Shift+Insert) use the Windows clipboard.
- **You can name your saves in Chinese.** Your Windows input method now works in the name box when you save, and in the filter box when you load or delete. Its list of characters opens just below the box. To see the characters, you need a language pack with a Chinese font. You can't type Chinese in player names yet.
- **Autosave settings: how often and how many.** Options > General has two new autosave settings: save the city every 1, 2, 3, 6 or 12 months, and keep 2 to 10 autosaves. They are numbered, and _1 is always the newest. The save at the start of an episode keeps older copies too, as -old1 and -old2.
- **Replay map tells you when an episode can't be replayed.** Saved games from other players often need an adventure you don't have. The game now says what is missing and leaves your city open, instead of starting an empty city or another episode.
- **You can now set a larger display scale.** The most is 150 % on a 1920×1080 screen (was 140 %), 200 % on 2560×1440 (was 185 %) and 300 % on 3840×2160 (was 250 %). The game can also run at 1280×720. From 720 to 767 pixels high, the side panel's box with the minimap and the messages is a little shorter.
- **Language packs: play in another language and switch without restarting the game.** Put a pack in the `languages` folder next to the game and choose the language in Options > General > General. When you close the window, all text changes, including Pericles's own. Text that a pack doesn't translate stays in English. Packs for Traditional and Simplified Chinese are included. (part of [#2](https://github.com/riap0526/pericles/issues/2) by [Travahar](https://github.com/Travahar), [#8](https://github.com/riap0526/pericles/issues/8) by [Remilia-D](https://github.com/Remilia-D); Chinese translation by [Remilia-D](https://github.com/Remilia-D))
- **You can make your own language pack: there is a guide, and Pericles checks the pack for you.** Its report lists the lines that are missing, wrong, out of date or too long. It also gives you files with the English text of both Pericles and the game, for you to fill in. See [Making a language pack](docs/LANGUAGE_PACKS.md).
- **A Credits button shows who translated your language packs, reported bugs or suggested improvements.** It is in Options > General.
- **You can close the world map with a right-click.** Right-click the background around the map to go back to your city, even if a city is selected. On the map itself, a right-click first deselects the selected city, as before; if no city is selected, it closes the map. The map where you choose a colony's location is unchanged. ([#1](https://github.com/riap0526/pericles/issues/1) by [Travahar](https://github.com/Travahar))

### Changed

- **The original game can't open saves made with this version unless you export them.** Every save is now in Pericles's own format (`.svx`). Your original saves still open in Pericles.
- **Autosave speed.** An autosave takes less than a tenth of a second instead of a third to half a second, so the game no longer stops for a moment.
- **The game starts faster.** On our test computer, the window now appears after about 1 second instead of about 10.
- **The white strip under the top bar is removed by default.** The city and maps start right below the bar. You can bring the strip back in Options > General > Interface.
- **The side panel's title is now white when you can click it.** It turns yellow when you point at it. Before, it was dark until you pointed at it. ([#10](https://github.com/riap0526/pericles/issues/10))

### Fixed

- Gods often threw missiles without their attack sound: the original game plays it on one animation frame that gods at full speed skip. It now plays with each throw. ([#7](https://github.com/riap0526/pericles/issues/7) by [jokermedia07](https://github.com/jokermedia07))
- With the city zoomed out, a selection frame that reached the right or bottom part of the view selected no soldiers; those selected before walked there instead. Now it works.
- In windowed mode, the game could open where you couldn't see it, for example after you unplugged a monitor. The window now opens in the center of the screen instead.
- In windowed mode, the window's position wasn't remembered on a monitor to the left of or above your main one. Now it is.
- The sliders for display scale, starting city zoom and world map scale went up to values that did nothing. Each now stops at the highest value that makes a difference.
- If you last played the original game in its own window mode, the game ran at 640×480 the first time you used Pericles. It now uses your resolution setting.
- If the environment variable SDL_VIDEODRIVER was set in Windows, the game could start without a picture. Pericles now ignores that variable.
- Your settings could be lost if another program had the settings file open when the game started. Pericles now leaves the file alone, uses the default settings and tells you.
- If the settings file was saved as Unicode (UTF-16), for example in Notepad, Pericles used the default settings without telling you. It now reads the file correctly.
- If another program had locked your home city's file when you won a colony, the home city wasn't loaded. Pericles now keeps trying for about a second.

### Original game bug fixes

- Gods attacked several times slower than other figures in battle. Their animations now move one step every game tick, as with the community animation fix. ([#7](https://github.com/riap0526/pericles/issues/7) by [jokermedia07](https://github.com/jokermedia07))
- With several gods in your city, a god that appeared often played another god's sound, or no sound. Each god now plays its own. ([#7](https://github.com/riap0526/pericles/issues/7) by [jokermedia07](https://github.com/jokermedia07))
- Over time, fewer people could be out in your city at once. Loading a city now brings the lost room back.
- Ares disappeared for good if the army he joined came home without fighting. He now returns within a game month, even in older saves.
- Curly quotation marks and accented letters such as à, ä and Ç showed as other letters or not at all. They now show correctly. ([#2](https://github.com/riap0526/pericles/issues/2) by [Travahar](https://github.com/Travahar))
- Accented letters and signs such as ß stood higher or lower than the letters around them. They now line up.
- The English text had more than 200 mistakes, such as misspellings or the wrong leader's name. Pericles now shows the corrected text ([full list](docs/ORIGINAL_TEXT_FIXES.md)).
- The employee line in granary, storehouse and trading post windows was too close to the top of its box. It is now lower.
- The titles of help pages were a little to the right of the center of their windows. They are now centered.
- Accents on capital letters in help page titles were drawn over the window's frame. The titles are now lower, so the accents fit.
- Custom adventures with different folder and .pak file names could be missing from the list, open as an empty black map or crash. ([#8](https://github.com/riap0526/pericles/issues/8) by [Remilia-D](https://github.com/Remilia-D))
- When about 40 or more custom adventures were installed, some were missing from the list. Up to 1,000 are now listed. ([#8](https://github.com/riap0526/pericles/issues/8) by [Remilia-D](https://github.com/Remilia-D))
- Replay map and Replay episode went back to the episode you had started most recently, even after you loaded a game from another episode.
- After a save failed because its file couldn't be written, opening the world map could crash the game. This no longer happens.
- A damaged `.sav` could open as a broken city. A message now says it's damaged, and the city you were playing stays open.
- Some animations could freeze if you started the game after Windows had run for about 25 days without a restart. They now play normally. ([#8](https://github.com/riap0526/pericles/issues/8) by [Remilia-D](https://github.com/Remilia-D))
- Closing the window while a message box was open left the game running in the background. The game now closes the box and exits.
- Saves whose names had letters Windows wasn't set up for, such as Chinese, couldn't be opened. You can now load, export and delete them.
- Opening the Distribution page could crash the game if your city traded 16 kinds of goods and had 388 or more messages.
- Loading a colony could replace a large home city with an incomplete copy. Pericles now keeps the complete city if possible, or warns you.

### Upgrade notes

- Before you remove Pericles or go back to an older version, export the saves you want to keep. The original game and older versions of Pericles can't open `.svx` files.
- Your `.sav` files still open. When you save under the name of one, the old file goes to the Recycle Bin.
- If your display scale was set higher than your screen allowed, the game used the largest scale that fit. The largest scale that fits is now higher, so everything may look a little larger. For example, on a 2560×1440 screen, a setting of 200 % gave you 185 % before and now gives you 200 %. To keep the old size, set it to 185 %. Auto does not change. If you set a fixed resolution less than 768 pixels high, the game raised the height to 768 before. Now it only raises heights below 720, to 720. For example, 1280×720 ran at 1280×768 before and now runs at 1280×720.
- A shortcut that starts the game with one of your saves (`Zeus.exe /sg=Save\...\name.sav`) still works. When you save under that name, the old `.sav` goes to the Recycle Bin, and the shortcut then opens the new `.svx` instead. If the shortcut names the `.sav` and both files are there, Pericles opens the newer one. A shortcut can also name the `.svx` file itself.
- The regular autosaves now have numbered names (`autosave_history_1.svx`, `_2` and so on) instead of `autosave_history.sav`. Without Pericles, the game writes its own names again. If one of your own saves has a name like these, such as `autosave_history_5` (or `autosave_5`, the name outside an adventure), rename it before you play with this version. Pericles can't tell it from an autosave and will delete it, sometimes at the first autosave, without using the Recycle Bin.
- New settings: `language`, `remove_top_bar_strip` and `save_window_sort` in `[ui]`; `ares_defends`, `autosave_interval` and `autosave_count` in `[gameplay]`. They take their defaults when they are missing; no setting was renamed.

## 0.2.0 (2026-12-04)

### Added

- **Old messages are deleted automatically when the message list is full.** The game keeps at most 1,000 messages. Once the list was full, the original dropped every new message, so requests, tributes and other news never appeared. Now the oldest message is removed to make room. You can switch back in Options > General > Messages.
- **Game speed, pause and info below the side panel.** With the game drawn taller than about 820 pixels: the game speed, a Pause button, unemployment, enemy armies on their way, your sanctuaries and heroes. The taller, the more is shown. Turn it off in Options > General > Interface, and the side panel's marble goes down to the bottom.
- **Colorblind mode.** Colors that are easier to tell apart while you place a building. In the game, green and red show where you can and can't build. With the new setting on, they are blue and dark gray. Off by default: Options > Video > City.
- **A "Check for updates" button.** Options > General shows your version of Pericles and has a button that opens the page of the latest version in your browser. Pericles itself does not use the internet.

### Changed

- **Clearer speed and frame settings.** The two game speed settings and Frame output are now described in plain words. Your settings stay the same.

### Fixed

- On some maps, the minimap in the side panel left a gap at the edge of its box. Now it always reaches the edges.
- In Options > General > Interface, the Side panel setting and its two choices now have their own tooltips.
- The log file could grow by gigabytes when the game stood at a menu or a message for several minutes. Now it stays small.

### Original game bug fixes

- Items in the File and Options menus at the top of the screen could only be clicked near their left edge. Now the whole row works.

### Upgrade notes

- New settings: `message_list_full` in `[gameplay]`, `colorblind_mode` in `[video]` and `side_extras` in `[ui]`. They take their defaults when they are missing; no setting was renamed.

## 0.1.0 (2026-11-23)

The first release, for the English *Zeus + Poseidon* from GOG and Steam. More about each feature is in [docs/FEATURES.md](docs/FEATURES.md).

### Highlights

- **No display mode changes.** The game runs in a borderless full-screen window at your desktop resolution and is scaled up sharply. Sharp, nearest-pixel and smooth scaling switch at once in Options > Video.
- **Any resolution.** The game runs at your screen's resolution: the side panel and top bar reach the edges of the screen, the city fills the rest, and dialogs are centered.
- **Display scale for every screen.** 100–250 % or *Auto* makes the city, menus, briefings and loading screens bigger together. Menus are shown in a frame, over a blurred picture of your last city, a picture of your own, or black.
- **Smooth frame rate.** The picture updates at your monitor's refresh rate instead of about 20 times a second. The game's own timing, for the simulation and the animations, stays the same.
- **Animations at their designed speed.** On today's computers, the gods, heroes and urchin collectors moved slowly or unevenly, and some buildings far too fast. Pericles fixes the cause in the game's timing, for every building and person.
- **Windowed mode.** F5 or Alt+Enter switches between full screen and a window you can move, resize and maximize. Its size and position are remembered.
- **World map** at its own size or larger, centered over a blurred copy of itself or over your city (Options > Video > World map).
- **A new side panel, modeled on Emperor: Rise of the Middle Kingdom's.** The minimap is always shown, in a larger box that can also show several messages at once (Tab switches). Without the tabs, the information area is taller; names appear in the game's own tooltips. Information windows open next to the cursor. The original panel is one setting away.
- **Options window.** F6 opens a settings window in the game's own style, with the game's settings and Pericles's together on General, Video and Audio pages. It is also in the Options menu, and replaces Activision Website on the main menu.
- **Key rebinding** in Options > Hotkeys. Almost every key can be changed, with two keys per action; Ctrl, Shift, Alt and the mouse side buttons work too. The defaults are the original's, and "Game paused" shows your pause key.
- **Overlay keys.** Each overlay (supplies, water, hygiene, unrest, taxes, appeal and the others) has a key of its own, which the original does not have. They can be changed in Options > Hotkeys.
- **Esc closes windows**, like a right click, and answers No in confirmation boxes. In the city, it first drops the building tool or the selected troops, then opens the Pause menu. On the main menu, it asks before quitting.
- **Pause menu.** Continue, Replay map, Load, Save and Delete adventure, Options, Exit to main menu and Exit game, with the game paused while it is open. The editor has one too, with its own File menu items.
- **Difficulty and auto defend in Options.** While you play a city, Options > General > Difficulty has both, besides the game's own Options menu items. Difficulty changes one level at a time, as the game does it.
- **New players start at 80 % game speed and 50 % scroll speed**, which suit smooth scrolling better than the original's 90 % and 60 %. If you have played before, your settings stay the same.
- **Skip the intro movie** in Options > General, from the next start. The game's own files are not changed.
- **Messages in the game's message boxes.** "Screenshot saved", the zoom level and Pericles's other notices appear at the top of the city, like the game's own.
- **Smooth scrolling.** The city scrolls pixel by pixel and eases in and out. Each scroll speed setting has its own steady speed, the same on every computer.
- **City zoom with the mouse wheel**, from 50 % to 150 %, toward the cursor. A "Zoom" message shows the level, and the middle mouse button goes back to 100 %. The starting zoom is in Options > Video.
- **Drag scrolling.** Hold the middle mouse button over the city and move the mouse: the city follows it. A click without moving goes back to 100 % zoom. It works in the editor too.
- **Edge scrolling width.** How close to the edge of the screen the cursor has to be to scroll the city: 1 pixel as in the original, up to 20, or 0 for none (Options).
- **Steady game speed.** A big city at a high resolution runs at the speed you set, because Pericles catches up on missed simulation steps, as Augustus does. Time in a window or the Pause menu is not caught up.
- **A steady 100 % speed**, one step above 90 %, instead of as fast as the computer can draw. The city also keeps running while you scroll. Both can be switched back to the original.
- **Master volume and mute** for all music and sounds (Options > Audio). The game's own volume settings are kept.
- **Music and sounds pause when you switch away** (Alt+Tab, another window, minimizing) and go on where they were when you come back. The original stops them and starts another song.
- **Ambient sounds at a steady rate**, about one every two seconds on any computer and at any resolution. In the original, the rate depends on how fast the game runs.
- **Nature sounds without stutters.** The game's 3D sounds of wind and bells made the city stop for about a fifth of a second every ten seconds or so. Pericles plays them itself, in stereo, the way the game designed them.
- **Full city and minimap screenshots.** F10 saves the whole city as one PNG at the game's normal size, without the interface; Shift+F10 saves the minimap. Both are also in the File menu.
- **Screenshots and problem reports.** F11 saves a screenshot to `shots\` without slowing the game down. F12 marks the log and saves pictures to attach to a bug report.
- **Debug panel** (Insert), with the settings for testing and for fixing the display if something goes wrong, and the folder where Pericles keeps its files.
- **The adventure editor at your resolution.** Its world map and the city you edit run at your resolution, the city with the side panel down to the bottom of the screen. The editor's main screen is framed at 1024×768.
- **A notice for other versions of the game.** With any `Zeus.exe` other than the English GOG and Steam release 2.1.4.0, "Untested Zeus.exe" shows for 20 seconds at the start.
