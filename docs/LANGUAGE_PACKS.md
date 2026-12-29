# Making a language pack

A language pack translates *Zeus* and *Poseidon*, and Pericles's own windows and messages, into another language. Anyone can make one: it is a folder with text files, and you don't need to program. You can start with a few lines. Whatever a pack doesn't translate stays in English.

You need the English edition of the game, Pericles and a text editor that saves UTF-8, such as Notepad.

## What a pack can translate

A pack can have two kinds of files, and each kind works without the other:

- **Pericles's own text**: the Options window, the Pause menu, the load and save windows, and the messages that Pericles adds. This is about 460 short lines in two plain text files, `common.txt` and `game.txt`. Most of this page is about them.
- **The game's own text**: everything the original game says. This is much more, about 13,900 lines. See [The game's own text](#the-games-own-text).

## Which languages can be shown

This table shows the languages whose letters the game can display, so that you can make a pack for them. It doesn't mean that there is a translation already.

| Languages | Can you make a pack? |
|---|---|
| Afrikaans, Albanian, Basque, Catalan, Danish, Dutch, Estonian, Faroese, Filipino, Finnish, French, Galician, German, Icelandic, Indonesian, Irish, Italian, Luxembourgish, Malay, Norwegian, Portuguese, Scottish Gaelic, Spanish, Swahili, Swedish | Yes. With Pericles, the game's own fonts show all the letters and quotation marks that these languages use. |
| Chinese, Simplified and Traditional | Yes, but the pack needs its own fonts. See [Fonts for Chinese, Japanese and Korean](#fonts-for-chinese-japanese-and-korean). |
| Japanese, Korean | Probably. It works in the same way as for Chinese, also with fonts in the pack, but we haven't tried it in the game yet. Korean words can be split at the end of a line. |
| Czech, Greek, Hungarian, Polish, Romanian, Russian, Turkish, Vietnamese, Welsh and others with letters that are not in the list below | Not yet. Adding a font to the pack doesn't help: Pericles only accepts fonts for Chinese, Japanese and Korean. |

If your language isn't mentioned here, compare its alphabet with this list. The game's fonts can show the letters A to Z, and these letters and their capitals (there is no capital ß):

`á à â ä ã å æ ç é è ê ë í ì î ï ð ñ ó ò ô ö õ ø œ š ß þ ú ù û ü ý ÿ ž`

If a line of your translation has a letter or sign that can't be shown, such as the Polish letter ł or the sign €, the game shows that whole line in English.

This is how the letters look in the game:

![The letters of Western European languages in the game](../screenshots/language-letters.webp)

And this is Chinese, Traditional on the left and Simplified on the right, with fonts from the packs:

![The list of messages in Traditional and in Simplified Chinese](../screenshots/language-chinese.webp)

If you don't see any pictures here, open [this page on GitHub](https://github.com/riap0526/pericles/blob/main/docs/LANGUAGE_PACKS.md#which-languages-can-be-shown).

## Your first line

Start with a pack that has a single word in it: the name of the first tab in the Options window. The example is Dutch.

1. Find the folder called `languages` in the game's folder, next to `Zeus.exe`. If it isn't there, make it. Then make a folder called `nl` inside `languages`. Use the code of your language instead of `nl`, for example `fr`, `de` or `pt-BR`. The folder's name can only have letters, digits, `-` and `_`.
2. In that folder, make a file called `pack.ini`:

   ```ini
   [pack]
   format = 1
   name = Nederlands
   name_en = Dutch
   game = zeus
   check = on

   [credits]
   translators = Your name
   ```

   Write the name of your own language in place of `Nederlands` and `Dutch`, and your own name. Don't change `format = 1` and `game = zeus`, even if you play *Poseidon*.

3. In the same folder, make a file called `common.txt` with this line:

   ```text
   options.page.general - = Algemeen
   ```

4. Start the game, open the Options window and choose your language at the top of General. If the game was already running when you made the pack, restart it first: it only looks for new packs when it starts. If the setting is on *Auto* and the folder's name matches the language of your Windows, Pericles already uses the pack. If there is no folder for Chinese (Hong Kong) or Chinese (Macao), *Auto* uses `zh-TW` for them, and `zh-CN` for Chinese (Singapore).
5. Close the window and open it again. The first tab now has your word on it.

If the language is not in the list, look for `check\report.txt` in the pack's folder, or in `Documents\My Games\Pericles\language_check` if there is no `check` folder. It says what is wrong with the pack.

## Going on from there

Because of the line `check = on`, Pericles checks the pack each time it loads it, and makes a folder called `check` in it with three files:

- `report.txt` says how much is translated, and lists the lines that are missing, wrong, out of date or too long.
- `common.txt` and `game.txt` have every line there is, each with its English above it. What you have translated so far is filled in.

If the game is in a folder that programs can't write to, such as Program Files, Pericles puts these files in `Documents\My Games\Pericles\language_check`.

This is a good way to work:

1. Copy `common.txt` and `game.txt` from the `check` folder to your language's folder, in place of the ones you have there.
2. Translate some lines and save the files.
3. In the game, change the language to English and close the Options window. Then open it, choose your language and close it again. This makes Pericles read your files again. Restarting the game does the same.
4. Read the new `report.txt`.

Pericles writes the files in the `check` folder again each time. So work in your language's folder, not in the `check` folder. If you did change a file there, your changed file is kept as `common.old.txt` or `game.old.txt` (then `common.old2.txt`, and so on).

## How to write a line

```text
# English: Zoom: {0}%
notice.zoom b70cd351 = Zoom: {0}%
```

- **The first part**, up to the first space, is the name of the line. Don't change it.
- **The code after it** (a mix of eight letters and digits) is made from the English text that you translated. When a new version of Pericles changes that English text, the code no longer matches. The game then shows the new English text, because your translation may no longer be right, and the report tells you. Translate the line again and replace the old code with the new one from the report. You can write `-` when you don't know the code, but then nobody can tell when the line is out of date.
- **After the `=`** comes your translation.
- **`{0}`, `{1}` and names in braces** are filled in by the game, for example with a number. Your line needs the same ones as the English. You can put them in another order.
- **`\n`** starts a new line, **`\\`** is a backslash, and **`\s`** is a space at the very start or end of the text.
- **Lines that start with `#`** are notes. The game skips them, so you can keep the English in the file.
- An **`r` before the `=`** (`notice.zoom b70cd351 r = …`) says that somebody has read the line over. The game doesn't look at it. It helps you to keep track.

Save the files as UTF-8.

## Making it fit

Many places in the game are narrow. When a translation is too long, the game cuts it off and ends it with `...`. The report lists the ones that are too long in the Options and Hotkeys windows, in the Pause menu and in the messages at the top of the city view, and says how much room there is. It doesn't measure other places, such as the load and save windows and the side panel. Look at those yourself while you play.

- In the Options window, the choices of a setting (the words between two arrows) have the least room: about 20 letters.
- A message at the top of the city view is one line of about 60 letters.
- The descriptions that appear when you point at a setting can be longer: the game breaks them into lines for you.

## Fonts for Chinese, Japanese and Korean

The game's own fonts have no Chinese, Japanese or Korean characters, so a pack for these languages needs fonts of its own. Make a folder called `fonts` in your language's folder, put the font files in it, and name them in `pack.ini`:

```ini
[fonts]
small = fonts/small.ttf
normal = fonts/normal.ttf
text = fonts/text.ttf
large = fonts/large.otf
```

| Name | Size | Where it is used |
|---|---|---|
| `small` | 12 pixels | the side panel and other narrow places |
| `normal` | 14 pixels | windows, reports and buttons |
| `text` | 16 pixels | the text of messages |
| `large` | 24 pixels | titles |

- You need all of them except `normal`. If you leave that one out, Pericles uses `small` there. You can use the same file for more than one size.
- The files have to be TrueType or OpenType fonts (`.ttf` or `.otf`) with one font in each file. A font collection (`.ttc`) doesn't work. A file can be up to 32 MB, and all fonts of a pack together up to 64 MB.
- The three smaller sizes are drawn without smooth edges. Pixel fonts, whose characters are designed dot by dot for one of these sizes, look best there. For `large`, an ordinary font is fine.
- The game draws the letters A to Z, numbers and common signs with its own fonts. All other characters use the fonts in the pack.
- If one of the fonts is missing or can't be used, the game doesn't use the pack at all. The file `ddraw_proxy.log` in the game's folder says which font it is and why.
- If a character is missing from a font, the game draws an empty box instead.
- In a pack with fonts, save every text file as UTF-8. If your pack has translated copies of the game's own files, such as `Zeus_Text.eng`, the text in them has to be UTF-8 too. (In other packs, it is Windows-1252.)
- Please only use fonts whose license allows you to share them, for example fonts under the SIL Open Font License, and put the license in the `fonts` folder too. If you make a font file smaller by taking characters out, check what the license says about changed fonts. Some licenses ask you to give the font another name.

Players can use a Windows input method, for example a Chinese one, when they name a save or look for one, but not yet when they type a new player's name (see the [FAQ](FAQ.md#can-i-type-chinese-in-the-game)). They only see the characters if a language pack has a font with them; otherwise, they see empty boxes. The game's own list of player names is separate: your pack can translate it.

## The game's own text

The original game's text goes in your language's folder too, in files with lines like the ones in `common.txt` (see [How to write a line](#how-to-write-a-line)): one line for each text. You can leave out any file and any line. What you leave out stays in English.

| File | What is in it | The name of a line (its first part) |
|---|---|---|
| `text.txt` | menus, buttons, and the names of buildings and goods | `21.37`: the group and the number of the text, both counted from 0 |
| `mm.txt` | messages, the help, and the text of the adventures that come with the game | `12.title`, `12.subtitle` or `12.body` |
| `eventmsg.txt` | what gods, heroes and other cities write to you | the name of the message, such as `PHRASE_benevolent` |
| `names.txt` | the names of cities, leaders and adventures | `city.`, `leader.` or `adventure.`, and then the code made from the English name (the same code as after it) |
| `adventures\<name of the adventure>.txt` | the text of a custom adventure | the name of the field, such as `Adventure_Title` |

You don't have to work out the codes for `names.txt`. We have [a file with the codes filled in](names.txt), for all the cities, leaders and adventures that come with the game. Copy it to your language's folder and add your translations. Names from adventures that players made are not in it.

For example, this line in `text.txt` translates the first menu at the top of the screen:

```text
1.0 - = Bestand
```

Pericles can't write out these lines with their English for you yet, as it does for its own text. To find the name or number of a text, you need a program that can open the game's `.eng` files. The `report.txt` in the `check` folder only says whether these files are there. It doesn't look at their lines yet. When Pericles can't use some of your lines, for example because a `%d` is missing or the text is too long for its place in the game, those texts stay in English. The file `ddraw_proxy.log` in the game's folder then says for each file how many there are, and names the first one.

- **`%d`, `%s` and `#`** are places where the game puts a number or a word. Your line needs the same ones as the English, in the same order.
- **Words in square brackets**, such as `[city_name]`, are filled in by the game too. You can move them, or leave one out. Don't add one that the English line doesn't have: the whole text then stays in English.
- **`@P` and `@L`** start a new paragraph and a new line. **`@` with a number**, such as `@63`, makes a link to another page of the help. Your line needs every link that the English has, with the same number.
- **Names** of cities, leaders and adventures are only translated on the screen. Saved games and file names keep the English names, so you can switch to another language and still load your saves.
- **The names in the game's list of player names can be translated too.** They are texts 1 to 20 and 22 to 41 of group 197 in `text.txt`. When a player chooses one, the game shows its translation, but the folder with the saved games keeps the English name. Give each name a different translation: if two names have the same one, the game shows the English name after a player chooses either of them.
- **Some texts always stay in English**, because the original game uses them as file names or to find something. Players can see a few of them: the title of the game's window, the name a new player starts with, and the file names of the autosaves. In `text.txt` these are numbers 0, 5, 7, 10 and 11 in group 9, all of groups 53 and 95, and text 0 in group 96. In the adventure editor, the names of the game's own cities, leaders and places stay in English too, because the editor saves them in the adventure.

### Mistakes in the English

Some of the game's English texts have mistakes, such as misspellings or the wrong building. When you play in English, Pericles shows the corrected text, but the mistakes are still in the game's own files. [ORIGINAL_TEXT_FIXES.md](ORIGINAL_TEXT_FIXES.md) lists every correction. When you translate one of those texts, translate the corrected version.

Six of the messages in `eventmsg.txt` have a wrong tag. In your translation, use the tags as described here instead of copying them from the English.

In these five, use `[player_name]` for the player. Pericles accepts it there, although the English line in the game's file doesn't have it. In the original game, the first one is missing its opening bracket, so it shows `player_name]` on the screen. The other four call the player by another leader's name.

- `PHRASE_dionysus_disaster_ends_oracle_prediction`
- `PHRASE_economic_change_initial_announcement_I`
- `PHRASE_economic_change_initial_announcement_D`
- `PHRASE_vassal_terrorized_last_reminder`
- `PHRASE_parentcity_terrorized_last_reminder`

In `PHRASE_economic_change_initial_announcement_I` and `PHRASE_vassal_terrorized_last_reminder`, the English has `[leader_name]` twice. Only the first one is wrong. Keep the second one.

In the sixth message, `PHRASE_independent_chimera_invades_initial_announcement`, the English has `[reason_phrase]` twice. Leave out the first one. Keep the second one.

### If you have translated files of the game already

You can also use whole files with the same names as the English ones: `Zeus_Text.eng`, `Zeus_MM.eng`, `Zeus_Editor_Text.eng` and `Model\Zeus eventmsg.txt`. When such a file is there, Pericles uses it and not the lines above for that part of the game.

- Start from the files of the English edition. Pericles only uses a file that has the same groups with the same number of texts. If something doesn't match, that whole file is not used, and `report.txt` says why.
- If the pack has its own fonts, save the text in these files in UTF-8. Otherwise, save it in Windows-1252, not in UTF-8. (Notepad on a Western European Windows calls it ANSI.)
- Even if your file changes the texts that always stay in English, Pericles uses the English ones. `report.txt` lists the ones your file changed.

## Before you share it

- Take the line `check = on` out of `pack.ini`, and leave the `check` folder out.
- **Only share your own translation.** Please don't copy text from a translated edition of the game or from somebody else's translation, and don't put the original game's English text in the pack. (The lines that start with `# English:` in `common.txt`, `game.txt` and `names.txt` can stay.)
- You can let a translation program or an AI make a first version. But a person has to read every line, and compare it with the English, before you share the pack. Please add a text file called `CREDITS.txt` to the folder, and say in it which parts were made that way and who read them.
- The names after `translators` in `pack.ini` are shown in the game when you click the Credits button in Options > General. Write the name you want to be known by. If you want to thank somebody for reading the translation, add `reviewed_by = Their name` below `translators`. Ask people before you write down their names.

### License

Translations that come with Pericles are released under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/): everyone may use them for anything, without asking. Please only send a translation if you agree to that.

Pericles itself is under the AGPL-3.0. We allow you to translate its English text and to release your translation under CC0.

### Sending it to us

Put your language's folder in a `.zip` file and attach it to a [new issue](https://github.com/riap0526/pericles/issues/new/choose). Say which version of Pericles you made it with, and that you agree to CC0. You don't need to know how to use Git.

If you have a question while you translate, you can ask it on GitHub.

A pack doesn't have to be complete. If you don't have time to keep it up to date, somebody else can go on with it: the report shows which lines are new or have changed.
