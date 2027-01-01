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
| ![Mages cast fireball and blizzard on an orc fortress](screenshots/spells.png) | ![Statistics after a victory](screenshots/statistics.png) |

## Features

- Human and orc campaigns with act screens, spoken briefings and the goals of all 28 missions
- The videos of the CD: the intro (at the first start, later with the button of the main menu), one before the second, third and fourth act of each campaign and both endings. Any key or button skips them
- Own scenarios on the 28 built in maps or map files (`*.PUD`) against up to seven allied computer opponents
- Multiplayer for up to eight players over TCP/IP, with a search in the local network, computer opponents, alliances, messages and saved matches
- Land units, ships and flying units, oil, upgrades of units and buildings
- All 18 spells of mages, death knights, paladins and ogre-magi with mana and research, cast by the computers too
- Patrol, stand ground and repair, the computers repair their buildings too
- Soldiers help their neighbours who are attacked, workers and units which cannot fight back run away
- Catapults, ballistas and battleships attack a place on the ground; their shells, cannon balls, gryphons and dragons hurt everything around the place they hit, your own units too
- Submerged submarines and giant turtles, which only submarines, towers, flying machines and zeppelins find
- The heroes of the campaigns, the runestone, and walls which workers build in multiplayer matches
- Dwarven demolition squads and goblin sappers, which blow holes into walls, forests and rocks
- Statistics with score and rank after each game, then the next mission up to the last words of the campaign
- Saving and loading with the windows of the original
- The demo of the full version: computers fight each other when nobody touches the main menu for 20 seconds
- Screenshots as PNG files
- The list of hotkeys (Ctrl+H) and the credits
- Sound effects, FM-synthesized music and the own voices of all units, which lose their patience when they are clicked too often. Animals do not survive it
- Damaged buildings burn
- Original 640x480 picture in a resizable window or fullscreen

## Game data

The game data is **not** part of this project. You need the files of an original copy of Warcraft II: Tides of Darkness (DOS). The full version is used with its own texts, it has been tested with the German one. The few texts which the engine adds are German or English, depending on the language of the data. The engine was started with the shareware version, which has not been tested again since the support of the full version.

Needed are `MAINDAT.WAR`, `REZDAT.WAR` and `STRDAT.WAR`. `SFXDAT.SUD` (sound effects), `MUDDAT.CUD` (intro, videos of the campaigns and endings, only on the CD) and `SNDDAT.WAR` (narrator of the briefings, only on the CD) are optional. They are in the `DATA` directory of the game and have to stay together.

war2 searches for them in this order, in the directory itself and in its subdirectories `DATA` and `DEMODATA`:

1. the directory given on the command line (then no other is searched)
2. the current directory
3. the `data` subdirectory of the current directory
4. the directory of the executable (`SDL_GetBasePath`)
5. the preferences directory (`SDL_GetPrefPath`), which also holds the settings and the saved games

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

### Tests

```sh
make test DATA=/path/to/WAR2
```

compiles the programs in `tests/` together with the engine and runs them, which takes about two minutes. They need the
data of the full version with its map files (`*.PUD`) and check the rules of the game, the menus, saved games and matches of
several programs over the network. Output and pictures are in `tests/build/`. `sh tests/run.sh /path/to/WAR2 ships walls` runs
single tests.

## Controls

The left button selects units and presses buttons, the right button gives orders. Buttons and menus also have hotkeys, shown as the highlighted letter.

| Key | Action |
|-----|--------|
| Arrow keys | scroll the map |
| F10 | game menu |
| Return | type a message to other players in a match, or a cheat |
| F1, F5 | help, options (full version, Ctrl+O too) |
| Ctrl+H | list of the hotkeys |
| Shift+F2, F3, F4 | remember a place of the map |
| F2, F3, F4 | go to this place |
| Ctrl+Z | go to the selected unit |
| +, - | speed of the game, not in a match |
| Ctrl+T | tips |
| Ctrl+R | start the mission again |
| Ctrl+Q, Ctrl+X | back to the main menu, leave the program |
| F7, F8, F9 | sound, speed, preferences (full version) |
| Tab | terrain of the minimap on / off |
| Alt+M, Alt+S | music, sound effects on / off |
| Ctrl+M, Ctrl+S | sound settings; on / off outside of a game and in the shareware version |
| F11, F12 | save, load (full version, during a game) |
| Print, Cmd+P or Windows+P | save a screenshot |
| Alt+Return | fullscreen (F11 too outside of a game and in the shareware version) |

