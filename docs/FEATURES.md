# Features

Back to the [README](../README.md). Most settings are in the Options window (F6, the Options menu in the city and the editor, or the main menu). All of them are also in `zeus_engine.ini`. See [Settings](../README.md#settings).

Everything here works in *Zeus* and in *Poseidon* alike.

## Display

- **No display mode changes.** Your desktop resolution stays as it is. The game runs in a borderless full-screen window and is scaled up sharply (nearest pixels, with a one-pixel blend at the edges). You can also pick plain nearest pixels or smooth scaling (Options > Video > Scaling).

- **Smooth frame rate.** The picture updates at your monitor's refresh rate instead of the original's ~20 frames a second. The game's own timing (simulation, animations) doesn't change.

- **Animations at their designed speed.** On today's fast computers, the original's animations go wrong in two ways, and Pericles fixes both where they start, in the game's own timing:
  - **People** (gods, heroes, urchin collectors and many others) animate slowly or unevenly. Their animations only move on when a simulation step falls on the moment a timer is due, and the timers were made for computers that drew about 20 pictures a second. Pericles gives the simulation its own clock, so every person animates at the speed the game's art was made for. Gods are the exception: a god strikes only when its attack animation has finished, so at the art's speed the gods fought several times slower than everyone else. Their animations move one step every simulation step instead, as the community animation fix does.
  - **Some buildings** (hippodrome spectators, trading posts and others) animate far too fast, because they move on every time the city is drawn, hundreds of times a second today. Pericles counts the city's drawing as a computer of the time did, about 20 times a second, while the picture still updates at your refresh rate.

  This covers every building and person, and changes nothing in `Zeus.exe`. An earlier community patch (2018) changed 70 bytes of `Zeus.exe` so that 20 kinds of people move on every simulation step: they no longer stall, but run faster than designed, and the buildings stay too fast.

- **Any resolution.** The game runs at your screen's resolution divided by the display scale (100–300 % in 5 % steps, or *Auto*, which makes it 1080 pixels high on bigger screens, e.g. 1920×1080 on a 2560×1440 monitor). The smallest size is 1024×720. A scale that would make the game smaller is lowered to the largest one that fits: 150 % on a 1920×1080 screen, 200 % on 2560×1440 and 300 % on 3840×2160. From 720 to 767 pixels high, the side panel's box with the minimap and the messages is a little shorter. The side panel and top bar reach the edges of the screen, the city fills the rest, and dialogs are centered. Without Pericles, the game starts at its own 1024×768 as before.

- **Every screen uses the display scale.** Menus, briefings and loading screens get bigger along with the city. They are shown in a frame instead of stretched, and only made smaller if they don't fit. Around the menus you can have a blurred, darkened picture of the last city you played (or a picture of your own, see [MENU_BACKGROUND.md](MENU_BACKGROUND.md)), the game's own panel pattern, a fret border with black around, or black like the original (*Menu screens*).

  ![The main menu over a blurred picture of the last city](../screenshots/main-menu.webp)

- **World map** at its normal size or bigger (to fit the screen, or by a percentage), centered over a blurred copy of itself or over your city. The campaign map and the adventure editor's world map are shown the same way, always over the blurred map. You can close the world map with a right-click. If a city is selected, a right-click on the map itself deselects it first.

  ![The world map at its normal size](../screenshots/world-map.webp)

- **Windowed mode**: F5 or Alt+Enter. You can move, resize and maximize the window, and the game adjusts to the new size. The window's size and position are remembered. You can also keep the mouse cursor inside the window.

- **The white strip under the top bar is removed.** To bring it back, turn off *Remove strip under the top bar* (Options > General > Interface).

- **Information window position.** You can choose where a building's information window opens: as in the original, in the center, or next to the cursor (default).

## Side panel

- **A side panel modeled on Emperor's** (default; Options > General > Interface switches back to the game's own):
  - The minimap is always shown, in a larger box at the bottom. The box can show the city's messages instead, several at a time; click one to open it. A button by the box, or **Tab**, switches between the two.
  - The tabs are gone: the title, the overlay buttons and the information area move up, and the information area is taller. Click the title to open or close the report (a title you can click is white, and yellow when you point at it).
  - The names of the categories, buttons and buildings appear in the game's own tooltips, following *Balloon help* in the Help menu. The costs under the building buttons stay.
  - The same layout is used for the side panel of your troops and ships, and the world map and campaign map side panels match it. On screens taller than 768 pixels, the space below is filled with the game's own panel, or with the side panel's marble (see Game speed, pause and info below the side panel).

  ![The game's own side panel (left) and Pericles's (right)](../screenshots/side-panel.webp)
  *Left: the game's own side panel. Right: Pericles's, with the minimap in the box at the bottom.*

