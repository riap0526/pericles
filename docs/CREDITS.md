# Credits

Back to the [README](../README.md).

*Zeus: Master of Olympus* and *Poseidon* were made by Impressions Games and published by Sierra. Pericles would not exist without them, or without the people and projects on this page.

## Programs and projects

Pericles uses code from:

- **[Augustus](https://github.com/Keriew/augustus)** (AGPL-3.0): the code that makes smooth scrolling start and stop gently (`core/speed.c`, see `third_party/augustus/`). Its display scale, game speed, settings, hotkeys and pause menu were also the models for ours.
- **[Julius](https://github.com/bvschaik/julius)** (AGPL-3.0): the code that packs and unpacks the data in saved games (`core/zip.c`, see `third_party/julius/`). We also studied how it draws the city and keeps time.
- **Libraries**: [SDL3](https://github.com/libsdl-org/SDL) (zlib), [Dear ImGui](https://github.com/ocornut/imgui) (MIT), [MinHook](https://github.com/TsudaKageyu/minhook) (BSD-2-Clause), and miniz and stb (public domain, the copies in SDL and Dear ImGui). Their licenses are in [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md).

We learned from these projects, but use no code from them:

- **[OpenRCT2](https://github.com/OpenRCT2/OpenRCT2)**: the approach of starting inside the original program and replacing it step by step.
- **[Akhenaten](https://github.com/dalerank/Akhenaten)**: its description of the `.sg3` image format, which helped us read the game's own images.
- **[zeus-qol](https://github.com/andrehamon/zeus-qol)**: how its improvements for Zeus are structured, its map scaling and its picture of the whole city.
- **[ZeusTools](https://github.com/Remilia-D/ZeusTools)**: its author found the bug in the original game that stops some animations after Windows has run for about 25 days without a restart.
- **Pecunia's Zeus and Poseidon animation fix patch** (2018): studied to find where the original's animations of people go wrong.

The icon is a coin with the head of Pericles. A small program cut the head out of [a photo of his bust in the Vatican Museums](https://commons.wikimedia.org/wiki/File:Pericles_Pio-Clementino_Inv269_n3.jpg) by Marie-Lan Nguyen (public domain), colored it and drew the coin around it. No AI image generator was used.

## Translators

- **Traditional Chinese**: [Remilia-D](https://github.com/Remilia-D); edited and finalized by [the author of Pericles](https://github.com/riap0526)
- **Simplified Chinese**: [Remilia-D](https://github.com/Remilia-D)

These language packs come with Pericles. The `CREDITS.txt` file in each pack says who translated it and which parts have been checked. You can also see the names in the game: Options > General > *Credits*.

If you would like to translate Pericles into your language, see [Making a language pack](LANGUAGE_PACKS.md).

## Bug reports and suggestions

Thank you to everyone who has given us feedback, suggested an idea or reported a bug. Many of the features and fixes in Pericles began that way. We would especially like to thank:

- **GitHub**: [Travahar](https://github.com/Travahar), [jokermedia07](https://github.com/jokermedia07), [Remilia-D](https://github.com/Remilia-D)
- **Reddit**: Gefarate
- **YouTube**: [Ibegu Games](https://www.youtube.com/@IbeguGames)

If you have also sent us feedback and would like to be on this list, or if you would like us to change or remove your name, please tell us on GitHub.