Screenshots are `screen00.png`, `screen01.png` and so on in the preferences directory, always with 640x480 pixels.

In a game of the full version Alt works like Ctrl for all of them but M and S. The shareware version only has the arrow keys,
F10, Return, the keys for the sound, for fullscreen and for screenshots.

| Mouse | Action |
|-------|--------|
| Shift+click, Shift+drag | add units to the selection, a click on a selected unit removes it |
| Alt+click | select the last group of a unit |
| Click on a portrait | select only this unit of a group, show the place of a single unit |
| Shift+click on a portrait | remove the unit from the group |
| Click on a passenger | unload only this one |

Units which stand close together keep their formation on the way. A click into the middle of the group gathers them.
Units which are sent to a unit of their own side follow it, until it does something else than to walk or to wait.

Units board a transport with a click onto it, the transport unloads everybody at the coast with the key U. Its passengers
are shown in the info box.

The lowest line tells why something cannot be built. Halls keep a distance of three tiles to gold mines, shipyards and
refineries four tiles to the oil. A trained unit is lost if the exit of its building is blocked, but its costs are paid back. All
players share 600 units and buildings in equal parts. News like finished work or an attack are only written if the
speech is switched off.

Later missions add more units, buildings and upgrades of the hall and the tower. Each mission offers what the original
allows there.

While a mission runs the mouse is kept inside of the window, move it to a border to scroll. Menus and dialogs (F10)
release it, as does switching to another program.

## Statistics

A victory or a defeat leads to the statistics of the full version. Every destroyed unit and building of somebody else gives
points, a victory 500 more. The score of a campaign grows from mission to mission and decides about the rank, cheats
spoil it. "Weiter", Return, Escape or Space goes on: after a victory with the next mission, after a defeat with the same
one and its old score, after an own scenario or a match with the main menu. The shareware skips this screen.

## Saving and loading

The full version saves a game with F11 or the game menu, also after a victory. Type a name or pick an entry of the list
to replace it. Games are loaded with F12, the game menu or "Spiel laden" of the menu for one player. There is room for 32
of them, the newest one comes first. A match of the multiplayer can only be
saved and loaded by its host, see below.

The files `save1.sav` to `save32.sav` lie in the directory of the settings. They are not compatible with those of the
original game, and a new version of the engine may not be able to read old ones. Such files and damaged ones are not
listed or are refused.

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
| `every little thing she does` | magicians know all spells and always have all of their mana (switch) |
| `deck me out` | all upgrades of weapons, shields, ships, siege engines and rangers or berserkers |
| `there can be only one` | the end of the campaign (full version) |
| `noglues` | no acts, briefings and statistics between the missions, until it is typed again (full version) |
| `tigerlily` | allows to jump to a mission with `human 1` to `human 14` and `orc 1` to `orc 14`, until the game is closed (full version) |

In a match the host chooses in the lobby if cheats are allowed ("Cheat-Codes: zugelassen"). They count for all players then,
and everybody sees who has typed one. `showpath`, `unite the clans`, `you pitiful worm`, `never a winner`, `tigerlily`,
`there can be only one` and `noglues` only work for a single player. What is no cheat is sent as a message.

## Own scenarios

"eigenes Szenario" of the menu for one player (full version only) starts one of the 28 built in scenarios or a map of your own against up to
seven computers. Side, resources, landscape, starting units and the number of opponents can be chosen. All computers
work together against the player: they found a town, research upgrades, build ships and flying units and attack. Their
magicians cast the spells they know. New soldiers guard the
side of the base which faces the enemy and go back if they are outnumbered. Walls in their way are torn down. The attacks come in waves against the regions
far away from the hall, transports carry troops over the water with an escort of ships. A computer which has lost nearly
all of its buildings attacks with everything it has.

Blacksmith, lumber mill, foundry and church research upgrades. The buttons of the units change with the weapons and
shields, the yellow numbers show what has been gained.

