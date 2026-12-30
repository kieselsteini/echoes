# war1

An engine for the original **Warcraft: Orcs & Humans** data files, written in C23 on top of SDL3, in a single source file ([war1.c](war1.c)).

Graphics, maps, sounds, music and mission texts are all decoded at runtime from your copy of the game. Unit statistics, messages and AdLib instruments of the original program are included as tables in the source.

This engine was created entirely with Claude Opus 5.6.

![Title screen](screenshots/title.png)

## Screenshots

| Human briefing | Orc briefing |
| :---: | :---: |
| ![Human mission briefing](screenshots/briefing-human.png) | ![Orc mission briefing](screenshots/briefing-orc.png) |
| **Defending the town** | **The orc camp** |
| ![Orcs attacking a human base](screenshots/battle-human.png) | ![Orc base with selected grunt](screenshots/battle-orc.png) |

<p align="center">
  <img src="screenshots/dungeon.png" width="50%" alt="A group of soldiers in a dungeon">
</p>

### High resolution and fog of war

Both are optional and switched on in these pictures.

| Human town | Orc town |
| :---: | :---: |
| ![Human town in high resolution with fog of war](screenshots/hires-human.png) | ![Orc town in high resolution with fog of war](screenshots/hires-orc.png) |

## Features

- Human and orc campaigns with briefings and cutscenes
- Custom games on 21 maps, including dungeons, playing either race
- Two player games over the network (TCP/IP)
- Computer opponents
- Sound effects, voices and FM-synthesized music
- Saving and loading with seven named slots and the original dialogs
- An extra icon in the top bar showing the current and maximum number of units (the original bar has icons for lumber and gold only)
- Optional high resolution: the map shows twice as much in each direction, the interface keeps its size (switch it in the options, key H)
- Optional fog of war, not part of the original: explored areas outside of the view of your units and buildings are darkened, other units are hidden there and buildings are shown as you saw them last (switch it in the options, key F). It changes what you see and can click, the rules of the game stay the same
- Original 320x200 picture in a 4:3 aspect ratio, resizable window and fullscreen

## Game data

The game data is **not** part of this project. You need the files of an original copy of Warcraft: Orcs & Humans (DOS).

The engine needs `DATA.WAR`. The other `*.WAR` files are cutscenes, they are optional and skipped when missing. All of them are in the `DATA` directory of the game and have to stay together in one directory.

war1 searches for `DATA.WAR` in this order and loads all files from the first directory where it finds it:

1. the current directory
2. the `data` subdirectory of the current directory
3. the directory of the executable (`SDL_GetBasePath`)
4. the preferences directory (`SDL_GetPrefPath`)

The preferences directory depends on the operating system:

| System | Directory |
| --- | --- |
| Linux | `$XDG_DATA_HOME/echoes/war1/`, usually `~/.local/share/echoes/war1/` |
| Windows | `%APPDATA%\echoes\war1\`, usually `C:\Users\<name>\AppData\Roaming\echoes\war1\` |
| macOS | `~/Library/Application Support/echoes/war1/` |

File names are case sensitive on Linux, so the files have to be named in upper case (`DATA.WAR`) and the subdirectory in lower case (`data`).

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
./war1
```

`make clean` removes the binary.

## Controls

The game is played with the mouse: the left button selects units (drag to select up to four) and presses buttons, the right button gives context dependent orders. Holding Shift adds units to the selection or removes them. Menu entries and command buttons also have hotkeys, shown as the highlighted letter.

| Key | Action |
| --- | --- |
| Arrow keys | Scroll the map (or move the mouse to the screen border) |
| C | Center the view on the selected unit |
| + / - | Change the game speed |
| F5 / F9 | Open the save / load dialog |
| F8 | Show the mission objective |
| F10 or Esc | Game menu |
| F11 | Toggle fullscreen |
| Enter | Message line (for cheat codes) |
| Ctrl+M / Ctrl+S | Toggle music / sound effects |
| Ctrl+X | Quit |

As in the original there are seven save slots. To save, choose a slot with the mouse or the keys 1 to 7, type a name and press Enter. To load from the title screen choose *Load existing game* and *Single Player*. The slots are stored as `save1.dat` to `save7.dat` in the preferences directory. Saving is not available in network games, and saved games may stop loading after an update while the project is in development.

## Multiplayer

Both players need the same version of war1 and the same game data. Choose *Start a new game* and one of the connection types (they all use the same network code), then one player waits and the other connects to the shown address. The default port is TCP 11994.

It can also be started from the command line:

```bash
./war1 -host 168
```

```bash
./war1 -join 192.168.1.10 -orc
```

| Option | Meaning |
| --- | --- |
| `-host <scenario>` | Wait for another player, `168` to `181` are the maps for two players |
| `-join <address>` | Connect to a waiting player |
| `-orc` | Play as the orcs (humans are the default) |
| `-port <port>` | Use another port |

## Headless test mode

A scenario can be simulated without a window, which is handy for testing:

```bash
./war1 -test 117 3000 -auto -shot shot.bmp
```

This runs scenario `117` for 3000 game ticks (30 per second), prints a summary and writes a screenshot. With `-auto` the computer also plays your side.

## License

The source code of war1 is free and unencumbered software released into the public domain under the [Unlicense](../LICENSE).

The license does not cover material from the original game: the game data, the screenshots showing its artwork, and the tables taken from the original program (unit statistics, messages and AdLib instruments).

## Legal

This is an unofficial fan project, not affiliated with or endorsed by Blizzard Entertainment. Warcraft is a trademark of Blizzard Entertainment. The game data, including the artwork visible in the screenshots, is the property of its owners.

## Author

Sebastian Steinhauer
