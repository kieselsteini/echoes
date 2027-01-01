# Victory asset formats

Notes on the data files of the German DOS version of *Victory* (TopWare 1996), as far as `victory.c` needs them.

The formats were checked against the files of one copy (`VICTORY.EXE` 1.4). Other versions may differ. Anything unclear is listed under [Open questions](#open-questions).

All numbers are little endian. `u8`, `u16` and `u32` are unsigned integers.

## Files

| File | Content |
|------|---------|
| `GRAF.DAT` | 15 full screen pictures, including all sprites |
| `PAL.DAT` | 14 palettes |
| `FONT.DAT` | the font |
| `GRAF/LEVEL.DAT` | the maps of all levels, a text file |
| `GRAF/LEVEL.INI` | all briefings, stories and credits, a text file |
| `GRAF/GRAF.001` to `GRAF.018` | music |
| `DATA/W001.DAT` to `W055.DAT` | sound effects and voices |
| `SAVE.001` to `SAVE.004` | saved games |

These files are not used by the engine:

| File | Content |
|------|---------|
| `GRAF/GRAF.019` | meaningless text, see [Open questions](#open-questions) |
| `SETUP.EXE`, `SETUP.INI`, `SETUP.PAL`, `SETUP1.DAT`, `SETUP2.DAT` | the setup program with its settings, palette and pictures (same header as below) |
| `POST.DAT` | a DOS program |
| `START.BAT` | starts `victory.exe` |

There is no archive and no compression.

## Pictures

`GRAF.DAT` has 30 blocks of 33000 bytes. Every block is one half of a picture: the blocks 0 to 14 are the upper halves, 15 to 29 the lower halves of the pictures 0 to 14.

| Offset | Type | Meaning |
|--------|------|---------|
| 0 | u16 | size (32326) |
| 2 | u16 | width (319) |
| 4 | u16 | height (100) |
| 6 | u8 × 319 × 100 | palette indices, row by row |

The pictures are one pixel narrower than the screen, the engine repeats the last column. The size in the header is 6 + 320 × 101, but the rows only have 319 pixels.

In an upper half another row follows, a copy of the first row of the lower half. The rest of a block is not used.

| Picture | Palette | Content |
|---------|---------|---------|
| 0 | 0 | village with a well, background of the story |
| 1 | 1 | wooden wall with a button (normal and pressed), background of the menus |
| 2 | 2 | title screen |
| 3 | 3 | frame of the game, cursors, buttons, terrain, trees, fire |
| 4 | 3 | cow, axeman, archer and priestess, more grass, fences, effects, faces |
| 5 | 3 | priest, swordsman, spearman and commander, missiles, faces of the houses |
| 6 | 6 | campaign map |
| 7 | 3 | bear, snake, houses, foundation and ruins |
| 8 | 8 | stone statue, background of the briefings |
| 9 | 9 | upper half: upper half of the TopWare logo; lower half: planks |
| 10 | 9 | upper half: pointed planks; lower half: lower half of the TopWare logo |
| 11 | 11 | grave, background after a defeat |
| 12 | 6 | outlines of the 25 regions for the campaign map |
| 13 | 12 | options |
| 14 | 13 | offerings in front of a statue, background after a victory |

### Palettes

`PAL.DAT` has 14 palettes of 768 bytes: 256 × (red, green, blue) with 8 bits each. The VGA hardware only uses the upper 6 bits.

The palettes 3, 4, 5 and 7 are identical. The engine does not use palette 10.

### Transparency and colors

Index 0 is transparent in sprites. Some colors are replaced while drawing:

| Index | Used for | Replaced by |
|-------|----------|-------------|
| `0x26` | clothes of the units | color of the enemy: `0xD4`, `0x0F`, `0xBB` or `0xB5`, depends on the owner of the region |
| `0x26` | brackets of the selection, healing effect | color of the marker |
| `0xE9` | regions in picture 12 | color of the owner |

## Sprites

There is no table for the sprites, their positions are part of the program. In `victory.c` they are found in `tile_sprite`, `mover_sprite` and the functions next to them.

A tile has 16×14 pixels.

### Units

A unit has a block of three rows with 14 pixels each: moving down, sideways and up (`dy` = 1, 0, -1). In every row there are pairs of sprites, first diagonal, then straight. Movements to the left are drawn as mirrored sprites of the movements to the right.

| Picture | Units from top to bottom |
|---------|--------------------------|
| 4 | cow, axeman, archer, priestess |
| 5 | priest, swordsman, spearman, commander |
| 7 | bear, snake |

The pairs 0 to 2 are the phases of walking, 3 and 4 are for fights and dead units. Axeman, swordsman, commander, bear and snake need more space while attacking; these sprites have up to 24×21 pixels.

### Terrain

These numbers are used in the maps in memory and in saved games:

| Number | Terrain | Picture |
|--------|---------|---------|
| 0 to 8 | grass, from eaten to full | 3, 4 |
| 9 to 21 | rocks | 3 |
| 22 to 24 | dry earth (22×18 pixels, overlaps its neighbours) | 3 |
| 31 to 34 | ends of roads | 3 |
| 35 to 45 | roads | 3 |
| 46 to 53 | bridges | 3 |
| 54 to 67 | stones, plants and other small things | 3 |
| 68 to 73 | fire places, tree stumps | 3 |
| 74 to 112 | water | 3 |
| 113 to 119 | trees (32 pixels wide), 119 is a dead tree | 3 |
| 127 to 135 | foundation of a house, 3×3 tiles | 7 |
| 137 to 255 | houses, 20 numbers per type | 7 |
| 256 | place for healing | 7 |
| 257 to 265 | ruins, 3×3 tiles | 7 |
| 266 to 277 | fences, 277 is an unfinished one | 4 |
| 300 | magic potion | |
| 301 | destination of a mission | |

A house of type `t` starts at `t × 20 + 117` when it is finished and at `t × 20 + 127` when it is half finished, with nine tiles row by row. The types are 1 main building, 2 barn, 3 hunters, 4 priests, 5 fighters and 6 knights.

## Font

`FONT.DAT` is a single block with the same header as the halves of the pictures. The characters are 12 pixels high, index `0xFF` is replaced by the color of the text and 0 is transparent.

| Characters | y | First x |
|------------|---|---------|
| 32 to 64 | 8 | 7 |
| 65 to 95 | 32 | 8 |
| 96 to 122 | 56 | 7 |

The widths are not part of the file, they are a table in the program (`load_graphics`). A character starts *width - 1* pixels after the previous one.

The German letters replace other characters. The texts use code page 437, the engine translates them:

| Letter | Ä | Ö | Ü | ä | ë | ö | ü | ß |
|--------|---|---|---|---|---|---|---|---|
| Code in the files | `8E` | `99` | `9A` | `84` | `89` | `94` | `81` | `E1` |
| Place in the font | `<` | `>` | `@` | `[` | `\` | `]` | `^` | `_` |

## Levels

`GRAF/LEVEL.DAT` is a text file. Every level starts with `$`, the text before the first one is ignored. There are 28 levels: 1 to 25 are the regions of the campaign, which starts with level 15. The levels 26 to 28 are complete, but not used.

The first line of a level holds the settings. It is followed by 66 lines, which start with `!` and have 66 characters. The outermost characters are the border of the map, 64×64 tiles can be used. Level 25 has an additional line at the end, which is ignored.

### Settings

| Code | Meaning |
|------|---------|
| `D` digit | computer: 0 = controls a village, 2 = units return to their positions, 3 = does nothing on its own |
| `E` digit | goal, see below |
| `T` two digits | value for the goal |
| `M` digit | limit for the milk: `digit × 200 + 50`, 0 = no milk |
| `N` two digits | region which can be attacked after a victory |
| `G` | wandering units show up from time to time |
| `P` digit | not 0: there is a magic potion |
| `*name*` | name of the special person |

The rest of the line is a comment of the developers in Polish. The engine ignores unknown characters.

| Goal | Meaning | Value |
|------|---------|-------|
| 0 | destroy the enemy | number of a house which is sufficient, 20 = everything |
| 1 | bring the special person to the destination | type of the person |
| 2 | own a number of houses | number of houses |
| 4 | kill the special person (supported, but not used by any level) | type of the person |

### Map

| Character | Meaning |
|-----------|---------|
| space | grass |
| `w` | water |
| `t` | road |
| `1` to `8` | bridges |
| `r` | fence |
| `A` to `F` | trees |
| `G` | dead tree |
| `q` | dry earth |
| `a` to `p` | small things (terrain 54 to 69) |
| `s` | rock which can be entered (terrain 17) |
| `C9` `BA` `D9` `C4` `B8` `B3` `CD` `BC` `D4` `DA` `B7` `D3` | the other rocks (hexadecimal codes) |
| `u` or `.` | place for healing, computer units only look for `u` |
| `/` | magic potion |
| `^` | destination |
| `*` | special person |
| `=` | first position of the view |
| `+` | 2×2 tiles which are visible from the beginning |
| `?` | meeting point of the computer units |
| `-` | pasture of the computer |

Roads, fences and water only have one character. The correct tiles are selected by looking at the neighbours.

| Unit | Player | Enemy |
|------|--------|-------|
| cow | `x` | `T` |
| axeman | `y` | `U` |
| archer | `z` | `W` |
| priestess | `9` | `X` |
| priest | `0` | `Y` |
| swordsman | `:` | `Z` |
| spearman | `;` | `#` |
| commander | `<` | `"` |
| bear | `>` | `%` |
| snake | `,` | `&` |

| House | Player | Enemy |
|-------|--------|-------|
| main building | `H` | `N` |
| barn | `I` | `O` |
| hunters | `J` | `P` |
| priests | `K` | `Q` |
| fighters | `L` | `R` |
| knights | `M` | `S` |

The character of a house is its lower right tile.

The levels 20 and 21 contain the unknown code `C8` once, the engine shows grass there.

## Texts

`GRAF/LEVEL.INI` is a text file as well, its sections are also separated by `$`:

| Section | Content |
|---------|---------|
| 1 to 25 | briefing of a level |
| 31 to 55 | text after a victory |
| 61 to 85 | text after a defeat |
| 91 | introduction |
| 92 to 95 | ending and credits |
| 96 | more credits, not shown by the engine |

The other sections are empty. The number of a section is `mode × 30 + number`.

A line starts with `!` and ends with `%`, everything outside of this is ignored. A `~` ends the text. In a briefing it is followed by two more lines: the mission objective.

## Music

The songs are modules of Scream Tracker 3 (`SCRM` at offset 44) which only use AdLib instruments (type 2). They are made for the nine channels of an OPL2 chip.

| Song | Used for |
|------|----------|
| 1 | ending |
| 2 | title |
| 3 | logo |
| 4 | menu |
| 5 | briefing |
| 6 | victory |
| 7 | defeat |
| 8 to 10 | not used |
| 11 to 18 | levels |

| Song | Levels |
|------|--------|
| 11 | 1, 6, 13, 18 |
| 12 | 2, 7, 14 |
| 13 | 3, 8, 11 |
| 14 | 4, 9, 12, 19 |
| 15 | 5, 10, 15 |
| 16 | 16, 17 |
| 17 | 20, 21, 22, 23 |
| 18 | 24, 25 |

The songs only use the effects A (speed), B (jump), C (break) and D (volume slide).

The player of the original is simpler than Scream Tracker: it always runs with 50 ticks per second and ignores the tempo of a song (only song 13 has a different one, 116 instead of 125). It reduces the volume once per row by eight times the parameter of effect D, and it ignores the tuning and the basic volume of the instruments. The engine plays the songs as Scream Tracker does.

## Sounds

`DATA/W001.DAT` to `W055.DAT` are WAVE files: 8 bit unsigned, mono, 22050 Hz (some have 22049 Hz in the header).

| Sound | Used for |
|-------|----------|
| 1 | hitting something, working |
| 2 | hitting a unit or nothing with a weapon |
| 3 | hit of an arrow or a spear |
| 4, 5 | hit of a priestess, of a priest |
| 6, 7 | attack of a bear, of a snake |
| 8 | cow: selected, dies |
| 9 | death of a warrior |
| 10, 11 | death of a priest, of a priestess |
| 12 | vision of a priest |
| 13, 14 | death of a bear, of a snake |
| 15 | falling tree |
| 16 | shield of a priestess |
| 17 | house is destroyed |
| 18 | house is finished |
| 19 | house is selected |
| 20 | something new is built |
| 23, 24, 25 | alternatives for 28, 29 and 31 |
| 26 | group: stop |
| 27 | group is selected |
| 28 | axeman, swordsman selected |
| 29 | archer, spearman selected |
| 30, 31, 32, 33 | priestess, priest, commander, snake selected |
| 34 | priestess of the enemy selected |
| 35 to 38 | other warriors of the enemy selected |
| 39 | axeman, swordsman: move, work |
| 40 | archer, spearman: move |
| 41, 42, 43, 44 | priestess, priest, commander, snake: move |
| 45 | group: move |
| 46 | axeman, swordsman: attack |
| 47 | archer, spearman: attack |
| 48, 49 | priestess, priest: attack, storm |
| 50, 51 | commander, snake: attack |
| 52 | group: attack |
| 53 | priestess: stop |

The engine does not use the sounds 21, 22, 54 and 55.

## Saved games

A saved game has 45628 bytes. The engine reads and writes the format of the original.

| Offset | Size | Content |
|--------|------|---------|
| 0 | 12 | name |
| 12 | 48 | settings of the level: computer, goal, places and name of the special person |
| 60 | 6 | color of the enemy, level, difficulty, 3 × `u16` |
| 66 | 25 | owner of every region |
| 91 | 25 | regions which can be attacked |
| 116 | 8712 | what is standing on every tile, 66 × 66 × `u16` |
| 8828 | 8712 | terrain of every tile, 66 × 66 × `u16` |
| 17540 | 8712 | visibility and fire of every tile, 66 × 66 × 2 bytes, only the first one counts |
| 26252 | 6 | position of the view, number of trees and fences, 3 × `u16` |
| 26258 | 30 | state of the computer |
| 26288 | 9670 | player |
| 35958 | 9670 | enemy |

The maps are stored column by column.

A side consists of:

| Size | Content |
|------|---------|
| 8 | 4 × `u16`: milk, limit for the milk, number of the side, internal counter |
| 39 × 58 | free units, 29 × `u16` each |
| 20 × 370 | houses: 11 × `u16` and six inhabitants with 58 bytes each |

The order of all values is found in `sync_mover` and `sync_game`.

## Open questions

- `GRAF/GRAF.019` is text with 107 added to every byte. It starts with "raphic data file", followed by random letters. Its name is part of `VICTORY.EXE`, the purpose is unknown.
- The purpose of `POST.DAT` was not examined.
- The use of the planks in the pictures 9 and 10, of palette 10 and of the sounds 21, 22, 54 and 55 in the original is unknown.