- **Game speed, pause and info below the side panel.** The space below the side panel shows the game speed in percent, with arrows to change it (10 to 100 %, as in the game's own speed options), and a button that pauses the game and lets it go on, like the P key. Under them, as far as the height allows: how many people are unemployed (or how many workers are needed), how many months away the nearest enemy army is, once the game has told you of it, or that enemies are in the city, and every sanctuary: whether it is being built, what it needs, and how willing its god is to help; and the heroes the game has asked you for whose hall stands, with what they are doing. On a lower screen the titles go first, then the lines between the parts, then the row of the unemployed, then the heroes, then the gods. There is room for them when the game is drawn taller than about 820 pixels, for example 1536×864 or 1920×1080. Every screen with your city's side panel shows them, with both side panels (reports, troops, ships, the world map); they can be clicked on the city screen, and the info is brought up to date there. Options > General > Interface turns them off: the game's own panel goes too, and the side panel's marble goes down to the bottom, also on the campaign map and in the editors.

## Options and keys

- **Options window.** A settings window that looks like the game's own dialogs, made from the game's panels, buttons and font. It has the game's settings (game speed, scroll speed, autosave, messages, music, speech and sound volumes) and Pericles's settings together, on General, Video, Audio and Gameplay pages. Open it with **F6**, from the Options menu in the city (General Settings, Video, Audio, Hotkeys, Difficulty, Autosave, Auto Defend) or in the editor, or from **Options** on the main menu. Hover over a setting to see what it does. *Restore defaults* resets only the section you are looking at. At the bottom of the General page is your version of Pericles, with a *Check for updates* button: it opens the page of the latest version in your browser, so you can compare the two. Pericles itself does not use the internet. If you change the resolution or display scale, the game asks "Keep this setting?" and switches back after 15 seconds if you don't answer. The game's own settings are still saved in the game's files, so they are the same without Pericles.

  ![The Options window](../screenshots/options-window.webp)

- **Key rebinding** (Options > Hotkeys). You can change almost every key in the game (scrolling, rotating the map and buildings, speed, pause, building categories, bookmarks, army groups) and Pericles's own keys, with a main and an alternative key for each action. Click a key, then press the new one (Ctrl, Shift and Alt combinations work). Right-click a key to clear it. The mouse side buttons can be used too. If a key is already used, or the game needs it for itself, the window tells you instead of taking it. The default keys are the same as the original game, and the "Game paused" message shows your pause key.

  ![The Hotkeys window](../screenshots/hotkeys.webp)

- **Overlay keys.** Each overlay (supplies, water, hygiene, hazards, unrest, taxes, culture, appeal and the others) has a key of its own, which the original does not have, and Space switches the current overlay on and off, as in the original. The overlay keys work like the overlay buttons of the side panel, and can be changed in Options > Hotkeys.

- **Esc closes windows**, like a right click, including confirmation boxes (Esc means No). In the city, Esc cancels the building tool or lets go of the selected troops or ships first; otherwise it opens the **Pause menu** (Continue, Replay map, Load adventure, Save adventure, Delete adventure, Options, Exit to main menu, Exit game). The game is paused while the menu is open. In the editor, the Pause menu has that screen's File menu and Options. On the menu screens, Esc goes back like a right click, and on the main menu it asks before quitting. On the end-of-episode screens it does nothing.

  ![The Pause menu](../screenshots/pause-menu.webp)

- **The File menu** has the same items, plus the two city screenshots: Replay map, Load adventure, Save adventure, Save city screenshot, Save minimap screenshot, Delete adventure, Exit to main menu, Exit game. Replay map and Exit to main menu ask first.

- **Load, save and delete window.** Load adventure, Save adventure and Delete adventure, from the File menu or the Pause menu, open a bigger window in the game's style. It shows 20 saved games at a time. The button at the bottom left sorts them newest first or by name, and the choice is remembered. Type in the box above the list to show only the names that contain what you typed. When saving, that box holds the name, starting with your city's name; the game asks before it saves over a file. Double-click a game to load it, or to save over it. On the right are the file's name and when it was saved, in your Windows date format. Names can be up to 50 letters long. Delete moves the file to the Windows Recycle Bin without asking; if Windows would not keep it there, the file is not deleted. Cancel from the Pause menu goes back to it. Saved games stay in the game's own folder. The list shows Pericles's saves (`.svx`) and the original game's (`.sav`).
- **You can open saved games whose file names are in any language.** In the load, save and delete window, every saved game is listed by its file name, whatever language Windows is set to. You can load, overwrite, export and delete it. The original game showed some of these names with question marks and couldn't open the files. The game's own fonts only have English and Western European letters. To show other letters, such as Chinese, Japanese or Polish, this window uses the font of any language pack in your `languages` folder, whichever language you play in. If you don't have a language pack with a letter, you see an empty box in its place, but you can still load the save. In the name box, you can still type only English letters and some accented ones, but you can give a save any other name by renaming its file in Windows. For a new save, the window suggests the English name of your city, even if you play in another language.

- **Preview of the selected saved game.** In the load, save and delete window, the right side shows the selected game below its name and save time: its map, drawn as the side panel's small map draws it and turned the way the city was turned when it was saved (without walkers, soldiers or the view frame), then the city's name, the adventure's name and the mission's number, the date, and the population and funds with the game's own icons. The file is read in the background a moment after you select it; "Reading..." shows only when that takes longer than half a second, and a file that is not a saved game of this version shows "No preview for this file." The boxes for the name and the filter take Ctrl+A (select everything), Ctrl+C, Ctrl+X and Ctrl+V, and Ctrl+Insert, Shift+Delete and Shift+Insert, with the Windows clipboard; letters the game's names can't hold are left out when you paste.
- **You can export your saves for the original game.** Pericles saves in its own format (`.svx`), which the original game can't open. Open the load window, select a save and click **Export for the original game**. Pericles writes a `.sav` copy to the same folder and keeps the `.svx` file. It asks first if there is already a `.sav` with that name. When a save can't be exported, the text on the button is yellow. Point at the button to see why. See the [FAQ](FAQ.md#are-my-saved-games-safe-can-i-go-back-to-the-original-game).

- **Difficulty and auto defend** in the Options window too. While you play a city, they are in Options > General > Difficulty, besides the game's own Difficulty and Auto Defend in the Options menu.
  - *Difficulty* (Beginner to Olympian) changes at once, one level at a time, as the game itself does it. The episode's result counts the lowest difficulty you played it at: once you lower it, raising it again later does not change that.
  - *Auto defend*: when enemies come, your soldiers gather and march out by themselves. It can't be changed while enemies are attacking.

- **Custom adventures work whatever their folder is called.** The original game only starts a custom adventure when its folder has the same name as its `.pak` file, and with about 40 or more adventures installed some are missing from its list. With Pericles, every adventure is listed (up to 1,000) and can be played, whatever its folder is called. When an adventure's file is missing or damaged, a message says so when you start it. If you remove Pericles, the original game still can't find an adventure whose folder has another name, even with an exported save: your city loads, and the next episode opens as an empty black map.

- **Replay map goes back to the start of the mission you are playing.** The original game went back to the mission you had started most recently, even if you had loaded a game from another mission since. The Replay episode button after a lost mission now does the same as Replay map. If the mission can't be replayed, a message says what is missing, and you stay in your city or on the screen after the lost mission. From this version on, Pericles also keeps a copy of the save from the start of each mission after an adventure's first one, so that you can replay it later. These files are in the same folder as your saved games. Their names begin with `start_` and end in `.svc`, and the load window doesn't show them. Deleting the player in the game deletes them too. You can also delete them yourself, but then you may not be able to replay those missions.

- **Autosave settings** (Options > General, after the game's own Autosave switch). *How often*: every 1, 2, 3, 6 or 12 months (6, twice a year, is the original). *How many*: 2 to 10 autosaves (default 5). They are numbered: `autosave_history_1.svx` (or `autosave_1.svx` outside an adventure) is always the newest, `_2` the one before it, and the oldest one past the number is deleted. *Resume Adventure* opens the newest. The save at the start of a mission keeps its name, `autosave_replay.svx`, and its older copies are `-old1`, `-old2` and so on. Autosaves are written with a faster compression, so the game no longer stops for a third to half a second each time; your own saves use the game's compression as before. You can export them for the original game like your own saves.

- **New players start at 80 % game speed and 50 % scroll speed** (the original defaults are 90 % and 60 %), which work better with smooth scrolling. If you have played before, your settings stay the same.

- **Intro movie**: play it (default) or skip it (Options > General). The game's own files are not changed.

## Gameplay feel

- **Smooth scrolling.** The city scrolls pixel by pixel and eases in and out. Each scroll speed setting has its own steady speed, the same on every computer, from slow at 10 % to fast at 100 %.
- **Drag scrolling.** Hold the middle mouse button over the city and move the mouse: the city follows it. The cursor is hidden while you drag and comes back where you pressed. A click without moving still goes back to 100 % zoom. It works in the editor too. You can turn it off in Options (*Drag scrolling*).
- **Edge scrolling width.** How close to the edge of the screen the cursor has to be to scroll the city: 1 pixel as in the original, up to 20, or 0 to scroll only with the keys and the mouse (Options, *Edge scrolling: width*).
- **City zoom.** Turn the mouse wheel over the city to zoom out and see more, or zoom in to see it bigger, in steps of 25 % from 50 % to 150 % (less on small maps, so the view stays inside the map). A "Zoom" message at the top shows the current level. The spot under the cursor stays in place, and the zoom is animated when smooth scrolling is on. The middle mouse button goes back to 100 %. Over the side panel, the wheel still changes the building category. Clicking, building, selecting and sounds all work at any zoom, and the side panel and menus keep their size. You can set the zoom the game starts with (*Starting city zoom* in Options > Video); zooming with the wheel is not saved, and saved games are not affected. Zooming out is slower, because the game has more of the city to draw. The editor does not zoom.

  ![The city zoomed out to 50 %, with the zoom message](../screenshots/city-zoom.webp)

- **Colorblind mode.** While you place a building, the original shows green where you can build and red where you can't build. With color blindness, these can be hard to tell apart. With Colorblind mode on (Options > Video > City), they are blue and dark gray. Off by default. Nothing else in the game changes color.

  ![Colorblind mode: blue where you can build, dark gray where you can't](../screenshots/colorblind.webp)

- **Steady game speed.** In the original, a big city at a high resolution runs slower, because the simulation waits for the drawing. Pericles catches up on the missed simulation steps (like Augustus), so the game runs at the speed you set at any resolution. Time spent in a window or the Pause menu is not caught up, so the city doesn't jump when you close it.
- **Predictable 100 % speed.** In the original, 100 % runs as fast as your computer can draw. By default Pericles limits it to a steady speed, one step above 90 % (you can switch back to the original).
- **The city keeps running while you scroll** (the original pauses it; you can switch this back).
- **Old messages are deleted automatically when the message list is full.** The game keeps at most 1,000 messages. Once the list is full, the original drops every new message, so requests, tributes and other news never appear. Pericles removes the oldest message instead, so the list always has the newest 1,000. A message whose window has not opened yet, and the one you have open, are never removed. Nothing is shown when this happens. You can switch back to the original in Options > General > Messages (*Full message list*).
- **Your cities are no longer limited to 4,000 buildings.** The original game stops at 4,000 buildings, and at about 2,000 people and animals out on the map at once. Pericles has room for 16,000 buildings and about 8,000 people and animals, so you will normally run out of land first. Granaries, storehouses and similar buildings still share a limit of 200. The higher limits change nothing until your city goes past the original ones. After that, the city can't be exported for the original game, even if you make it smaller again.
- **Ares can now defend your city against invasions.** When you turn on *Ares defends the city* (Options > Gameplay > Gods), he walks to the enemy soldiers in your city and fights them. When the Dragon is with him, it attacks them too. Ares goes on foot to keep the game balanced, while Athena teleports to the enemy; he only teleports when he can't get there on foot. You need a finished sanctuary to Ares with priests and regular sacrifices. The option is off by default, because invasions become much easier to beat.
- **Loading a city brings back lost room for people and animals.** The original game has room for 1,999 people and animals out in a city at a time, and part of that room can be lost for good while you play; in seven large saved games we checked, between 5 % and 47 % of it was gone. Pericles brings it back every time a city is loaded. This fix is always on.
- **Animations keep playing after Windows has run for about 25 days.** In the original, many animations stand still if you start the game after Windows has run that long without a restart. The blinking cursor in text boxes doesn't show either, and holding down an arrow button next to a number counts only one step. With Pericles, these all work normally. This fix is always on.

## Sound

- **Master volume and mute** for all music and sounds (Options > Audio). The game's own volume settings are kept.
- **Music and sounds pause when you switch away** (Alt+Tab, clicking another window, minimizing) and continue where they left off when you come back. The original stops them and starts a different song (you can switch back to that).
- **Ambient sounds at a steady rate**, about one every two seconds on any computer and at any resolution. In the original, the rate depends on how fast the game runs (you can switch back to that).
- **Nature sounds without stutters.** The game's 3D sounds (wind, bells and others) made the city stop for about a fifth of a second every ten seconds or so. Pericles turns the game's 3D sound off and plays these sounds itself, recreated in stereo, about every 30 seconds. Each one fades in, moves around you and fades out, as the game designed it. The Ambient sounds slider also sets their volume. On by default; you can turn them off in Options > Audio > Nature sounds.

## Languages

- **You can play in another language and switch without restarting the game.** The Language setting is at the top of Options > General > General when there is at least one usable language pack in the `languages` folder next to the game. It lists each pack by its language's own name. You can switch even in the middle of a city; the text changes when you close the window. *Auto*, the default, uses the same language as Windows if there is a pack for it, and English if not. If a pack can't be used, nothing changes; if loading it fails partway through, the text goes back to English. A message tells you, and in the rare case that English can't be loaded either, it asks you to save and restart the game. No language pack is included yet.
- **A language pack is a folder with translated text files.** It goes in `languages\<code>\` next to Zeus.exe, and has a `pack.ini` file and text files with one line for each text. Any text without a translation stays in English. A text also stays in English when the English text in your game is not the one that was translated. Pericles reads the English text from your game folder, so keep the original files there. A pack can also have its own translated copies of the game's files, such as `Zeus_Text.eng`. A pack you add while the game is running appears the next time you start the game.
- **Names of adventures, cities and leaders can be translated too.** This includes the custom adventures that come with the game. The names are only translated on the screen: your saved games and their file names keep the English names, so a save made in one language also loads in another. In the adventure editor, names stay in English. Names in adventures made by other players don't change, unless the pack has a line for them.
- **Pericles can check a language pack for you.** Write `check = on` in the `[pack]` part of its `pack.ini`. Each time the pack is loaded, Pericles writes a report into the pack's `check` folder, with the lines that are missing, wrong, out of date (the English text has changed since) or too long. It measures the length in the Options and Hotkeys windows, the Pause menu and the messages at the top of the city view. The folder also gets files with every line and the English text, for you to fill in. [Making a language pack](LANGUAGE_PACKS.md) explains all of it.
- **A Credits button shows who translated your language packs.** It is in Options > General when at least one of your packs names its translators.
- **Accented letters show the right letter and line up with the others.** In the original game, some fonts show the wrong letter for some accented letters, such as à and â, and accented letters sit a few pixels too high or too low. Pericles fixes both. Other letters and signs, such as ã, Ç and curly quotation marks, are missing from the game's fonts. Pericles makes them from parts of the letters and signs that the fonts do have, such as the tilde of ñ for ã. These fixes are for the English edition of the game. In other editions, the letters look the same as without Pericles.

## Editor

- **The adventure editor** works as before. Its world map runs at your resolution, like the game's; a city you edit is at your resolution, with the side panel reaching the bottom of the screen; the editor's main screen is shown at the game's own 1024×768, in a frame.
- In the editor, Esc in a name box cancels it, and the City Properties window opens beside the side panel.

## Screenshots and tools

- **Full city screenshot** (F10, or File > Save city screenshot). Saves the whole city, as far as you can scroll, as one PNG at the game's normal size, without the interface, whatever the zoom. A big city on a big map gives a picture of about 6700×3300 pixels. The game pauses for a moment while the city is drawn, and the file is saved in the background while you keep playing.

  ![A whole city saved with F10 (reduced)](../screenshots/city-full.webp)

- **Minimap screenshot** (Shift+F10, or File > Save minimap screenshot), twice the size of the minimap by default.

  ![A minimap saved with Shift+F10](../screenshots/minimap.webp)

- **F11** saves a screenshot of the game to `shots\`. Messages like "screenshot saved" or the zoom level appear in the game's own message boxes.
- The game's own **Alt+1 and Alt+2** BMP screenshots are not saved, because the game can't make them above 1024×768. With `backend = system`, where the game runs at its own sizes, they are saved as before.

- **F12** writes a problem report (a mark in the log, screenshots, statistics, recent display changes) to attach to bug reports.

- **Debug panel** (Insert): settings for testing and for fixing the display if something goes wrong, plus the folder where Pericles keeps its files. "Show all settings" lists everything else.

- **Error details in the log.** If something goes wrong, the log (`ddraw_proxy.log`) shows where, with function names and source lines (from `ddraw.syms`).
