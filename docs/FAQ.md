**English** | [繁體中文](zh-TW/FAQ.md) | [简体中文](zh-CN/FAQ.md)

# FAQ

Back to the [README](../README.md).

**[About Pericles](#about-pericles)**

- [Is there a macOS or Linux version?](#is-there-a-macos-or-linux-version)
- [Which versions of Zeus does Pericles work with?](#which-versions-of-zeus-does-pericles-work-with)
- [Can I type Chinese in the game?](#can-i-type-chinese-in-the-game)
- [Does it work with the Steam release?](#does-it-work-with-the-steam-release)
- [Can I play on an older version of Windows?](#can-i-play-on-an-older-version-of-windows)
- [Are my saved games safe? Can I go back to the original game?](#are-my-saved-games-safe-can-i-go-back-to-the-original-game)
- [The game says it can't open a save. What can I do?](#the-game-says-it-cant-open-a-save-what-can-i-do)
- [The original game looks zoomed in without Pericles. What can I do?](#the-original-game-looks-zoomed-in-without-pericles-what-can-i-do)
- [Does Pericles change how the game plays?](#does-pericles-change-how-the-game-plays)
- [Does the adventure editor work?](#does-the-adventure-editor-work)
- [Can I use Pericles together with cnc-ddraw, dgVoodoo or another ddraw.dll?](#can-i-use-pericles-together-with-cnc-ddraw-dgvoodoo-or-another-ddrawdll)
- [Is there a version for the other Impressions city builders?](#is-there-a-version-for-the-other-impressions-city-builders)

**[Display and settings](#display-and-settings)**

- [The text is too small on my screen. Can it be larger?](#the-text-is-too-small-on-my-screen-can-it-be-larger)
- [Why don't the menus have a full-screen background?](#why-dont-the-menus-have-a-full-screen-background)
- [The screen looks wrong after I changed a setting. How do I undo it?](#the-screen-looks-wrong-after-i-changed-a-setting-how-do-i-undo-it)
- [Where is the magnifying glass? How do I shut down an industry?](#where-is-the-magnifying-glass-how-do-i-shut-down-an-industry)
- [Can I have the game's own side panel back?](#can-i-have-the-games-own-side-panel-back)
- [How do I skip the intro movie?](#how-do-i-skip-the-intro-movie)
- [Why Direct3D 11 by default?](#why-direct3d-11-by-default)
- [How do I switch the renderer?](#how-do-i-switch-the-renderer)

**[Files and the log](#files-and-the-log)**

- [Where are Pericles's files?](#where-are-pericless-files)
- [What is the log for, and what is in it?](#what-is-the-log-for-and-what-is-in-it)

## About Pericles

### Is there a macOS or Linux version?

Not for now. Pericles works inside the original Windows `Zeus.exe`, so it runs where that runs. Native macOS and Linux versions are a long-term goal, for after we have rewritten enough of the game that Pericles no longer needs the original `Zeus.exe`. This is a goal, not a promise.

Tools that run Windows games on Linux or a Mac, such as **Proton** (Steam), **Wine** or **CrossOver**, may work, but nobody has reported on them yet. If you try one, please tell us how it went.

### Which versions of Zeus does Pericles work with?

Pericles is made and tested with the **English** *Zeus + Poseidon* as sold by **GOG** and **Steam**, `Zeus.exe` version 2.1.4.0 (both have the same `Zeus.exe`; its SHA256 is in the [README](../README.md#requirements)). They only sell the English edition. Other languages were only sold on the original retail CDs; those editions, and other releases, have not been tested: Pericles may work with them, but it may have problems, or some of its features may not work.

To play the English edition in another language, you need a language pack. Pericles comes with two, for Traditional and Simplified Chinese. For another language, you can [make one yourself](LANGUAGE_PACKS.md). A language pack doesn't change the speech or the videos. If you also own the game in another language, we plan to let you use the speech and the videos from your own copy in the next version.

If the game stays in English and the Options window has no language setting, look at the name of the folder with `Zeus.exe`. Language packs don't work if it ends in certain Chinese characters, mostly on Traditional Chinese Windows. Give the folder another name; your saves are not affected.

With any `Zeus.exe` other than the tested one, Pericles shows "Untested Zeus.exe" at the top of the screen for 20 seconds at the start, and the log says which exe it is. Before changing the game, Pericles also checks that it knows the parts of `Zeus.exe` it is about to change. If it doesn't, it makes none of its game changes: you get the original game at its own 1024×768, shown in Pericles's window, and the log says so at the start. If you have another version, please tell us how it went, with the log.

**Use an unmodified `Zeus.exe`.** An exe changed by another tool, such as a widescreen patch, may stop Pericles from working, or cause problems: Pericles only checks the parts it changes itself, not everything such a tool may have changed. Even if everything else works, the larger limits only work with the tested `Zeus.exe`: with any other, your cities have the original game's limits, such as 4,000 buildings, and a save of a larger city can't be opened. If you have used such a tool, restore the original exe (for example by reinstalling, or by verifying the game files in GOG Galaxy or Steam) before installing Pericles.

### Can I type Chinese in the game?

Yes, for the names of your saves. When you save a game, type the name with your Windows input method. It also works in the filter box of the windows for loading and deleting: type part of a name to find a save. You can also paste text in any language into these boxes with Ctrl+V.

You can't type Chinese yet when you name a new player: that name can only have English letters, numbers and some accented letters.

To see the Chinese characters, you need a language pack with a Chinese font in your `languages` folder, even if you play in English. Without one, you see an empty box for each character, but the file still gets the name you typed, and you can load the save.

We have tried this with Microsoft's input methods for Traditional Chinese (Bopomofo), Simplified Chinese (Pinyin) and Japanese. Others, such as Korean ones, use the same code in the game, but we haven't tried them, so please tell us if yours doesn't work. To see Japanese or Korean characters, you need a language pack with a font that has them.

### Does it work with the Steam release?

Yes. The Steam release has the same `Zeus.exe` as the GOG release. Put the files in the game folder (in Steam: right-click the game > Manage > Browse local files) and start the game from Steam as usual. The Steam overlay (Shift+Tab) and Steam's FPS counter work with Pericles.

### Can I play on an older version of Windows?

Pericles is made for Windows 10 and 11, but we have only tested it on Windows 11. In theory it can also start on Windows 7 SP1 and 8.1, and on 32-bit Windows, but we haven't tested those either:

- **Windows 7 and 8.1** need Microsoft's **Universal C Runtime** update (KB2999226) first; without it `ddraw.dll` cannot load and the game does not start (delete `ddraw.dll` to play without Pericles again).
- Some newer display features are only in Windows 10 and later. On older versions, Pericles uses what Windows has instead, or leaves the feature out.
- **32-bit Windows** gives the game less memory, so a full city screenshot of a very large city may not be possible (you get a message instead).

You are welcome to try. We may not be able to help if Pericles does not start on these versions; if it runs, please report problems in the game as usual (see [Reporting problems](../README.md#reporting-problems)).

### Are my saved games safe? Can I go back to the original game?

Yes. The original game can't open the files Pericles writes, and they don't appear in its load window. Before you go back, export the saves you want to play in the original game.

Pericles opens the original game's saves and adventures, and opening one does not change it. When you save, Pericles writes its own kind of file, and its name ends in `.svx`. If you save under the name of an original save (`.sav`), the old file goes to the Recycle Bin.

To go back to the original game:

1. In Pericles, open the load window, select a save you want to keep and click **Export for the original game**. Pericles writes a copy that ends in `.sav` to the same folder, and the original game can open it. Do this for each save you want to keep.
2. Close the game and delete `ddraw.dll`. If the original game then looks zoomed in, see [what you can do](#the-original-game-looks-zoomed-in-without-pericles-what-can-i-do). If you played the original game in a window before you installed Pericles, it now starts in full screen, because Pericles sets it that way. To go back to a window, press F5, then close the game and start it again. Until you restart the original game, most of its window may stay black.

You can also do this in the middle of an adventure. If you are in a colony, the exported save includes your home city.

Some saves can't be exported. For those, the text on the button is yellow. Point at the button to see why. A city that has ever gone past the original game's limits can't be exported, even if you make it smaller again. A colony can't be exported either if its home city has gone past them, or if its home city is too large for the original game's save.

The exported file is a copy of the city at that moment. If you save under the same name in Pericles again, that copy goes to the Recycle Bin, so export the save again when you need it. If you export an autosave, give the `.sav` copy a name of your own in Windows. Otherwise, Pericles renumbers it together with that autosave and later deletes both, without using the Recycle Bin.

The exported copy has the same name as the save. If the name has characters your Windows isn't set up for, such as Chinese ones on an English Windows, the original game may not be able to open the copy. In that case, rename the copy in Windows and use only English letters.

Please don't rename a `.svx` file to `.sav`. The original game can't read it and crashes.

### The game says it can't open a save. What can I do?

The message gives the likely reason. Nothing in the save file is changed.

- **"This save is damaged":** part of the file is missing or wrong, for example because it wasn't copied completely. Load an older save or an autosave. If you have a copy of the file somewhere else, use that one.
- **"This save is from a newer version":** install the latest version of Pericles.
- **"Another program may be using it":** a backup or sync program, for example, may have the file open. Wait a moment, or close that program, and try again.
- **"The disk may be full":** free some space on the disk that the game is on, and try again.
- **"This city is too large":** the city is larger than the original game allows, and Pericles's larger limits aren't working. With a `Zeus.exe` other than the tested one, they are always off, and the save can't be opened (see [Which versions](#which-versions-of-zeus-does-pericles-work-with)). With the tested one, restart the game and try again. If that doesn't help, please [report it](../README.md#reporting-problems), with the log.
- **"Please restart the game":** something went wrong in Pericles. Restart the game and load the save again. Please also report this.

### The original game looks zoomed in without Pericles. What can I do?

When the display scale in Windows is above 100% (Settings > System > Display), Windows enlarges old programs. Part of the original game's picture can then be cut off. This doesn't happen with Pericles. For the original game, you can change it in Windows:

1. In the game's folder, right-click `Zeus.exe` and choose **Properties**.
2. Open the **Compatibility** tab and click **Change high DPI settings**.
3. Tick **Override high DPI scaling behavior**, and choose **Application** in the list below it.
4. Click **OK** in both windows, and start the game again.

You don't need to undo this if you use Pericles again later.

### Does Pericles change how the game plays?

Very little, unless you choose it: Pericles fixes some of the original game's bugs, and cities can have more buildings, and more people and animals on the map at once, than the original game allows. Until a city goes past the original limits, the higher ones change nothing. Once a city has gone past the original limits, you can't export it for the original game anymore, even if you make it smaller again (see [Are my saved games safe?](#are-my-saved-games-safe-can-i-go-back-to-the-original-game)). The other changes are about the display, the sound and the controls.

One option changes the rules of battle, and it is off by default: with *Ares defends the city* (Options > Gameplay > Gods), Ares goes and fights invaders, which makes invasions much easier to beat. Later, guided by what players ask for, Pericles may add more options like this, closer to what Augustus does for *Caesar III* than to a strictly faithful remake.

### Does the adventure editor work?

Yes. The editor is part of `Zeus.exe`, and Pericles also works there: its world map and the city you edit are at your resolution, and its main screen is at the game's own 1024×768, in a frame. The Options window (F6), the Pause menu (Esc) and drag scrolling work in the editor; city zoom does not.

### Can I use Pericles together with cnc-ddraw, dgVoodoo or another `ddraw.dll`?

No. Each of them is a file called `ddraw.dll` in the game folder, and there can only be one. Pericles already does what they are usually used for with this game (a borderless full screen or a window at any resolution, with sharp scaling). Keep a backup of the other `ddraw.dll` if you want to switch back.

### Is there a version for the other Impressions city builders?

Yes, for *Emperor: Rise of the Middle Kingdom*: [Yongle](https://github.com/riap0526/yongle) is Pericles's sister project, built on the same engine and with the same approach. For the other games, have a look at these community projects:

- [Julius](https://github.com/bvschaik/julius) and [Augustus](https://github.com/Keriew/augustus) for *Caesar III*.
- [Akhenaten](https://github.com/dalerank/Akhenaten) for *Pharaoh*.

## Display and settings

### The text is too small on my screen. Can it be larger?

Yes: raise the **Display scale** (Options > Video), or choose *Auto*. On a screen more than 1080 pixels high, *Auto* enlarges the game as if the screen were 1080 pixels high. Everything in the game is drawn larger, text included, on every screen of the game. Sharper, scalable fonts may be looked at later.

### Why don't the menus have a full-screen background?

The game's menu pictures are 1024×768 pixels and its loading screens 800×600, a 4:3 shape. Most screens today are wider (16:9) and have many more pixels. In some of the pictures, the panels of the menu are part of the picture, and the game draws its buttons at fixed places on top. So Pericles can only enlarge the whole picture, buttons included. To fill a 16:9 screen, the menus would have to be stretched by a third, or lose a quarter of their height at the top and bottom. On a 21:9 screen, that would push the main menu's Quit button off the screen. Doing it well would take newly drawn pictures, and changes to how the menus are drawn.

This is easier in *Caesar III* and *Pharaoh*. The pictures of their main menus have no panels in them, and projects such as Augustus and Akhenaten draw the panels and buttons themselves, so they can enlarge just the picture.

We don't include upscaled versions of the original pictures. They are still the publisher's pictures, and we don't share the game's files. We also don't use images that were made or upscaled by AI.

You can choose what is shown around the menus. By default, it's a blurred picture of the last city you played. You can [use a picture of your own](MENU_BACKGROUND.md) instead. It is also shown around the menus and not behind the buttons, and it is blurred and darkened, but you can change how much. For three other looks, see *Menu screens* in Options > Video.

If you would like to draw new pictures for Pericles that fit the style of the original game, without using AI, please contact us on GitHub.

### The screen looks wrong after I changed a setting. How do I undo it?

- **Resolution and display scale** ask "Keep this setting?" after a change: choose Revert, or wait 15 seconds and the old value comes back.
- For the other screen settings, open the **debug panel** (Insert), which has the settings for fixing the display, and change it back there.
- If the game cannot be used at all, close it and change the setting in `zeus_engine.ini` (the file explains each one; see [Where are Pericles's files?](#where-are-pericless-files) for where it is). To start again with every setting at its default, delete both `zeus_engine.ini` and `zeus_engine.ini.bak`. The game's own options (game speed, volumes and so on) are kept either way.

### Where is the magnifying glass? How do I shut down an industry?

Pericles's side panel has no magnifying glass. To open a category's report, click the category's name at the top of the side panel instead. This design comes from *Emperor: Rise of the Middle Kingdom*, where you open a category's information window in the same way. To shut down an industry, choose the **Industry** category, open its report and click that industry in the list. Click the same industry again to reactivate it. If you prefer the original side panel with its magnifying glass, you can [switch back to it](#can-i-have-the-games-own-side-panel-back).

### Can I have the game's own side panel back?

Yes: set **Side panel** to `original` in Options > General > Interface (or `side_panel = original` in the `[ui]` section of `zeus_engine.ini`). It switches at once.

### How do I skip the intro movie?

Set **Intro movie** to `skip` in Options > General, or `intro_movie = skip` in the `[ui]` section of `zeus_engine.ini`. It takes effect the next time the game starts. Pericles does not change the game's own files: without Pericles the movie plays as before.

### Why Direct3D 11 by default?

Direct3D 11 and Direct3D 9 draw practically the same picture, and on the computers we have tested they run at about the same speed. Direct3D 11 is the default because:

- It needs a little less CPU time per frame than Direct3D 9.
- The `sharp_bilinear` scaling option is done in one step in Direct3D 11 and in two in Direct3D 9 (the result looks almost the same).

Direct3D 9 stays available, and Pericles switches to it automatically if Direct3D 11 cannot start. If you see stutters, flickering or a picture that looks wrong, try Direct3D 9 (below) and please report it with the log.

### How do I switch the renderer?

Pericles uses Direct3D 11 by default (`renderer = auto`; Direct3D 9 only if Direct3D 11 cannot start). If you see stutters or a picture that looks wrong, try Direct3D 9: set **Renderer** to *Direct3D 9* in Options > Video > Display, and restart the game (the change takes effect at the next start). If you cannot change it in the game, set `renderer = direct3d` (not `direct3d9`) in the `[video]` section of `zeus_engine.ini` instead. *Direct3D 11* (`renderer = direct3d11`) forces Direct3D 11. If Direct3D 9 helps, please report it with the log (see [Reporting problems](../README.md#reporting-problems)).

## Files and the log

### Where are Pericles's files?

It depends on whether Windows lets a standard user (not an administrator) write to the game folder:

- **Yes** (most installs outside Program Files, e.g. `D:\Games\Zeus`): in the **game folder**, next to `ddraw.dll`. This includes games installed by GOG Galaxy in its default folder, `C:\Program Files (x86)\GOG Galaxy\Games` or `C:\Program Files\GOG Galaxy\Games`: GOG Galaxy lets standard users write there, even though it is under Program Files. The same goes for Steam's default library, `C:\Program Files (x86)\Steam\steamapps\common`.
- **No** (e.g. a game copied or installed elsewhere under `C:\Program Files (x86)`): in **`Documents\My Games\Pericles`** (your Documents folder, wherever Windows keeps it). If Pericles cannot write there either, for example because Windows Security's *Controlled folder access* blocks `Zeus.exe`, they are in `%LOCALAPPDATA%\Pericles` instead.

Running the game as administrator doesn't change which folder is used, so there is always one set of files. The debug panel (Insert) shows the folder at the bottom, with an **Open folder** button; the log's `files:` lines say why it was chosen. The game's own saved games stay where the game keeps them.

The files:

- `ddraw_proxy.log`: the log. If it is over 4 MB, it is renamed to `ddraw_proxy.old.log` at the next start. You can delete it at any time.
- `zeus_engine.ini`: the settings. When a new version of Pericles first starts, it brings the file's descriptions up to date (your values are kept) and keeps the file as it was in `zeus_engine.ini.bak`; the same backup is written when old settings are cleaned up. If the file is missing, Pericles makes a new one, with your values from `zeus_engine.ini.bak` if that file exists and with the defaults if not.
- `menu_background_auto.png`: a picture of the last city you played, for the menu backdrop.
- `shots\`: screenshots (F11), full city and minimap screenshots (F10, Shift+F10) and problem reports (F12).

Pericles also makes some files in the places where the game keeps its own:

- In the folder with your saved games: your saves (`.svx`), and files whose names begin with `start_` and end in `.svc`. Some episodes go on in a city that you built in an earlier one. For each of these, Pericles keeps a save from its start in a `start_` file, so that Replay map can start it again. If you delete these files, you may not be able to replay those episodes. When you delete a player in the game, that player's saves and the `start_` files are deleted. They don't go to the Recycle Bin.
- Also in that folder: the autosaves. `autosave_history_1.svx` (or `autosave_1.svx` outside an adventure) is the newest, `_2` the one before it, and so on. `autosave_replay.svx` is the save from the start of the episode that you began last, and its older copies end in `-old1`, `-old2` and so on.
- In the game folder: files whose names begin with `parent.`. `parent.svc` holds the home city of your adventure while you play a colony, and `parent.dat` is the original game's own file for it. There may also be older copies, such as `parent.svc.bak` and `parent.dat.bak`. Please don't delete any of them in the middle of an adventure. When you load a colony's save that has only part of your home city, Pericles looks for the whole city in these files.
- The `languages` folder in the game folder has your language packs. Without it, you can only play in English.

Before you uninstall, export the saves you want to play in the original game (see [Are my saved games safe?](#are-my-saved-games-safe-can-i-go-back-to-the-original-game)). Then delete `ddraw.dll`. You can also delete `ddraw.syms` (it only helps the log describe errors), the `languages` folder and Pericles's own files (the first list above), or the whole `Documents\My Games\Pericles` or `%LOCALAPPDATA%\Pericles` folder if they are there. Your saves stay in the game's own save folder. Pericles does not change the game's installed files.

### What is the log for, and what is in it?

`ddraw_proxy.log` is how we find and fix problems. Pericles changes how the game draws, scrolls and runs, and most problems only happen on some computers, so when you report one, the log tells us what Pericles did on yours: which renderer and resolution it used, which settings were in effect, how long each frame took, and the details of any error. Julius, Augustus and Akhenaten write a similar log file for the same reason.

- **Nothing is sent anywhere.** Pericles has no network code. The log stays on your computer, and only you decide whether to share it.
- **What it contains:** Pericles's settings, your screen resolution and refresh rate, the number of processors, the renderer and display driver, programs that load into the game (for example the Steam overlay), timings, and error details.
- **What it does not contain:** your email, accounts, computer name, IP address or saved games.
- **File paths:** the log shows where the game and Pericles's files are, for example `Documents\My Games\Pericles` inside your Windows user folder. That folder usually has your Windows user name, so the name can appear in the log. If you'd rather not share your user name, replace it with something else before posting the log publicly; the log is just as useful to us.
- You can delete the log at any time; Pericles starts a new one at the next start.
