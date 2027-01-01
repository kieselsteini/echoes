# echoes

A growing collection of engines which reimplement classic DOS games, written in modern C23 on top of SDL3.

- **Original data files required.** This project contains engines, not games. To play, you need the data files of an original copy of the respective game.
- **One directory per game.** Each engine lives in its own directory, together with its build instructions and documentation.
- **One C file per game.** Each engine consists of a single C23 source file.

These engines are developed with full AI assistance. They may deviate from the original games in places.

## Games

| Screenshot | Game | Engine | Completeness |
| :---: | --- | --- | :---: |
| <a href="warcraft1/"><img src="warcraft1/screenshots/title.png" width="240" alt="Title screen of Warcraft: Orcs & Humans"></a> | **Warcraft: Orcs & Humans** (Blizzard 1994) | [warcraft1](warcraft1/) ([war1.c](warcraft1/war1.c)) | ~95% |
| <a href="victory/"><img src="victory/screenshots/title.png" width="240" alt="Title screen of Victory"></a> | **Victory** (TopWare 1996) | [victory](victory/) ([victory.c](victory/victory.c)) | ~99% |
| <a href="warcraft2/"><img src="warcraft2/screenshots/title.png" width="240" alt="Title screen of Warcraft II: Tides of Darkness"></a> | **Warcraft II: Tides of Darkness** (Blizzard 1995) | [warcraft2](warcraft2/) ([war2.c](warcraft2/war2.c)) | ~95% |

Completeness is a rough estimate of how much of the original game is implemented, not a measured value.

### What works

- **Warcraft: Orcs & Humans**: both campaigns with briefings and cutscenes, custom games, computer opponents, saved games and network games for two players. High resolution and fog of war are optional additions.
- **Victory**: the campaign with its 25 regions and three difficulty levels, and saved games. Duels over the network, high resolution and fog of war are additions.
- **Warcraft II: Tides of Darkness**: both campaigns with all 28 missions, the intro, the videos between the acts and both endings, own scenarios and map files, all spells, ships and flying units, computer opponents, saved games and matches for up to eight players. Allied towns do not work on their own until they are rescued, and the audio tracks of the CD are not played. See [Not yet there](warcraft2/README.md#not-yet-there).

See the README in each game's directory for the required data files, building and controls.

## Multiplayer

All games use port **7777** by default (TCP; Warcraft II also searches the local network on UDP port 7777). Only one game at a time can wait for players on this port of a computer.

## License

The source code is released into the public domain under the [Unlicense](LICENSE). The license does not cover material from the original games, such as their data, artwork shown in screenshots, or tables taken from the original programs.

## Legal

This is an unofficial fan project, not affiliated with or endorsed by the publishers of the original games. All trademarks and game data are the property of their respective owners.
