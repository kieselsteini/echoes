# victory

An engine for the original data files of **Victory**, the MS-DOS strategy game published by TopWare, written in C23 on top of SDL3, in a single source file ([victory.c](victory.c)).

Graphics, sounds, music, texts and levels are decoded at runtime from your copy of the game. The formats are described in [ASSETS.md](ASSETS.md). The texts of the game are in German.

![Title screen](screenshots/title.png)

## Screenshots

| Campaign map | Mission briefing |
| :---: | :---: |
| ![Campaign map with the regions](screenshots/map.png) | ![Story text in front of bare trees](screenshots/briefing.png) |
| **Village** | **Stone circle** |
| ![Village with barns and cows](screenshots/village.png) | ![Warriors at a stone circle](screenshots/shrine.png) |

### High resolution and fog of war

Both are optional and switched on in these pictures.

| Fortified village | Village by the river |
| :---: | :---: |
| ![Village with a palisade in high resolution with fog of war](screenshots/hires-fortress.png) | ![Village next to a river in high resolution with fog of war](screenshots/hires-river.png) |

## Features

- The campaign with its map of 25 regions and three difficulty levels
- Duels for two players over the network (TCP/IP), an addition to the original
- Sound effects and FM-synthesized music
- Four save slots
- Optional high resolution and fog of war
- 4:3 picture, resizable window and fullscreen

## Game data

The game data is **not** part of this project. You need the files of an original copy of Victory (DOS).

The engine needs these files, the subdirectories have to be kept:

- `GRAF.DAT`, `PAL.DAT` and `FONT.DAT`
- `GRAF/LEVEL.DAT` and `GRAF/LEVEL.INI`
- the music in `GRAF/GRAF.001` to `GRAF/GRAF.018`
- the sounds in `DATA/W001.DAT` to `DATA/W055.DAT`

victory searches for `GRAF.DAT` in this order and loads all files from the first directory where it finds it:

1. the current directory
2. the `data` subdirectory of the current directory
3. the directory of the executable (`SDL_GetBasePath`)
4. the preferences directory (`SDL_GetPrefPath`)

A directory given on the command line is used instead:

```bash
./victory /path/to/game
```

The preferences directory also holds the save games (`SAVE.001` to `SAVE.004`) and the settings (`victory.ini`). It depends on the operating system:

| System | Directory |
| --- | --- |
| Linux | `$XDG_DATA_HOME/echoes/victory/`, usually `~/.local/share/echoes/victory/` |
| Windows | `%APPDATA%\echoes\victory\`, usually `C:\Users\<name>\AppData\Roaming\echoes\victory\` |
| macOS | `~/Library/Application Support/echoes/victory/` |

File names are case sensitive on Linux, so the files have to be named in upper case as listed above and the `data` subdirectory of the current directory in lower case.

Earlier versions of victory stored save games next to the game data. Copy them to the preferences directory to keep using them.

## Building

You need a C compiler with C23 support, `pkg-config`, [SDL3](https://github.com/libsdl-org/SDL) and [SDL3_net](https://github.com/libsdl-org/SDL_net).

On macOS with Homebrew:

```bash
brew install sdl3 sdl3_net pkgconf
```

Then build and run:

```bash
make
```

```bash
./victory
```

`make clean` removes the binary.

## Controls

The left mouse button selects (drag to select several warriors) and presses buttons, the right button gives orders. Clicking the minimap moves the view.

| Key | Action |
| --- | --- |
| Arrow keys | Scroll the map (or move the mouse to the screen border) |
| 1 ... 0 | Recall a group, with Shift store it |
| S | Stop |
| C | Cast the storm spell |
| M | Show or hide the minimap |
| Z | Show or hide the mission objective |
| - / + | Scroll slower or faster |
| Keypad - / + | Change the game speed |
| F1 / F2 | Music on / off |
| F3 / F4 | Volume down / up |
| F11 or Alt+Enter | Toggle fullscreen |
| Esc | Game menu |

## Duel

The maps for the duel are part of [victory.c](victory.c).

Choose *Duell* on the title screen. One player picks a map and waits, the other one enters the shown address. The connection uses TCP port 7777, both players need the same version of the engine. The host sends the map to the other player.

## License

The source code of victory is released into the public domain under the [Unlicense](../LICENSE).

The license does not cover material from the original game, such as the game data and the screenshots showing its artwork.

## Legal

This is an unofficial fan project, not affiliated with or endorsed by TopWare. The game data, including the artwork visible in the screenshots, is the property of its owners.

## Author

Sebastian Steinhauer
