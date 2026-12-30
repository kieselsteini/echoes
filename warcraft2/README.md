# war2

An engine for the original **Warcraft II: Tides of Darkness** data files (DOS), written in C23 on top of SDL3, in a single source file ([war2.c](war2.c)).

Graphics, maps, unit data, animations, sounds, music, videos and texts are all decoded at runtime from your copy of the game. The formats are described in [ASSETS.md](ASSETS.md). The limits of the campaign missions and the AdLib instruments of the original program are included as tables in the source.

The engine is under construction, see [Not yet there](#not-yet-there). It was created entirely with Claude Opus 5.6.

![Title screen](screenshots/title.png)

## Screenshots

The pictures show the German full version.

| Human briefing | Orc briefing |
| :---: | :---: |
| ![Human mission briefing](screenshots/briefing-human.png) | ![Orc mission briefing](screenshots/briefing-orc.png) |
| **Human castle** | **Orc town in the winter** |
| ![Human castle with its town](screenshots/town-human.png) | ![Orc great hall in the snow](screenshots/town-orc.png) |
| **Own scenario** | **Main menu** |
| ![Menu which sets up an own scenario](screenshots/custom.png) | ![Main menu](screenshots/menu.png) |
| **A computer opponent at the coast** | **A computer opponent with its army** |
| ![Town of a computer player with shipyard and foundry](screenshots/custom-coast.png) | ![Town of a computer player with ogres and catapults](screenshots/custom-army.png) |
| **Magicians attack a fortress** | |
| ![Mages cast fireball and blizzard on an orc fortress](screenshots/spells.png) | |

## Features

- Human and orc campaigns with act screens, spoken briefings and videos; the first three missions of both can be played, the others can be loaded with a cheat but miss some of their goals
- Own scenarios on the 28 built in maps against up to seven allied computer opponents
- Multiplayer for up to eight players over TCP/IP, with a search in the local network
- Land units, ships and flying units, oil, upgrades of units and buildings
- All 18 spells of mages, death knights, paladins and ogre-magi with mana and research, cast by the computers too
- Dwarven demolition squads and goblin sappers, which blow holes into walls, forests and rocks
- Sound effects, voices and FM-synthesized music
- Original 640x480 picture in a resizable window or fullscreen

## Game data

The game data is **not** part of this project. You need the files of an original copy of Warcraft II: Tides of Darkness (DOS). The full version is used with its own texts, it has been tested with the German one. The engine was started with the shareware version, which has not been tested again since the support of the full version.

Needed are `MAINDAT.WAR`, `REZDAT.WAR` and `STRDAT.WAR`. `SFXDAT.SUD` (sound effects), `MUDDAT.CUD` (videos) and `SNDDAT.WAR` (narrator of the briefings, only on the CD) are optional. They are in the `DATA` directory of the game and have to stay together.

war2 searches for them in this order, in the directory itself and in its subdirectories `DATA` and `DEMODATA`:

1. the directory given on the command line (then no other is searched)
2. the current directory
3. the `data` subdirectory of the current directory
4. the directory of the executable (`SDL_GetBasePath`)
5. the preferences directory (`SDL_GetPrefPath`), which also holds the settings

| System | Preferences directory |
| --- | --- |
| Linux | `$XDG_DATA_HOME/echoes/war2/`, usually `~/.local/share/echoes/war2/` |
| Windows | `%APPDATA%\echoes\war2\`, usually `C:\Users\<name>\AppData\Roaming\echoes\war2\` |
| macOS | `~/Library/Application Support/echoes/war2/` |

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
./war2 path/to/warcraft2
```

`make clean` removes the binary.

## Controls

The left button selects units and presses buttons, the right button gives orders. Buttons and menus also have hotkeys, shown as the highlighted letter.

| Key | Action |
|-----|--------|
| Arrow keys | scroll the map |
| F10 | game menu |
| Return | type a message (cheats) |
| F1, F5 | help, options (full version) |
| F7, F8, F9 | sound, speed, preferences (full version) |
| Tab | terrain of the minimap on / off |
| Ctrl+M, Ctrl+S | music, sound effects on / off |
| F11, Alt+Return | fullscreen |

Units board a transport with a click onto it, the transport unloads at the coast with the key U.

Later missions add more units, buildings and upgrades of the hall and the tower. Each mission offers what the original
allows there.

While a mission runs the mouse is kept inside of the window, move it to a border to scroll. Menus and dialogs (F10)
release it, as does switching to another program.

## Cheats

Press Return during a mission, type the sentence and press Return again. Most switches are turned off by typing them
once more.

| Message | Effect |
|---------|--------|
| `glittering prizes` | 10000 gold, 5000 lumber and 5000 oil, for the computers too |
| `valdez` | 5000 oil |
| `make it so` | faster building, training and research, for the computers too (switch) |
| `hatchet` | trees are felled with two strokes (switch) |
| `it is a good day to die` | own units cannot be hurt and kill with one hit (switch) |
| `on screen` | the whole map can be seen (switch) |
| `showpath` | the whole map is explored |
| `unite the clans` | the mission is won |
| `you pitiful worm` | the mission is lost |
| `never a winner` | the mission neither ends with victory nor with defeat (switch) |
| `disco` | plays another song (switch) |
| `every little thing she does` | magicians always have all of their mana (switch) |
| `tigerlily` | allows to jump to a mission with `human 1` to `human 14` and `orc 1` to `orc 14` (full version) |

Not available yet: `deck me out` (all upgrades), and because the engine does not have what they act on:
`noglues` (magic traps), `there can be only one` (end of the campaign).

## Own scenarios

"eigenes Szenario" of the menu for one player (full version only) starts one of the 28 built in scenarios against up to
seven computers. Side, resources, landscape, starting units and the number of opponents can be chosen. All computers
work together against the player: they found a town, research upgrades, build ships and flying units and attack. Their
magicians cast the spells they know. They do not yet carry troops over the water.

Blacksmith, lumber mill, foundry and church research upgrades. The buttons of the units change with the weapons and
shields, the yellow numbers show what has been gained.

## Multiplayer

Up to eight players can fight each other. "Multiplayer-Spiel" of the main menu (full version only) asks for a name and
a way to connect:

- **TCP/IP** (instead of the modem of the original): enter the address of the host and "anrufen" to join, or
  "antworten" to open a game.
- **LAN-Netzwerk** (instead of IPX): games of the local network are searched with UDP broadcasts and listed. Pick one
  and join it, or open a new one.

The direct cable connection of the original has been dropped. In the lobby the host picks one of the 28 built in
scenarios, closes or frees places, removes players and sets fog of war, resources, landscape, positions and starting
units. Everybody chooses an own side. The game starts when all players are ready.

Maps of your own (`*.PUD`) can be played from the command line, the match starts when all players have joined:

```sh
./war2 DOS --host ALAMO.PUD --players 3
./war2 DOS --join 192.168.1.20 --race orc
```

The host uses TCP port 7777, the search of the local network UDP port 7777. A firewall has to let `war2` receive
connections (macOS asks for it). Games opened with `--port` are not found by the search. Every player needs the same
version of the engine and of the game data. All computers calculate the same game and only send the orders of the
players, so cheats are not available. There are no computer opponents, alliances or chat messages yet. It has only been
tried on one machine.

## Not yet there

Saving and loading, the hotkey help, the credits, the intro videos of the CD, patrol, stand
ground, repair, splash damage, submerged submarines and the goals of the missions after the third one. The "Warcraft I" mouse control is a guess: the right button gives no
orders there.

## License

The source code of war2 is free and unencumbered software released into the public domain under the [Unlicense](../LICENSE).

The license does not cover material from the original game: the game data, the screenshots showing its artwork, and the tables taken from the original program (limits of the campaign missions and AdLib instruments).

## Legal

This is an unofficial fan project, not affiliated with or endorsed by Blizzard Entertainment. Warcraft is a trademark of Blizzard Entertainment. The game data, including the artwork visible in the screenshots, is the property of its owners.

## Author

Sebastian Steinhauer