"eigenes Szenario laden" of the menu which ends the scenario goes back to these settings. Ctrl+R starts the same scenario again.

### Maps of your own

Choose "eigenes Szenario" as type in the window which selects the scenario, for one player and in the lobby of the multiplayer.
It lists all map files (`*.PUD`) of these places, each with and without a subdirectory `maps`:

1. the preferences directory, for example `~/Library/Application Support/echoes/war2/maps/` on macOS
2. the directory of the game data and the one above `DATA`

The list is read again whenever the window opens. If a file name exists several times the first one counts. Files which are
damaged, not square, or have less than two start positions are left out. A saved game contains its map, so the file can be
removed later. Maps of the expansion "Beyond the Dark Portal" have not been tested, its landscape and units are missing.
Only units of players who take part are used, a map with a story of its own does not work like in the original.

## Multiplayer

Up to eight players can fight each other. "Multiplayer-Spiel" of the main menu (full version only) asks for a name and
a way to connect:

- **TCP/IP** (instead of the modem of the original): enter the address of the host and "anrufen" to join, or
  "antworten" to open a game.
- **LAN-Netzwerk** (instead of IPX): games of the local network are searched with UDP broadcasts and listed. Pick one
  and join it, or open a new one.

The direct cable connection of the original has been dropped. In the lobby the host picks one of the 28 built in
scenarios or a map file, which is sent to the others when the game starts. The host also
closes or frees places, gives them to computer opponents, removes players and sets fog of war, resources, landscape, positions, starting
units and whether cheats work. Everybody chooses an own side. The game starts when all players are ready.

A match can be started from the command line too, it begins when all players have joined:

```sh
./war2 DOS --host ALAMO.PUD --players 3
./war2 DOS --join 192.168.1.20 --race orc
```

The host uses TCP port 7777, the search of the local network UDP port 7777. A firewall has to let `war2` receive
connections (macOS asks for it). Games opened with `--port` are not found by the search. Every player needs the same
version of the engine and of the game data. All computers calculate the same game and only send the orders of the
players. It has only been tried on one machine.

### Playing together

- **Messages**: press Return, type and press Return again. "Nachrichten" in the upper right corner chooses who gets them.
- **Alliances**: "Verbündete" in the upper right corner chooses whom your units leave in peace. This counts for your side
  only, the other player has to do the same and can be a traitor. Computer opponents are allied with each other and
  cannot be chosen. Allies are framed in yellow, they do not share what they see.
- **Victory**: the last player wins. Allies win together if everybody who is left is allied with all others and has ticked
  "Gemeinsamer Sieg". This is not possible while a computer opponent is alive.
- **Host**: the match runs over the computer of the host, it ends for everybody when the host quits. A host who has lost
  or surrenders can stay and watch the whole map until the others have finished.
- **Back to the lobby**: "zurück in Chatroom" of the menu which ends the scenario ends the match and brings everybody back to the
  lobby, where the host can change the settings and start again. With more than two players only the host can do it.
- **Missing players**: if the orders of somebody do not arrive for three seconds, a window tells who it is. The host throws
  these players out with Alt+F2, everybody can leave with Ctrl+F1.

### Saved matches

Only the host can save, load and restart a match, with the same keys and windows as in other games (Ctrl+R restarts). During a match it is
loaded for everybody at once. To go on later the host opens a lobby and chooses "gespeichertes Spiel" as type in the window
which selects the scenario. As many players are needed as were left in the match. Everybody gets the side with the own
name, other names take the remaining ones. A match which has been loaded cannot be restarted.

## Not yet there

The audio tracks of the CD are not played, the music always comes from the FM synthesis. Towns of allies wait until they
are rescued, they do not work on their own. The "Warcraft I" mouse control is a guess: the right button gives no
orders there.

## License

The source code of war2 is free and unencumbered software released into the public domain under the [Unlicense](../LICENSE).

The license does not cover material from the original game: the game data, the screenshots showing its artwork, and the tables taken from the original program (limits of the campaign missions and AdLib instruments).

## Legal

This is an unofficial fan project, not affiliated with or endorsed by Blizzard Entertainment. Warcraft is a trademark of Blizzard Entertainment. The game data, including the artwork visible in the screenshots, is the property of its owners.

## Author

Sebastian Steinhauer
