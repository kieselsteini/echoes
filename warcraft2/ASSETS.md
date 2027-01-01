# Warcraft II asset formats

Notes on the data files of *Warcraft II: Tides of Darkness* (DOS), as far as `war2.c` needs them.

Most of this comes from analyzing the **shareware version**; the entry numbers in the tables are its numbers. The differences of the full version are listed in [Full version](#full-version). Statements marked *(assumed)* or listed under [Open questions](#open-questions) are not confirmed.

All numbers are little endian. `u8`, `u16` and `u32` are unsigned integers.

## Files

| File | Content |
|------|---------|
| `MAINDAT.WAR` | graphics, palettes, fonts, tilesets, maps, unit data, scripts, logo video |
| `REZDAT.WAR` | menu backgrounds, buttons, dialogs, screen layouts |
| `STRDAT.WAR` | texts |
| `SNDDAT.WAR` | sounds of the shareware, speech of the CD |
| `MUDDAT.CUD` | videos, same container as the `.WAR` files (optional) |
| `WAR2.EXE` | a few timing constants are only found here |

## Archive container

| Offset | Type | Meaning |
|--------|------|---------|
| 0 | u32 | magic `0x18` |
| 4 | u16 | number of entries `n` |
| 6 | u16 | id of the archive |
| 8 | u32 × n | file offset of each entry, `0xFFFFFFFF` = no entry |

An entry ends where the next existing entry starts. It begins with a `u32` head: the low 24 bits are the unpacked size, a non-zero top byte means the data is compressed.

The shareware version keeps removed entries as a single byte. Treat anything shorter than the head as missing.

`WAR2.EXE` refers to the entries of `MAINDAT.WAR` with the id *index + 1000*.

### Compression

LZSS with a window of 4096 bytes, initially zero. Every output byte is also written to the window at *output position mod 4096*.

A flag byte controls the next eight items, starting with bit 0:

- bit set: one literal byte
- bit clear: a `u16` value `v`; copy `(v >> 12) + 3` bytes, starting at the **absolute** window position `v & 0xFFF`

## Graphics

All graphics use 8 bit palette indices.

### Palette

768 bytes: 256 × (red, green, blue) with 6 bits each, as for the VGA hardware.

In the game palette the four entries starting at 208 are the color of player 0. Player `p` uses the four entries starting at `208 + 4 × p`,
but player 7 is yellow and uses 12 to 15 (table in `WAR2.EXE`). The dots of the minimap use the entries 208, 1, 216, 220, 224, 228, 255 and 2,
250 for the own units and 251 for neutral ones. Rescued units and corpses keep their color.

### Picture

`u16 width`, `u16 height`, then `width × height` pixels.

### Cursor

`u16 hot_x`, `u16 hot_y`, `u16 width`, `u16 height`, then the pixels. Index 0 is transparent.

### Sprite

| Offset | Type | Meaning |
|--------|------|---------|
| 0 | u16 | number of frames |
| 2 | u16 | width of a frame |
| 4 | u16 | height of a frame |
| 6 | 8 bytes × frames | `u8 x`, `u8 y`, `u8 w`, `u8 h`, `u32 offset` |

`x`, `y`, `w`, `h` describe the used area inside of the frame, `offset` is relative to the start of the entry.

There are two kinds of pixel data:

- **Compressed** (units, buildings, icons): `h` × `u16` row offsets (relative to `offset`), followed by the rows. A row is a list of codes until `w` pixels are done:
  - `0x80 | n`: skip `n` transparent pixels
  - `0x40 | n`: repeat the next byte `n` times
  - `n`: copy the next `n` bytes
- **Raw** (buttons of `REZDAT.WAR`, resource icons): `w × h` bytes, index 255 is transparent.

### Unit sprites

The frames are ordered in rows of five directions: north, north-east, east, south-east, south. The other three directions are mirrored horizontally. The animation scripts select the row.

Workers have separate sprites while they carry goods.

## Fonts

| Offset | Type | Meaning |
|--------|------|---------|
| 0 | char × 4 | `FONT` |
| 4 | u8 | first character |
| 5 | u8 | last character |
| 6 | u8 | maximum width |
| 7 | u8 | maximum height |
| 8 | u32 × characters | offset of each glyph, 0 = missing |

A glyph is `u8 width`, `u8 height`, `u8 x_offset`, `u8 y_offset`, followed by run length codes. In every byte the upper five bits are the number of transparent pixels to skip, the lower three bits are the color of the next pixel. The pixels run row by row through `width × height`.

The next character starts `width + x_offset + 1` pixels to the right.

The colors 1 to 5 are not palette indices. These values were measured in a recording of the original menu:

| Code | Yellow text | White text |
|------|-------------|------------|
| 1 | 244, 224, 32 | 252, 252, 252 |
| 2 | 208, 192, 28 | 252, 252, 252 |
| 3 | 168, 140, 16 | 156, 156, 156 |
| 4 | 96, 48, 0 | 108, 108, 108 |
| 5 (shadow) | 0, 0, 0 | 0, 0, 0 |

The white text of the briefing screen uses greys instead: 231, 198, 166, 138 and 0. Inside of the game humans read white text with yellow hotkeys, orcs yellow text with white hotkeys.

A space is *maximum width / 2 + 1* pixels wide in the large (9) and the small font (7).

## Tilesets

A tileset consists of four consecutive entries of `MAINDAT.WAR`. The winter tileset starts at 18, the only one in the shareware version.

| Entry | Content |
|-------|---------|
| base | palette |
| base + 1 | megatiles (32×32 pixels): 16 × `u16` per megatile |
| base + 2 | minitiles (8×8 pixels): 64 bytes per minitile |
| base + 3 | tile groups: 42 bytes per group: 16 × `u16` megatile numbers, 4 × `u16` terrain of the four quarters, `u16` flags |

A megatile is made of 4×4 minitiles. Each `u16` is `number << 2 | flip_x << 1 | flip_y`.

A tile value of a map selects group `value >> 4` and variation `value & 15`.

The flags of a group are the same as those of the `SQM ` chunk of the maps (compared in all 60 maps):

| Flags | Terrain |
|-------|---------|
| `0x0001` | land |
| `0x0011` | sand: units can walk there, but it carries no buildings |
| `0x0002` | corner of the coast |
| `0x0082` | coast |
| `0x0040` | water |
| `0x0081` | forest, rocks |
| `0x008D`, `0x0089` | wall of the humans, wall of the orcs |

The engine reads the sand from them. In the original maps no building stands on sand; shipyards, refineries and
foundries only cover coast and water.

### Forest and rocks

The groups `0x07` and `0x70` to `0x7D` hold the trees, `0x08` and `0x40` to `0x4D` the rocks. The megatiles of both have consecutive numbers (trees 102 to 136 for winter).

When a tree is chopped or blown up, the surrounding forest changes, and rocks do the same. The sixth entry of a tileset (7 forest, 15 wasteland, 23 winter) describes how for trees, the seventh one (8, 16, 24) for rocks:

- `u16 columns` (10), `u16 rows`, then `rows × columns` × `u16`
- the row is the forest megatile, counted from 1
- the columns 1 to 9 are the position of this megatile in a 3×3 area around the chopped tree, row by row (5 is the tree itself); column 0 repeats the row number (except in the row of the stump)
- in an entry, the lower 12 bits are the new forest megatile (counted from 1, 0 = no change); the flag `0x1000` means the tile is no forest anymore
- forest megatile 25 is the stump

## Maps (PUD)

The maps are entries of `MAINDAT.WAR`, for example 192 (first human mission) and 193 (first orc mission). A map is a list of chunks: `char name[4]`, `u32 size`, `size` bytes.

| Chunk | Content |
|-------|---------|
| `DIM ` | `u16 width`, `u16 height` |
| `ERA ` | `u16` tileset |
| `MTXM` | `u16` tile value per map position |
| `UNIT` | 8 bytes per unit: `u16 x`, `u16 y`, `u8 type`, `u8 owner`, `u16 value` (gold mine: value × 2500 gold) |
| `OWNR` | `u8` per player: 4 = computer, 5 = person |
| `SIDE` | `u8` per player: bit 0 = 0 human, 1 orc |
| `AIPL` | `u8` per player: number of the computer script |
| `SGLD`, `SLBR`, `SOIL` | `u16` per player: gold, lumber and oil at the start |
| `UDTA` | unit data |
| `UGRD` | upgrade data |
| `SQM ` | `u16` flags per map position, see "Tilesets" |

Owner 15 is neutral.

### Unit types

| Type | Unit | Type | Unit |
|------|------|------|------|
| 0 | footman | 58 | farm |
| 1 | grunt | 59 | pig farm |
| 2 | peasant | 60, 61 | barracks (human, orc) |
| 3 | peon | 74 | town hall |
| 8 | elven archer | 75 | great hall |
| 9 | troll axethrower | 76, 77 | lumber mill (human, orc) |
| | | 92 | gold mine |

Types from 58 on are buildings.

## Unit data

Entry 0 of `MAINDAT.WAR` (5694 bytes) holds the default statistics. The `UDTA` chunk of a map is a `u16` flag followed by the same layout; it replaces the defaults if the flag is 0.

The data is organized as one table per property, indexed by the unit type:

| Offset | Type per unit | Property |
|--------|---------------|----------|
| 0 | u16 | number of the building site in the table of the pictures, see below |
| 220 | u16 × 127, 4 rows | pictures, see below |
| 1236 | u32 | sight range |
| 1676 | u16 | hit points |
| 2006 | u8 | build time |
| 2116 | u8 | gold cost / 10 |
| 2226 | u8 | lumber cost / 10 |
| 2446 | u16 × 2 | size in tiles |
| 3326 | u8 | attack range |
| 3436 | u8 | reaction range, computer |
| 3546 | u8 | reaction range, person |
| 3656 | u8 | armor |
| 3876 | u8 | importance as a target, see "Fights" |
| 3986 | u8 | basic damage |
| 4096 | u8 | piercing damage |
| 4206 | u8 | weapon upgrades count for the unit |
| 4316 | u8 | armor upgrades count for the unit |
| 4646 | u8 | ticks between two losses of units which do not live forever |
| 4426 | u8 | missile, see "Missiles", `0x1D` for none |
| 4536 | u8 | 0 land, 1 air, 2 sea |
| 4756 | u8 | importance of a building for the repairs of a computer |
| 4866 | u8 | action of the right mouse button, only for the 58 units: 1 attack, 2 move, 3 harvest, 4 haul oil, 5 demolish, 6 sail |
| 4924 | u16 | points for the player who destroys it |
| 5144 | u8 | what it can attack: 1 land, 2 sea, 4 air |
| 5254 | u32 | flags: bit 0 land, 1 flying, 3 ship, 5 building, 6 submerged, 7 finds submerged ships, 8 worker, 10 transport, 11 platform, 12 hall, 14 attacks the ground, 16 building at the coast, 15 undead, 17 magician, 19 can attack, 27 can be healed |

### Pictures of the units

The table at 220 has four rows with 127 values each: pictures which are the same everywhere, then those of the forest, the
winter and the wasteland. `0xFFFF` is no picture. The lower 15 bits are the entry of `MAINDAT.WAR` plus 1000, bit 15 marks a
picture which several types share. The engine uses the table of the full version for everything. Its numbers are:

| Number | Picture |
|--------|---------|
| 0 - 104 | the unit types |
| 105 | corpses |
| 106 - 109 | ruins of buildings with 1×1 to 4×4 tiles: 188 and 121 (forest), 189 and 163 (winter), 190 and 191 (wasteland) |
| 110 - 115 | workers with lumber (humans, orcs) and gold, loaded tankers |
| 116 - 126 | building sites: on land, harbor, oil platform, refinery and foundry (humans, orcs), wall |

The building site of a type is 110 plus the value at the offset 0. It shows its frames 0 and 1 during the first two quarters
of the construction, the third and fourth one show frame 1 of the building itself.

A building which is destroyed or cancelled and an exhausted gold mine become a ruin of their size. Its script is number 4 of the
type in the animation scripts, or 5 for platforms and buildings at the coast: two frames with 200 ticks each. Frames 0 and 1
are the ground on land, 2 and 3 the debris in the water. Units walk over it.

Whoever cancels a construction gets back three quarters of the gold and the lumber, but no oil. Training, research and the
extension of a building return everything.

## Upgrade data

Entry 1 of `MAINDAT.WAR` (780 bytes) holds the default upgrades. The `UGRD` chunk of a map is a `u16` flag followed by the
same layout; it replaces the defaults if the flag is 0. There are 52 upgrades:

| Offset | Type per upgrade | Property |
|--------|------------------|----------|
| 0 | u8 | time, in the unit of the build times |
| 52 | u16 | gold |
| 156 | u16 | lumber |
| 260 | u16 | oil |
| 364 | u16 | icon |
| 572 | u32 | bit of the upgrade in the `ALOW` section |

| Upgrade | Meaning |
|---------|---------|
| 0-1, 2-3 | swords, axes |
| 4-5, 6-7 | arrows, throwing axes |
| 8-9, 10-11 | shields of humans, orcs |
| 12-13, 14-15 | ship cannons of humans, orcs |
| 16-17, 18-19 | ship armor of humans, orcs |
| 20-21, 22-23 | catapult, ballista |
| 24-27 | rangers, longbow, scouting, marksmanship |
| 28-31 | berserkers, light axes, scouting, regeneration |
| 32, 33 | ogre-mages, paladins |
| 34 on | spells |

The buttons of the units show the icon of the current weapon and shield. It is the icon of the first step before the
upgrade and moves on with each step.

## Animation scripts

Entry 229 of `MAINDAT.WAR`. It starts with a table of `u16` offsets, one per unit type. Each points to a table of seven `u16` offsets, one per animation:

| Index | Animation |
|-------|-----------|
| 0 | default |
| 1 | dying |
| 2 | standing |
| 3 | moving |
| 4 | attacking |
| 5, 6 | empty |

All offsets are relative to the start of the entry. The scripts are byte code:

| Code | Operands | Meaning |
|------|----------|---------|
| `00` | | ready: the animation may be changed here |
| `01`, `07`, `09`, `0C` | u8 ticks | wait |
| `02` | 2 bytes | unknown, skipped |
| `03` | u16 offset | jump |
| `04` | u8 row | show a frame row |
| `05` | u8 pixels | move |
| `06` | u8 pixels, u8 row | move and show a frame row |
| `0D` | u8 pixels | move (ships) |
| `0A` | | sound |
| `0B` | | the attack hits |

One tile is 32 pixels. The dying script ends with a jump to the empty script, then the unit is removed.

## Computer player scripts

Entry 228 of `MAINDAT.WAR`. It starts with a table of `u16` offsets, indexed by the script number of the `AIPL` chunk. Each entry starts with:

- `u16` offset of the build list
- `u16` offset of the list with the pace of the buildings
- the script itself

| Code | Operands | Meaning |
|------|----------|---------|
| `00` | u8 variable, u8 value | set a variable |
| `01` | u16 offset | jump |
| `02` | u32 ticks | wait |
| `03` | u8 condition | wait until the condition is true |

| Condition | True if |
|-----------|---------|
| 0 | there is a shipyard |
| 1 | there is a keep or stronghold |
| 2 | there is a castle or fortress |
| 3 | the wanted number of workers is reached |
| 4 | the wanted number of land soldiers is reached |
| 5 | the wanted number of ships is reached |
| 6 | the wanted number of flying units is reached |
| 7 | the enemy still has workers |

| Variable | Meaning |
|----------|---------|
| `0x09`, `0x0A`, `0x0B` | attack with the land units, ships, flying units |
| `0x0D`, `0x0E` | land soldiers: size and number of the waves, the wanted number is the product |
| `0x0F`, `0x10` | ships: the same, `0x0F` is also the number of the escorts of a transport |
| `0x11`, `0x12` | flying units: the same |
| `0x13` | wanted workers |
| `0x14` | wanted footmen / grunts |
| `0x15` | wanted archers / axethrowers |
| `0x16` | wanted ballistas / catapults |
| `0x17` | wanted knights / ogres |
| `0x18` - `0x1C` | wanted tankers, destroyers, transports, battleships, submarines |
| `0x1D`, `0x1E`, `0x20` | wanted mages, flying machines, gryphons / dragons *(the last one assumed)* |
| `0x22` | number of build list entries wanted |

The build list is one byte per entry, ended by `0xFF`. Values below 128 are unit types (the script uses the even human type, the orc type is the next one), values from 128 on are research. Their meaning
is stored in tables of `WAR2.EXE` (`0x81348` to `0x81490`, one for each kind of house):

| Values | Humans / orcs |
|---|---|
| 128, 129 | arrows / axes |
| 130, 131, 132, 133 | rangers / berserkers, marksmanship / regeneration, longbow / light axes, scouting |
| 134, 135 - 136, 137 - 138, 139 | weapons, shields, catapults |
| 140, 141 - 142, 143 | ship cannons, ship armor |
| 144, 145, 146 | paladins / ogre-magi, healing / bloodlust, exorcism / runes |
| 147, 148, 149 | flame shield / raise dead, slow / haste, invisibility / whirlwind |
| 150, 151 | polymorph / unholy armor, blizzard / death and decay |
| 152, 153 | keep, castle |

The pace list has a `u16` for each of the 35 building types from the farm (58) on. An idle building counts once every four ticks
and starts to train or to research when it reaches the number. `0xFFFF` means never.

The executable gives the units a plan which is checked once every 50 ticks:

| Plan | Behaviour |
|------|-----------|
| guard | New soldiers stand at the edge of the base in the direction of the closest enemy. They go back after a fight and also if the enemies in their region of 8x8 tiles are more than 2.5 times stronger. |
| attack | Go to the goal and fight on the way, then attack the closest enemies. A soldier whose goal is on other land waits for a transport. |
| wander | Flying units, and attackers who find no enemy anymore, go to random places. |
| patrol | Ships go back and forth between their place and the closest oil platform or patch. |
| transport | Fetch up to six soldiers with the same goal and land them. Ships and flying units come along. |

An attack goes against the human player with the most units. Soldiers get the region of this player which is the farthest from
the hall, ships the oil platforms, then the shipyards, and flying units the hall. Everybody attacks when a computer has lost a
building and less than three, without the platforms, are left.

Scenarios of your own use the scripts 0 (land), 25 (sea) and 26 (air) of the `AIPL` chunk.

## Texts

The entries of `STRDAT.WAR` are string tables: `u16 count`, `count` × `u16` offset, then the strings, each ending with a zero byte.

In button texts the first byte is the hotkey. The bytes `0x04` and `0x01` start and end the highlighted letter.

## Screen layouts

The layouts in `REZDAT.WAR` are records of 72 bytes. Record 0 describes the screen, the following ones the buttons:

| Offset in record | Type | Meaning |
|------------------|------|---------|
| 4 | i16 | x |
| 6 | i16 | y |
| 12 | i16 | width |
| 14 | i16 | height |

The other fields are not used.

In the German full version the texts of the layouts 42 to 75 are in the table of `STRDAT.WAR` whose number is smaller
by 37, for example table 26 for layout 63 (save). Entry 0 is the name of the window, the others follow the records. The
texts of the questions and errors of the save windows are the entries 21 to 25 of table 40.

## Videos

The videos are standard Smacker files (`SMK2`) with 12 frames per second and mono sound of 8 bits and 22050 Hz. `WAR2.EXE` switches to a
screen of 320x200 pixels for them, which fills a monitor of 4:3, so the pixels are higher than wide. The intro starts in line 0, all others
in line 30. The table at 0x30D80 gives their numbers, two for each video: the second one is for faster CD drives.

| Video | Used for | Entry in `MUDDAT.CUD` |
|-------|----------|-----------------------|
| 0 | logo | `MAINDAT.WAR` 430 |
| 1 | intro | 5, 6 |
| 2, 3 | second act (mission 5) of the humans, orcs | 11, 0 |
| 4, 5 | third act (mission 8) | 14, 12 |
| 6, 7 | fourth act (mission 12) | 10, 2 |
| 8, 9 | ending, before the last words | 3, 4 and 8, 9 |

The video follows the screen of the act and comes before the briefing. Neither an act nor its video is shown twice in a row, for
example after a defeat. The intro follows the logo only at the first start (`intro` in `WAR2.INI`), the button of the main menu plays it again
without the logo.

## Timing

The game runs with 30 ticks per second. These values are not stored in the data files; they were taken from `WAR2.EXE`:

| Action | Ticks |
|--------|-------|
| construction of a building | 12 × (build time + 1) |
| training of a unit | 10 × build time |
| chopping one load of wood | 1250 (50 strokes × 25) |
| inside of a gold mine | 150 |
| inside of the building which takes the goods | 150 (lumber with a lumber mill: 125, gold with a keep: 110, with a castle: 120) |

## Entries used by the engine

### `MAINDAT.WAR`

| Entry | Content |
|-------|---------|
| 0 | unit data |
| 1 | upgrade data |
| 18–21 | winter tileset |
| 23, 24 | tables of the trees and rocks (winter) |
| 45–48 | footman, grunt, peasant, peon |
| 53, 54 | elven archer, troll axethrower |
| 122, 123 | peasant, peon with lumber |
| 124, 125 | peasant, peon with gold |
| 134–137, 142–145 | farm, pig farm, barracks, town hall, great hall, lumber mill |
| 162 | gold mine |
| 187 | resource icons |
| 192, 193 | first human and orc mission |
| 213 | construction site |
| 228 | computer player scripts |
| 229 | animation scripts |
| 232–234 | fonts: large, small, tiny |
| 238–249 | frame of the game screen, human and orc in turns |
| 250, 251 | title picture and palette |
| 252, 253 | cursor: human, orc |
| 256 - 261 | cursor: target, human and orc in turns: yellow, red, green |
| 262 | cursor: magnifying glass |
| 265 | cursor: arrow of the briefing screen |
| 303 | green cross at the place of an order (sprite with 4 frames) |
| 322 - 372 | music as XMIDI, three versions of 17 songs each |
| 308 | unit icons |
| 319, 321 | briefing book of the orcs: palette, picture |
| 373 | logo video |

### `REZDAT.WAR`

| Entry | Content |
|-------|---------|
| 0, 1 | buttons: human (blue, stone), orc (red) |
| 3, 4 | game dialogs: human, orc |
| 13, 14 | menu background and palette |
| 19, 20 | briefing book of the humans: palette, picture |
| 33, 34 | layouts: main menu, campaign menu |
| 38, 40, 45 | layouts: game menu, end scenario menu, question before leaving (positions relative to the dialog) |
| 76, 77 | layouts: briefing of the humans, of the orcs (not read by the engine, its positions follow them) |
| 85 | layout: main menu of the shareware version |

### `STRDAT.WAR`

| Entry | Content |
|-------|---------|
| 1 | unit names |
| 4, 101 | main menu (full, shareware) |
| 6 | campaign menu |
| 7 | game menu |
| 9 | end scenario menu |
| 14, 15, 18, 19 | questions: exit, restart, surrender, quit to menu |
| 55 | mission titles and objectives |
| 66, 94 | briefings (full, shareware) |

### `MUDDAT.CUD`

| Entry | Content |
|-------|---------|
| 0, 2 to 6, 8 to 12, 14 | videos, see [Videos](#videos). 3 and 4, 5 and 6, 8 and 9 have the same content, the second one with more data |
| 1, 13 | layouts for the window of own scenarios |
| 7 | layout with four buttons, not used *(assumed)* |

## Music

The songs are XMIDI files (`FORM XDIR` followed by `CAT XMID`) in `MAINDAT.WAR`. There are three versions of
17 songs, song *n* of version *v* is entry `322 + v × 17 + n`. The shareware has 11 of the songs. The chunk `TIMB`
lists the instruments as pairs of patch and bank, `EVNT` holds the events: a byte below `0x80` is a delay in ticks
of 1/120 second, note on events are followed by the length of the note as a variable length number. Controller 116
starts a loop and controller 117 ends it.

| Song | Used for | Source of the assignment |
|------|----------|--------------------------|
| 0, 1 | battle of the humans | 0 compared with the sound of a video |
| 4, 5 | battle of the orcs | 4 compared with the sound of a video |
| 8, 9 | statistics after a defeat, humans and orcs | `WAR2.EXE` |
| 10, 11 | statistics after a victory, humans and orcs | `WAR2.EXE` |
| 3, 7 | last words of the campaign, humans and orcs | `WAR2.EXE` |
| 15 | briefing of the humans | compared with the sound of a video |
| 16 | briefing of the orcs, menus | compared with the sound of a video |
| 2 | credits | `WAR2.EXE` |
| 14 | last video, the engine uses it for the cheat `disco` | `WAR2.EXE` |

The instruments are not part of the archives but of the sound driver `DRIVERS/WARCRAFT.AD` (the same as
`WARCRAFT.OPL`): an index of `u8 patch`, `u8 bank`, `u32 offset` which ends with `0xff`, and at each offset
`u16 length`, `i8 transpose` and 11 registers of the OPL chip. Bank 127 holds the drums of channel 9, there
`transpose` is the note which is played. The engine has a copy of this file built in, so the drivers are not needed.

## Full version

Analyzed with the German version 1.0. The archives start with `0x19` and have more entries, the formats are the same.

| What | Shareware | Full version |
|------|-----------|--------------|
| `MAINDAT.WAR` below 188 | | same numbers |
| fonts, AI, scripts, cursors, panel, title, effects | *n* | *n* + 49 |
| music, logo video | 322, 373 | 379, 430 |
| icons (forest, winter, wasteland) | 308 | 356, 357, 358 |
| campaign maps, human and orc in turns | 192, 193 | 192 … 219 |
| layouts: main menu, campaign | 33, 34 | 41, 43 |
| layouts: game menu, end menu, question | 38, 40, 45 | 44, 46, 51 |
| layouts: help, options, sound, preferences, speed, tips | | 45, 47, 48, 49, 50, 77 |
| layouts: victory, defeat | | 57, 58 |
| layouts of the statistics for up to 2, 4, 6 and 8 players | | 59 … 62 |
| pictures of the statistics (`MAINDAT.WAR`): victory of humans and orcs, defeat of both | | 359 … 362, palettes 363 … 366 |
| last words of the campaign, humans and orcs (`REZDAT.WAR`) | | 29, 30, palettes 31 and 32, layout 90, text table 92 |
| layouts: save, load, load from the menu, question with two answers | | 63, 64, 65, 68 |
| book of the humans and its palette (`REZDAT.WAR`) | 20, 19 | 28, 27 |
| book of the orcs and its palette (`MAINDAT.WAR`) | 321, 319 | 370, 368 |
| maps of the acts, human and orc in turns (`REZDAT.WAR`) | | 19 … 26, palettes 17 and 18 |
| mission names and objectives (`STRDAT.WAR`) | 55 | 53: 0 … 27 objectives, 35 … 62 names |
| briefings, names of the acts (`STRDAT.WAR`) | 66 | 64 … 91, 61 |

Buildings have an own sprite for every tileset: those of the forest are 42 entries below the winter ones (gold mine
43), the wasteland replaces farms (173, 174), lumber mills (175, 176) and the gold mine (179).

The widgets (`REZDAT.WAR` 0 and 1) hold radio buttons at 19 and 21, check boxes at 24 and 26, the arrows of a
slider at 35 and 38, its knob at 40 and its track at 44.

### Sounds

`SFXDAT.SUD` is an archive like the others. Entry 0 has the size of every sound, entry 1 the name of every sound
(pairs of a category and a name, both zero terminated), and entry *n* + 2 is the sound *n* as a WAV file (8 bit,
11025 Hz, mono). `MAINDAT.WAR` 432 is the click of a button, 433 and 434 (22050 Hz) are the sounds of an act for humans and orcs
(433 found in a video, 434 *(assumed)*), 435 is a counting number of the statistics and 436 a new column of them.

Which sound belongs to what is told by `WAR2.EXE` and fits to the names (entries of the archive, humans / orcs):

| Unit | selected | annoyed | order | ready |
|------|----------|---------|-------|-------|
| all others | 5-15 / 6-16, every second | 17-29 / 18-30 | 32-38 / 33-39 | 43 / 44 |
| peasant (the peon only has 115 when it is ready) | 271-274 | 264-270 | 275-278 | 263 |
| archer, axethrower | 140-143, 247-249 | 136-138, 243-245 | 144-147, 250-252 | 139, 246 |
| knight, ogre | 175-178, 201-204 | 171-173, 195-199 | 179-182, 205-207 | 174, 200 |
| paladin, ogre-mage | 187-190, 212-215 | 183-185, 208-210 | 191-194, 216-218 | 186, 211 |
| mage, death knight | 257-259, 120-121 | 253-255, 116-118 | 260-262, 122-124 | 256, 119 |
| dwarves, sappers | 129-130, 159-162 | 125-127, 155-157 | 131-135, 163-166 | 128, 158 |
| ballista, catapult | click | click | 292 | 43, 44 |
| flying machine, zeppelin | click | 148-152, 167-168 | 154, 170 | 153, 169 |
| gryphon rider, dragon | 283, 280 | the same | 284-285, 281-282 | 283, 279 |
| ships | 227-231 / 228-232 | 219-223 / 220-224, turtles 239-242 | 233-237 / 234-238, tankers 78 | 225 / 226 |

The first three clicks select, the following ones play the angry lines in turn, then the unit is calm again. Buildings: farm 74 / 75,
church and altar 70 / 71, stables and ogre mound 72 / 73, inventor and alchemist 90 / 91, aviary and roost 87 / 88, mage tower and temple
92 / 93, smith 69, mine 76, shipyard 80, oil platform 82, refinery 83, lumber mill 84, foundry 89, building site 4, all others the click.
A building with less than half of its hit points plays 86. A transport which reaches the coast plays 85.
Animals have a normal and an angry sound: sheep 286, seal 288, pig 290 and the entry behind each of them. The tenth click kills
the animal with an explosion (31), but not in a match.

The narrator of the briefings is in `SNDDAT.WAR` of the CD (22050 Hz, 8 bit): entry 0, 47 and 48 are dialogs, 2 and 3
are the last words of the campaign of the humans and of the orcs, 4-45 are the briefings, first those of the human campaign, then those of the
orcs, long texts are split into two entries. The assignments follow from the lengths of the recordings; entry 4 was found in a
video and samples of both campaigns have been checked by ear.

### Text of the commands

The names of the commands in `STRDAT.WAR` 1 start with the hotkey and a byte for the kind of button; for some
commands this byte is zero, so the label follows the end of the string which the offset table points to.

## Sight

A unit reveals the tiles around one tile in its middle (position + size / 2) with `|dx|, |dy| ≤ sight` and
`dx² + dy² ≤ (sight + 1)²`. The minimap only shows tiles whose neighbours are all explored.

## Fire

Finished buildings below 3/4 of their hit points burn with missile type `13` (sprite 343), below the half with `14` (344). The place in the
middle of the building and the speed of 4 ticks per picture are *(assumed)*.

## Walls

Walls are tiles: `0x08xy` and `0x09xy` are walls of the humans and orcs, `x` depends on the neighbouring walls
(0 … 13) and selects the tile group `0x80 + x` or `0x90 + x`. The groups `0x09`, `0x0A` hold a single block and
`0x0B`, `0x0C` a wall which is surrounded by walls. Every group contains the intact, the damaged and the destroyed
wall, separated by empty entries.

The hit points and the armor of the unit types 103 and 104 only count while a worker builds the wall. `WAR2.EXE` counts cracks
for each tile afterwards: every hit adds a quarter of its damage, at least 1. With 20 of them the wall looks damaged and the
count starts again, with another 20 it falls. So a wall stands about 160 points of damage.

## Fights

Rules from `WAR2.EXE`:

- Damage of a unit is (basic damage - armor, at least 0) + piercing damage, bloodlust doubles it. Then between half and all of it is taken.
- Upgrades of swords, axes of grunts, catapults and ship cannons are added to the basic damage, so armor stops them. Those of arrows and
  throwing axes are piercing. Elven rangers with marksmanship ignore the armor completely, although the panel shows +3.
- A unit looks for the target with the most points: `0x20000` for what can fight and is in reach, `0x30000` if that flies or is submerged,
  `0x10000` for what can fight farther away, nothing for the rest. The importance of the unit data is added and a quarter of
  the square of the distance subtracted. A new target replaces the old one only if it has more points.
- Units which fight on their own and all units of computers look again while they fight. An attack which a player has ordered goes on.
- Guard towers shoot every 60 ticks, cannon towers every 150.

## Reactions to an attack

A unit remembers who has hit it, unless both are on the same side or it belongs to a human player and the attacker is a building.

- **Help**: idle or patrolling soldiers of the same owner around the victim, which can also be a building, attack too. This
  reaches 2 tiles for humans, 4 if the victim is a ship and 13 for computers. Units of a computer which are on their way to an
  attack only help within 4 tiles. Workers, tankers, sappers, mages and towers do not come.
- **Flight**: workers, tankers, sappers, mages and everybody who cannot hit the attacker run away: four tiles (flyers eight) in
  the direction in which the attacker looks, and a random part of -2 to 5 tiles in both axes. The units of humans only do this if they
  are idle, patrol, repair or chop wood, those of the computers only if they are idle.
- Workers fight back when another worker hits them.
- Idle mages only attack those who are not dangerous on their own.

## Workers and towns of the computers

A worker without a job, and after each delivery, chooses the first of these which is possible:

1. A farm, if not more than 3 food are left. Farms which are being built already count.
2. The next entry of the build list. Several workers build at the same time, but not two buildings of the same type.
3. Repairs, see [Patrol, stand ground and repair](#patrol-stand-ground-and-repair).
4. Lumber if fewer workers than wanted care for it, otherwise gold. With *w* workers the wanted number is

| Condition, the first one counts | Lumberjacks |
|---------------------------------|-------------|
| gold < 500 and w < 5 | 0 |
| lumber >= 2000 | 0 |
| gold < 1000 and lumber >= 500 | 0 |
| lumber < 500 and gold >= 1000 | (3w + 3) / 4 |
| otherwise | w / 2 |

The best gold mine has the smallest sum of its distance to the hall and half its distance to the worker. Computers look for
trees within three quarters of the width of the map, other workers within 15 tiles around the last tree. Only one worker
fits at a tree.

Buildings are placed on a grid around the closest hall which leaves ways between them: 2 tiles for farms, 6 for the others, 1
for halls (around a gold mine), shipyards, foundries and refineries. The engine also keeps farms apart from each other, checks
the workers once per second and keeps the resources for builders who are on their way.

Barracks and shipyards go through a list and train the first unit which fits, even if they have to wait for the resources:

- Barracks: the first footman, knight and archer; with a chance of 1/4 an archer, 1/8 a catapult; then knights, footmen, the first
  catapult, archers, catapults.
- Shipyard: the first tanker, destroyer and transport; with a chance of 1/4 a destroyer, 1/8 each a battleship, submarine and transport; then
  tankers, destroyers, battleships, transports, submarines.

Some houses wait as long as the player wants a kind of soldier but has not got a single one:

| House | Waits for |
|---|---|
| lumber mill, foundry, church | the first archer, destroyer, knight |
| smith | the first knight or footman, if both are missing |
| mage tower, aviary, inventor | the same, if there are barracks; the tower also trains the first mage before it does research |

Idle tankers go to the own platform with oil which has the smallest sum of its distance to the harbor and half its distance to the
tanker. Only if there is none, they build one on the patch closest to the harbor.

Units of the computers attack walls which stop them. The engine looks for the way with the fewest walls once a soldier cannot get
any closer to its goal, workers and sappers do not do this.

Catapults and battleships also give up a fight, once in range, if friends are next to the target: one for the humans, three for
the computers. Orders of the player are not affected.

## Missiles

`MAINDAT.WAR` 339 (arrow, five directions) and 340 (axe, three phases of five directions) in the full version,
*(assumed)* 290 and 291 in the shareware version.

The rules have been read from `WAR2.EXE`. The missile *n* of the unit data has the sprite 324 + *n*:

| Missile | Used by | Pixels per tick | Shortest way |
| --- | --- | --- | --- |
| `07` | battleship, juggernaught | 12 | 2 tiles |
| `0D`, `0E` | catapult, ballista | 8 | 3 tiles |
| `18` | destroyer, cannon tower | 16 | 2 tiles |
| `01`, `02` | gryphon rider, dragon | 12, near the target 6 | |

- The first three kinds fly to a point up to 4 pixels away from the target and do not turn. They fly at least the shortest
  way, so what stands too close is not hit.
- At the end they hurt all units near to that point but the one which has fired, those of its owner too. The longer side
  of the distance to the middle of a unit counts: up to 22 pixels the whole damage, up to 42 pixels a quarter of it. Armor
  is subtracted, then between half and all of the rest is taken. A wall on the tile gets the whole damage, the four next to it a quarter.
- Only missile `18` hurts flying units, and only if it was aimed at one.
- Hammers and the breath of dragons fly on behind the target and explode three times. Their damage is
  calculated for the target, the armor of the others does not count.
- The other missiles hit a single unit.
- Explosions: `15` for catapults (6 pictures of 2 ticks), `1A` for cannons and `19` for the smoke of their shot
  (4 pictures of 3 ticks), `17` for all others (16 pictures of 3 ticks).

"Attack ground" belongs to the units with bit 14 of the flags. It goes on until there is another order. These units do not start a
fight on their own if friends stand next to the target: none for a human player, up to two for a computer.

## Submarines

Units with bit 6 of the flags are only seen by their owner and by players who have a unit with bit 7 at most 6 tiles away
(submarine, turtle, flying machine, zeppelin and the towers). An attack does not give them away. They only hit ships, platforms and
buildings at the coast. A computer whose unit is hit by one sends its closest flying unit or submarine there.

## Heroes, runestone and walls

The heroes share sprites with other units, only their icons differ. Magicians among them use the spells of their kind.

| Type | Hero | Looks like | Icon |
| --- | --- | --- | --- |
| 49 | Cho'gall | ogre, knows all spells of the ogre-magi | 36 |
| 50 | Lothar | knight | 32 |
| 51 | Gul'dan | death knight | 33 |
| 52 | Uther Lightbringer | paladin | 34 |
| 53 | Zuljin | axethrower | 35 |

- 16 and 17 are workers which only move, stop and fight. No map contains them, see "Goals of the missions".
- Walls (103, 104) are units while a worker builds them, then they become a part of the map. The button exists only in
  multiplayer matches and needs bit 31 of the `ALOW` section.
- 20 to 25, 34 to 37, 44, 46 to 48 and 54 have no name and are not used by any map.

## Minimap

Every point shows one pixel of the terrain: the one at 7, 6 of its part of the tile (compared with a video of a
32×32 map).

## Open questions

- the content of the `SNDDAT.WAR` of the shareware
- the shapes of the fog of war: no data entry has been found, the engine builds them from arcs measured in the original
- opcode `02` of the animation scripts
- the second list and some variables of the computer player scripts
- the other fields of the screen layouts

## Water, animals and building sites

Observed in a video of the original:

- The water moves by rotating ranges of the palette of the tileset: 38-47 and 240-244 one step every 200 ms, the
  colour of an entry moves to the next one. 48-56 must not be rotated, the rocks use them.
- Ships which lie still are drawn one pixel higher every second interval of about 1.7 s.
- Frame 2 of an oil platform is shown while a tanker is inside of it, frame 1 of a gold mine while a worker is (`WAR2.EXE`).
- A hall or tower which is upgraded is drawn with frame 1 of the next building, the half finished one (`WAR2.EXE`).
- Idle units on land without catapults get a random byte about every 5 ticks: 0 turns them one step to the left, 1 to 3 to the right (`WAR2.EXE`).
- Unit 57 is the animal of the tileset: sprite 64 sheep (forest), 66 seal (winter), 65 pig (wasteland), icon 115.

## Units of the later missions

The sprites of the units are listed in the unit data, see "Pictures of the units". Missiles around the arrow (339): 324
lightning, 325 hammer, 326 dragon breath, 328 flame of daemons, 334 death knight, 338 bolt, 341 torpedo, 350 rock of a
catapult, 353 the shadow of flying units. These assignments of the missiles were made by looking at the pictures *(assumed)*.

## Goals of the missions

The goals are part of `WAR2.EXE`, a table has one of them for each map of the campaign:

| Mission | Humans | Orcs |
| --- | --- | --- |
| 1 | four farms and a barracks | the same |
| 2 | a rescued unit in the circle of power | the hero in the circle |
| 3 | four oil platforms | the same |
| 4, 5 | destroy everybody | destroy everybody |
| 6 | destroy everybody | the hero in the circle |
| 7 | no other player has a refinery | destroy everybody |
| 8 | destroy everybody and own a castle | own the runestone, nobody else has a castle |
| 9 | the hero in the circle | a shipyard and a fortress on the land of the circle |
| 10 | four rescued units in the circle | destroy everybody |
| 11 | rescue somebody, then destroy everybody | destroy everybody |
| 12 | no other player has transports, platforms or shipyards | destroy everybody |
| 13, 14 | destroy everybody; destroy the portal | destroy everybody |

- "Destroy everybody" means the players 0 to 7 without buildings and units. Tankers, transports, flying machines and
  zeppelins may be left. Units which have not been rescued count too.
- The mission is lost without units, if nothing is being built or trained and there is neither 400 gold nor a building
  which trains units. It is also lost if not enough units for the circle are left, or if the runestone is destroyed.
- `REGM` has a `u16` for every tile with the number of its piece of land. The ninth mission of the orcs compares it with the circle.
- Owners in `OWNR`: 6 waits to be rescued and is left alone by everybody, 7 also waits but fights against the computers.
  A unit joins the player when one of his units stands next to it. A town hall brings all units of its owner along.
- Humans 8: the peasants of player 4 become type 16 and are enemies of everybody, also of the peasants of player 2.
- Humans 10: the peasants of player 4 become type 16 too, but can be rescued.
- Humans 13: Lothar cannot be rescued. He is killed by the orcs around him, before that the mission cannot be won.
- The sounds 94 and 95 belong to a rescue, 96 and 97 to the arrival in the circle *(assumed by their names)*.

## What a mission allows

A map may restrict building and training with an `ALOW` section: six arrays of 16 numbers of 32 bits, one number per
player (units, spells at the start, allowed spells, spells in research, allowed upgrades, upgrades in research). The
maps of the campaign have none. `WAR2.EXE` (full version) holds tables with 28 entries instead, one per campaign map,
in the second object of its linear executable: units at address `0x820e0`, upgrades at `0x82150`, spells at `0x821c0`.
The names of the unit bits follow the descriptions of the PUD format *(assumed)*, the table of the units is part of `war2.c`.

## Buttons and tech tree

The buttons of all units are a table in the second object of `WAR2.EXE` (full version). `0x87144` has 6 bytes per unit
type: `u16` number of buttons, `u32` address of the first one. A button has 18 bytes:

| Offset | Type | Content |
|--------|------|---------|
| 0 | u16 | place, 0 to 8 |
| 2 | u16 | icon |
| 4 | u32 | function which decides if the button is shown |
| 8 | u32 | function of the button |
| 12 | u8 | operand of the condition, for example the step of an upgrade |
| 13 | u8 | operand of the function: unit type, upgrade or spell |
| 14 | u16 | text (table 1 of `STRDAT.WAR`), counted from 1 |
| 16 | u16 | flags |

If a place is already taken by the button before it, the next free place is used: the cannon tower is on place 1, or on
place 0 without a lumber mill.

The conditions test the bit of the `ALOW` section and count finished buildings. The counters belong to the unit types by a
table of addresses at `0x819b0`. This gives the tech tree, the names of the humans stand for both sides:

| Wanted | Needs |
|--------|-------|
| archer | lumber mill |
| ballista | lumber mill, blacksmith |
| knight | stables, blacksmith |
| transport, battleship | foundry |
| submarine | inventor |
| flying machine | inventor, lumber mill |
| demolition squad | inventor |
| keep | barracks |
| castle | stables, lumber mill, blacksmith |
| guard tower | lumber mill |
| cannon tower | blacksmith |
| shipyard | lumber mill |
| foundry, refinery | shipyard |
| stables, inventor | keep or castle |
| church, mage tower, aviary | castle |
| rangers | keep or castle |
| longbow, scouting, marksmanship | rangers |
| healing, exorcism | paladins |

The computer players have functions with the same conditions. Their inventor only trains flying machines, never a
demolition squad.

## Demolition

The orders `0x14` (at a target or an obstacle) and `0x15` (on a free tile) of `WAR2.EXE` share the function `0x18d18`:

- Rocks and trees disappear on the 8 tiles around the unit and on the 4 tiles two steps to the north, east, south and
  west. Walls disappear on the 8 tiles only.
- Every unit and building on the 8 tiles loses 200 hit points, regardless of its armor and its owner. What is still
  there loses another 200, so that buildings lose 400.
- The unit dies. The explosion is missile `0x17`: sprite 347 (full version), 16 frames.

Every frame of the explosion lasts 3 ticks. It is *(assumed)* that a unit gives up if its target disappears on the way.

## Spells

Read from `WAR2.EXE`. The bit is the one in the spell masks of the `ALOW` section, the order of a unit is `0x26` + bit for the
bits 0 to 11 and `0x25` + bit for 13 to 19. The range is the longer side of the distance in tiles.

| Bit | Spell | Caster | Mana | Range | Effect |
|-----|-------|--------|------|-------|--------|
| 0 | holy vision | paladin | 70 | map | shows the target and six places around it: 8 tiles north and south, 6 and 4 tiles diagonally |
| 1 | healing | paladin | 6 per point | 6 | up to 40 hit points at once |
| 3 | exorcism | paladin | 4 per point | 10 | takes hit points of the undead up to 3 tiles around the target |
| 4 | flame shield | mage | 80 | 6 | five flames circle around a unit for 512 to 527 ticks, 4 damage every 16 ticks |
| 5 | fireball | mage | 100 | 10 | 40 damage every 8 ticks, 5 times from the target on |
| 6 | slow | mage | 50 | 10 | 1000 ticks, ends haste |
| 7 | invisibility | mage | 200 | 6 | 2000 ticks, until the unit attacks or casts |
| 8 | polymorph | mage | 200 | 10 | the unit becomes an animal |
| 9 | blizzard | mage | 25 per wave | 12 | 5 shards fall 11 times on tiles of a 5×5 area, 10 damage |
| 10 | eye of Kilrogg | ogre-mage | 70 | | creates unit type 45 |
| 11 | bloodlust | ogre-mage | 50 | 6 | twice the damage for 1000 ticks |
| 13 | raise dead | death knight | 50 per corpse | 6 | corpses up to 6 tiles around the target become skeletons (55) |
| 14 | death coil | death knight | 100 | 10 | takes 50 hit points of the units in a 5×5 area and gives them to the caster |
| 15 | whirlwind | death knight | 100 | 12 | strolls around for 2400 ticks, 4 damage every 6 ticks |
| 16 | haste | death knight | 50 | 6 | 1000 ticks, ends slow |
| 17 | unholy armor | death knight | 100 | 6 | nothing hurts the unit for 500 ticks, but it loses half of its hit points |
| 18 | runes | ogre-mage | 200 | 10 | 5 traps in a cross for 2048 ticks, 50 damage, a fifth of 40 mana for each |
| 19 | death and decay | death knight | 25 per wave | 12 | 5 clouds in a 5×5 area, 10 times 10 damage |

- Holy vision, fireball, eye of Kilrogg and death coil are known from the start, the others are researched.
- Magicians start with 85 mana and get one point every 40 ticks up to 255. Eyes and skeletons start with 255 and lose one
  every 3 or 100 ticks (offset 4646 of the unit data), then 5 hit points each time.
- Blizzard and death and decay are repeated until the mana is used up.
- Damage of an area ignores armor and hits own units too, but not the caster. With `d` as the larger square of the distance in
  pixels to the center of the unit: all of it below `0x200`, a quarter below `0x700`. The result is half of the damage plus a
  random part up to the other half. Walls on the four tiles around lose a quarter.
- Haste halves the waits `07`, `08` and `0c` of the animation scripts, slow doubles `07`, `09` and `0c`.
- Sappers with invisibility or unholy armor die at once.

In the full version missile type `n` has the sprite 324 + `n`: 2 fireball, 4 flame, 5 blizzard, 6 decay, 8 exorcism, 9 healing,
`0a` death coil, `0b` rune, `0c` whirlwind, `16` the sparks of the other spells. Entry 323 holds five uncompressed signs for
enchanted units: bloodlust, haste, slow, invisibility and unholy armor. Entry 120 holds the corpses, 69 the skeleton, 37 the eye.
The sounds are the resources 98 to 114 of `SFXDAT.SUD`.

The radius of the places shown by holy vision (9 tiles) and how long they are shown (100 ticks) are *(assumed)*. The computers use the conditions of the original,
but look for a target once per second, and try again after 30 seconds if they could not reach it *(assumed)*. The rules of
invisible casters have been left out.

## Patrol, stand ground and repair

Read from `WAR2.EXE`:

- Patrol (order `0x05`) goes back and forth between the target and the place where it was ordered. A unit which meets an
  enemy attacks it (order `0x0c`) and stops afterwards, the patrol is not continued.
- Stand ground (orders `0x0d` and `0x0e`) only looks for enemies within the range of the weapon and never moves.
- Repair (order `0x1b`) works for buildings and transports. Each stroke of a worker gives 4 hit points, every second one on the
  same target costs one gold and one lumber. A right click on a damaged own building repairs it, unless the worker carries
  goods to it. The sound of the strokes is *(assumed)*.
- Computers repair finished buildings but oil platforms below 3/4 of their hit points, the most important one first (offset
  4756 of the unit data), unless a soldier of an enemy stands close to it. Up to (workers - 1) / 2 + 1 workers do this at the
  same time. Below 200 gold and 100 lumber only halls are repaired. The original asks each worker when it is free, the engine
  sends the closest one once per second *(assumed)*.

## Statistics

The rules come from `WAR2.EXE`, the texts and positions from the layouts 59 to 62 of `REZDAT.WAR` and the tables 22 to 25 of
`STRDAT.WAR`. Table 25 has no text for a button because layout 62 has none. The records are found by their numbers:

| Number | Content |
|--------|---------|
| -2 | button |
| 1, 2, 3 | outcome, rank, score; 68, 69, 70 are their headings |
| 4 … 11 | names of the players, the own one comes first |
| 12 … 67 | eight numbers each: units, buildings, gold, lumber, oil, kills, razings |
| 71 … 77 | headings of these columns |

- Units and buildings are those which are left and those which have been lost. Kills and razings count for the player who
  destroys something of another one, together with the points of the unit data. A victory gives 500 points.
- The score of a campaign is the sum of all missions. A defeat brings back the score of the start of the mission.
- The numbers appear one after the other, 15 steps apart. A step is 4 ticks of the original's timer, the engine takes 1/15
  second *(assumed)*. A column counts up by 1/40 of its highest value per step, the score by 1/10.
- The bars are relative to the highest value of the column. The colors of the players 0 to 7 are the entries `F0`, `F1`,
  `F7`, `F4`, `F3`, `F6`, `F2`, `F5` of the palette.
- Table 58 has 19 ranks for humans and orcs in turns, entry 38 for cheaters, 39 for a defeat and 40 for a victory. The rank
  is the first one whose limit is higher than the score: 2000, 5000, 8000, 18000, 28000, 40000, 55000, 70000, 85000, 105000,
  125000, 145000, 165000, 185000, 205000, 230000, 255000, 280000, 300000.
- Table 40 has the names of the nations from entry 43 on, 31 to 33 are "you", "enemy" and "allied".

## Hotkeys and credits

- The list of hotkeys is layout 86 of `REZDAT.WAR` with the pictures 11 (humans) and 12 (orcs), its buttons and title are in table 47
  of `STRDAT.WAR`. Table 59 has the lines, 13 of them make a page.
- The credits are the only entry of table 57. They move through record 2 of layout 84 over the book of the human briefing
  (picture 28), the button is in table 56. After the last words of a campaign they follow on the same picture.
- Lines of moving texts are 17 pixels of the font and a gap apart: 12 pixels for briefings and last words, 8 for the credits. A
  tab goes to the next multiple of twice the width of the font (its byte 6).

## First view

A map starts with the view on the start position (unit 94 or 95) of the player. Without one the original takes the hall
or else any unit.

## End of a scenario

The records 2, 3 and 4 of layout 46 lie at the same place, `WAR2.EXE` shows one of them: a mission can be restarted (question in table
15), a match goes back to the lobby (16) and an own scenario to the choice of another one (17). In a match with more than two players only
the host can do it, the others get text 27 of table 40. The engine still restarts matches and own scenarios with Ctrl+R.

## Multiplayer menus

Layouts of `REZDAT.WAR` (records as in "Screen layouts"): 42 choice of the connection, 73 modem, 75 list of games,
87 name, 80 lobby, 89 choice of a scenario, 70 message. Image 15 is the menu without the logo, used by the lobby.

Tables of `STRDAT.WAR`: 5 connection, 36 modem, 38 list of games, 40 errors, 44 and 45 lobby and its values, 51 name,
60 connection types, 62 scenario dialog, 63 filters and the names of the scenarios (strings 22 to 49).

Windows during a match: layout 66 with table 29 chooses the allies, layout 67 with table 30 who gets the messages. Both have
one field for each of the seven others, a square of 16x16 beside it shows the color of the player. Table 43 has the names of
the two buttons which open them, their place is *(assumed)*. Table 46 belongs to the window which waits for players, the
entries 60 to 63 of table 40 tell who has lost or left and that a message has been sent.

Rules from `WAR2.EXE`: a table of 16x16 bytes tells for each player who is an enemy, each row belongs to one player and is
set by this player only. The values 24 and 25 of table 45 forbid or allow cheats. An allowed one is sent to all computers and changes
the same flags everywhere, so it counts for all human players. `unite the clans`, `you pitiful worm`, `there can be only one`, `never a winner` and the
jumps to missions do not work in a match. A match with several players left is won when none of them is a computer, everybody has ticked the
shared victory and nobody is an enemy of somebody else in either direction. Up to seven messages of players are shown one
below the other from 186,26 on as "name - text".

The 28 built in scenarios are the maps 220 to 247 of `MAINDAT.WAR`. Their start positions are the units 94 and 95.

## Demo

The maps 248 to 251 of `MAINDAT.WAR` in the full version are fights between two computers on 32x32 tiles. `WAR2.EXE` starts them when
nobody has touched the main menu for 600 ticks. Each one runs for 1400 ticks with speed 4, then the intro follows (video 1) and after it
the next map, until a key or a button is pressed. The whole map can be seen, the camera stays at the start position of
the first computer. Resources and texts are not drawn, and there are no goals.

## The grid of ships, flyers and catapults

Ships, flying units (not the daemon), catapults and ballistas use a grid of 2x2 tiles: they stand on even coordinates, cover four tiles and
move two tiles at a time. Their size of 1x1 in the unit data counts in cells of this grid, and each pixel of a move
command of their scripts is two pixels on the map. This fits the speeds of the data: a destroyer is then as fast as a
footman, both have speed 10.

The animation command `0E` of the flyers has two operands, which the engine does not use.

## Fields and lists of the menus

They have no widgets of their own: they show a part of the inside of frame 17 of the widgets (from 12,7, repeated every
96 pixels) with a light edge. Rows of lists are 18 pixels high, lists and drop downs have a gray frame which turns
yellow while they are in use.
