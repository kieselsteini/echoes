/*
========================================================================================================================

	war2.c - an engine for the original Warcraft II - Tides of Darkness data files, written by Sebastian Steinhauer <s.steinhauer@yahoo.de>

	All data is read at runtime from the original archives MAINDAT.WAR, REZDAT.WAR and STRDAT.WAR. The sound
	effects (SFXDAT.SUD, or SNDDAT.WAR of the shareware), the videos (MUDDAT.CUD) and the narrator (SNDDAT.WAR of
	the CD) are optional.

	usage: war2 [path to the game files]

	Without a path the files are searched in the current directory, ./data, next to the program and in the
	preferences directory, each time also in the subdirectories DATA (full version) and DEMODATA (shareware).

	This is free and unencumbered software released into the public domain under the Unlicense.
	See the file UNLICENSE or <https://unlicense.org>.

========================================================================================================================
*/
//==[[ Headers / Defines / Types / State ]]=============================================================================

// standard C headers
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <setjmp.h>

// SDL3 headers
#include <SDL3/SDL.h>
#include <SDL3_net/SDL_net.h>
#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL_main.h>

// all computers of a match have to calculate the very same game
#pragma STDC FP_CONTRACT OFF

// various defines for engine
enum {
	TICK_RATE = 30, // game ticks per second
	TICK_TIME = 1000 / TICK_RATE, // time for a single game tick
	TICK_LIMIT = 250, // maximum time in milliseconds to catch up

	VIDEO_WIDTH = 640, // video width in pixels
	VIDEO_HEIGHT = 480, // video height in pixels

	RES_MAX = 1024, // maximum entries of an archive

	AUDIO_RATE = 22050, // rate of the music
	AUDIO_BUFFER = 1024 * 2, // samples to keep queued
	AUDIO_CHUNK = 256, // samples mixed at once
	MUSIC_VOICES = 18, // number of FM voices
	MUSIC_RATE = 120, // XMIDI ticks per second
	MUSIC_VERSIONS = 3, // every song exists for different sound cards
	MUSIC_SONGS = 17, // songs of one version
	SONG_HUMAN = 0, SONG_ORC = 4, // first of two songs during the battle
	SONG_DEFEAT = 8, SONG_VICTORY = 10, // those of the humans, the one of the orcs follows each of them
	SONG_ENDING = 3, // humans, the one of the orcs is 7
	SONG_CREDITS = 2,
	SONG_DISCO = 14,
	SONG_MENU = 16, // the menus share it with the briefing of the orcs
	SONG_BRIEFING = 15, // humans, the one of the orcs follows

	TILE = 32, // size of a map tile in pixels
	HELP_RANGE = 2, HELP_RANGE_SHIP = 4, HELP_RANGE_COMPUTER = 13, HELP_RANGE_PLAN = 4, // tiles around a unit from where others help it
	TREE_RANGE = 15, // tiles around a felled tree where the next one is searched
	FARM_RESERVE = 3, // a computer player builds the next farm when only this much food is left
	FARM_STEP = 2, HOUSE_STEP = 6, // grid for the buildings of a computer player
	HARBOR = 7, // the ships of a computer player wait outside of this distance to its shipyards
	BUILDER_STEPS = 400, // the builder of a computer player gives up after this way
	MAP_MAX = 128, // maximum width and height of a map
	UNITS_MAX = 1600,
	UNIT_WALL = 103, // walls are tiles, but the unit data has their strength (103 humans, 104 orcs)
	MISSILES_MAX = 128, MISSILE_SPEED = 12, // arrows and axes, pixels of a flight for every tick
	UNIT_TYPES = 110,
	EFFECTS_MAX = 200, RUNES_MAX = 50, RUNE_TICKS = 2048, RUNE_DAMAGE = 50, RUNE_FLASH = 256, // the runes can be seen for a moment now and then
	MANA_START = 85, MANA_MAX = 255, MANA_TICKS = 40, // ticks for one more point
	UPGRADES = 52, // the last ones are spells
	UPGRADE_SIZE = 780, // bytes of the upgrade data
	PLAYERS = 16,

	// multiplayer: the computers only exchange the orders of the players, each one simulates the whole game
	NET_PLAYERS = 8, NET_PORT = 7777, NET_VERSION = 16,
	NET_NAME = 16, // bytes of a player name with its end
	NET_FOUND = 16, // games of the local network which are listed
	NET_SEARCH_TIME = 1000, NET_LOST_TIME = 3500, // milliseconds between two searches and until a game is forgotten
	SCENARIOS = 28, SCENARIO_MAP = 220, SCENARIO_TEXT = 22, // built in maps of the full version and their names
	STR_SCENARIOS = 63, STR_CONNECT = 5, STR_GAMES = 38, STR_SETUP = 44, STR_VALUES = 45, STR_NAME = 51, STR_SCENARIO_DIALOG = 62,
	REZ_SETUP = 15, SPOTS_MAX = 96, MAP_NAME_WIDTH = 270,
	SAVE_VERSION = 5, // has to change with the meaning of the saved data, its size is checked too
	SAVE_SLOTS = 32, SAVE_NAME = 32, // as in the original, the name includes its end
	STR_SAVE = 26, STR_LOAD = 27, REZ_LAYOUT_SAVE = 63, REZ_LAYOUT_LOAD = 64, REZ_LAYOUT_LOAD_MENU = 65, REZ_LAYOUT_QUESTION = 68, STR_QUESTION = 31,
	REZ_LAYOUT_STATS = 59, STR_STATS = 22, RES_STATS = 359, RES_STATS_PAL = 363, // the layouts for 2, 4, 6 and 8 players, victory and defeat
	NET_PATIENCE = 3000, // milliseconds until the players who are missing are shown
	STR_ALLIES = 29, STR_ADDRESSEES = 30, REZ_LAYOUT_ALLIES = 66, REZ_LAYOUT_ADDRESSEES = 67, STR_PANEL = 43, STR_WAITING = 46,
	CHAT_LINES = 7, CHAT_TIME = 11000, CHAT_TEXT = 48, // messages of the players on the map, milliseconds and bytes with the end
	STR_RANKS = 58, STR_NATIONS = 40, RANKS = 19, VICTORY_POINTS = 500,
	STATS_TICKS = 2, STATS_STEPS = 40, STATS_PAUSE = 15, // ticks of a step, steps of a counting number and between two columns
	REZ_ENDING = 29, REZ_ENDING_PAL = 31, REZ_LAYOUT_ENDING = 90, STR_ENDING = 92, SPEECH_ENDING = 2,
	REZ_LAYOUT_CREDITS = 84, STR_CREDITS = 56, // its button, the names are in the next table
	REZ_LAYOUT_KEYS = 86, STR_KEYS_DIALOG = 47, STR_KEYS = 59, KEY_LINES = 13, REZ_KEYS = 11, // pictures of the window for both races
	REZ_LAYOUT_VICTORY = 57, REZ_LAYOUT_DEFEAT = 58, STR_VICTORY = 20, STR_DEFEAT = 21,
	NET_TICKS = 3, // game ticks of one turn
	NET_DELAY = 2, // turns between an order and its execution
	NET_RING = 16, // turns which are kept
	NET_ACTIONS = 16, // orders of a player in one turn
	NET_BUFFER = 1024 * 1024, // the biggest message carries a saved match with its map
	MAPS_MAX = 512, MAP_NAME = 48, MAP_FILE_MAX = 256 * 1024, // own maps: files in the list, bytes of a name with its end, size of a file

	VIEW_X = 176, VIEW_Y = 16, // position of the map viewport
	VIEW_W = 448, VIEW_H = 448,
	MINI_X = 24, MINI_Y = 26, MINI_SIZE = 128, // position of the minimap
	MINI_SAMPLE_X = 7, MINI_SAMPLE_Y = 6, // the pixel of a tile which the minimap shows

	SCROLL_STEP = 16, // pixels per game tick
	BUTTONS_MAX = 8,
	COMMANDS_MAX = 9, // buttons of the selected units
	SELECT_MAX = 9,
	UNIT_LIMIT = 600, // units and buildings, shared by the players who own something
	EXIT_RANGE = 12, // tiles around a building where a trained unit may appear
	CARGO_FIRST = 3, // place of the first passenger between the portraits
	GROUPS_MAX = 16, // selections which are remembered
	FORMATION_MAX = 3, // tiles between the units of a group which keep their formation
	MARK_TICKS = 13, // how long the cross of an order is visible
	FLASH_TICKS = 8, // the frame of a target is shown twice for this time
	DEMO_MAP = 248, DEMO_MAPS = 4, DEMO_WAIT = 600, DEMO_TICKS = 1400, DEMO_SPEED = 4, // only in the full version
	FADE_TICKS = 12, // time until a new screen is completely visible
	CHOP_TICKS = 50 * 25, // a tree needs 50 strokes of the axe, each one takes 25 ticks
	CHEAT_SPEED = 10, // factor of the faster building
	BLOCKED_TICKS = 7,
	CHEAT_CHOP_TICKS = 2 * 25, // two strokes of the axe fell a tree
	INSIDE_TICKS = 150, // time inside of a mine and inside of the building which takes the goods

	// Units and buildings by their number in the game data. Most come in pairs, the one of the orcs follows the one of the humans.
	UNIT_FOOTMAN = 0, UNIT_PEASANT = 2, UNIT_PEON = 3, UNIT_BALLISTA = 4, UNIT_CATAPULT = 5, UNIT_KNIGHT = 6, UNIT_OGRE = 7,
	UNIT_ARCHER = 8, UNIT_AXETHROWER = 9, UNIT_MAGE = 10, UNIT_DEATH_KNIGHT = 11, UNIT_PALADIN = 12, UNIT_OGRE_MAGE = 13,
	UNIT_DWARVES = 14, UNIT_SAPPERS = 15, UNIT_MILITIA = 16, UNIT_RANGER = 18, UNIT_BERSERKER = 19, UNIT_BATTLESHIP = 32,
	UNIT_SUBMARINE = 38, UNIT_MACHINE = 40, UNIT_MINE = 92, UNIT_START = 94,
	UNIT_FARM = 58, // the first building
	UNIT_BARRACKS = 60, UNIT_CHURCH = 62, UNIT_TOWER = 64, UNIT_STABLES = 66, UNIT_INVENTOR = 68, UNIT_AVIARY = 70, UNIT_HALL = 74, UNIT_MILL = 76,
	UNIT_MAGE_TOWER = 80, UNIT_SMITH = 82, UNIT_KEEP = 88, UNIT_CASTLE = 90, UNIT_GUARD_TOWER = 96, UNIT_CANNON_TOWER = 98,
	UNIT_TANKER = 26, UNIT_DESTROYER = 30, UNIT_ZULJIN = 53, UNIT_SHIPYARD = 72, UNIT_FOUNDRY = 78, UNIT_REFINERY = 84, UNIT_PLATFORM = 86,
	UNIT_EYE = 45, UNIT_SKELETON = 55, UNIT_CORPSE = 105, // made by spells, the corpse is only used for its scripts
	UNIT_RUIN = 106, // what is left of a building with 1x1 tiles, those of the bigger ones follow
	LOOK_SITES = 110, // the building sites follow the units in the table of the pictures
	UNIT_CRITTER = 57, // sheep, seals and pigs
	UNIT_TRANSPORT = 28, UNIT_GRYPHON = 42, UNIT_DRAGON = 43, UNIT_DAEMON = 56, UNIT_PORTAL = 101, UNIT_RUNESTONE = 102,
	CARGO_MAX = 6, TOWER_RELOAD = 60, CANNON_RELOAD = 150, SHADOW_DEPTH = 32, // pixels of the shadow below a flyer
	DETECT_REACH = 6, // tiles, how far submerged ships are found
	SHORE_REACH = 3, // tiles of the coast lie between a ship and the land
	UNIT_PATCH = 93, UNIT_CIRCLE = 100, // oil and the circle of power
	RES_TANKER_LOADED = 126, CRITTER_REST = 150, ROCK_TIME = 1714, // milliseconds
	CYCLE_TIME = 200, // milliseconds between two steps of the water
	OIL_MISSION = 2, // the first mission with harbors and oil
	SFX_EXPLOSION = 31, SFX_SINK = 51, SFX_TANKER = 78, SFX_SHIP_ANNOYED = 219, SFX_SHIP_READY = 225, SFX_SHIP_SELECTED = 227, SFX_SHIP_ORDER = 233,
	NEUTRAL = 15,
	TILE_GRASS = 0x50,
	TITLE_TICKS = TICK_RATE * 6, // time of the title screen

	PLAYER_COLOR = 208, // first of the four palette entries of the first player
};

static const uint32_t SPELLS_KNOWN = 1 << 0 | 1 << 5 | 1 << 10 | 1 << 14; // vision, fireball, eye and death coil need no research
static const uint32_t SMK_NODE = 0x80000000; // marks an inner node of a Huffman tree

// entries of the archives
enum {
	RES_UNIT_DATA = 0, // default statistics of the units
	RES_UPGRADE_DATA = 1, // time, cost and icon of the upgrades
	TILES_FOREST = 5, TILES_ROCKS = 6, // tables of a tileset: how the forest and the rocks look after a part is gone
	SCENERY_STUMP = 25, SCENERY_CLEARED = 0x1000, // entry and flag of these tables
	BLAST_DAMAGE = 200, BREATH_STEPS = 26, BLAST_FRAMES = 16, BLAST_TICKS = 3, FIRE_TICKS = 4, // demolition, what survives is hit again
	RES_CARRY_LUMBER = 122, RES_CARRY_GOLD = 124, // workers with goods, the peon follows the peasant
	RES_CORPSES = 120,
	RES_RESOURCES = 187,
	REZ_WIDGETS = 0, // REZDAT
	REZ_MENU = 13, REZ_MENU_PAL = 14,
	REZ_DIALOG = 3,
	REZ_LAYOUT_SHAREWARE = 85,
	STR_GAME_MENU = 7, STR_END_MENU = 9, STR_ASK_EXIT = 14, STR_ASK_RESTART = 15, STR_ASK_LOBBY = 16, STR_ASK_CUSTOM = 17, STR_ASK_SURRENDER = 18, STR_ASK_QUIT = 19,
	STR_UNITS = 1, STR_MAIN = 4, STR_CAMPAIGN = 6, STR_SHAREWARE = 101, // STRDAT
	STR_SHAREWARE_BRIEFING = 94, // the shareware has its own missions
	STR_STATUS = 0, STR_DISPATCH = 54, STR_MESSAGES = 40, // only used with the full version
	MISSIONS = 14, // of each campaign
	// the screens of the acts and the menus of the full version
	REZ_ACT = 19, REZ_ACT_PAL = 17, STR_ACTS = 61, ACT_FADE_IN = TICK_RATE / 2, ACT_FADE_OUT = 9 * TICK_RATE / 2, ACT_END = 5 * TICK_RATE,
	REZ_LAYOUT_HELP = 45, REZ_LAYOUT_OPTIONS = 47, REZ_LAYOUT_SOUND = 48, REZ_LAYOUT_PREFS = 49, REZ_LAYOUT_SPEED = 50, REZ_LAYOUT_TIPS = 77,
	STR_HELP = 8, STR_OPTIONS = 10, STR_SOUND = 11, STR_PREFS = 12, STR_SPEED = 13, STR_TIPS_DIALOG = 41, STR_TIPS = 42, STR_OBJECTIVES = 52,
	WIDGET_RADIO = 19, WIDGET_RADIO_ON = 21, WIDGET_CHECK = 24, WIDGET_CHECKED = 26, WIDGET_LEFT = 35, WIDGET_RIGHT = 38,
	WIDGET_KNOB = 40, WIDGET_TRACK = 44,
	CONTROLS_MAX = 8, // check boxes and sliders of a dialog
	SLIDER_MAX = 10, // steps of a slider
	VOICES = 8, // sounds which can be heard at the same time
};

// the full version has more entries, so many of them have other numbers than in the shareware
typedef struct ids_t {
	bool full;
	int font, ai, scripts, icons, site, cursor, order_mark, arrow, axe, book_orc, book_orc_pal, panel, title, title_pal, music, logo, map; // MAINDAT
	int book, book_pal, layout_main, layout_campaign, layout_game_menu, layout_end_menu, layout_ask; // REZDAT
	int missions, briefing, mission_title, objectives; // STRDAT
} ids_t;

static const ids_t IDS_SHAREWARE = {
	.full = false,
	.font = 232, .ai = 228, .scripts = 229, .icons = 308, .site = 213, .cursor = 252, .order_mark = 303, .arrow = 290, .axe = 291,
	.book_orc = 321, .book_orc_pal = 319, .panel = 238, .title = 250, .title_pal = 251, .music = 322, .logo = 373, .map = 192,
	.book = 20, .book_pal = 19, .layout_main = 33, .layout_campaign = 34, .layout_game_menu = 38, .layout_end_menu = 40,
	.layout_ask = 45, .missions = 55, .briefing = 66, .mission_title = 63, .objectives = 28,
};

static const ids_t IDS_FULL = {
	.full = true,
	.font = 281, .ai = 277, .scripts = 278, .icons = 357, .site = 262, .cursor = 301, .order_mark = 352, .arrow = 339, .axe = 340,
	.book_orc = 370, .book_orc_pal = 368, .panel = 287, .title = 299, .title_pal = 300, .music = 379, .logo = 430, .map = 192,
	.book = 28, .book_pal = 27, .layout_main = 41, .layout_campaign = 43, .layout_game_menu = 44, .layout_end_menu = 46,
	.layout_ask = 51, .missions = 53, .briefing = 64, .mission_title = 35, .objectives = 0,
};

static const ids_t *ids = &IDS_SHAREWARE;

enum { SCREEN_VIDEO, SCREEN_TITLE, SCREEN_ACT, SCREEN_MENU, SCREEN_SINGLE, SCREEN_CAMPAIGN, SCREEN_BRIEFING, SCREEN_GAME, SCREEN_NAME, SCREEN_CONNECT, SCREEN_ADDRESS, SCREEN_GAMES, SCREEN_SETUP, SCREEN_CUSTOM, SCREEN_LOAD, SCREEN_STATS, SCREEN_ENDING, SCREEN_CREDITS };
enum { ACT_NONE, ACT_SINGLE, ACT_CAMPAIGN, ACT_REPLAY, ACT_EXIT, ACT_HUMAN, ACT_ORC, ACT_BACK, ACT_PLAY, ACT_RESUME, ACT_QUIT,
	ACT_GAME_MENU, ACT_END_MENU, ACT_ASK_RESTART, ACT_ASK_SURRENDER, ACT_ASK_QUIT, ACT_ASK_EXIT, ACT_ASK_LOBBY, ACT_ASK_CUSTOM, ACT_LOBBY, ACT_RESTART, ACT_SURRENDER, ACT_MULTIPLAYER,
	ACT_HELP, ACT_OPTIONS, ACT_SOUND, ACT_SPEED, ACT_PREFS, ACT_OK, ACT_CANCEL, ACT_TIPS, ACT_NEXT_TIP, ACT_OBJECTIVES, ACT_CUSTOM, ACT_SAVE, ACT_LOAD,
	ACT_FINISH, ACT_CONTINUE, // the end of a game and of its statistics
	ACT_KEYS, ACT_KEYS_BACK, ACT_KEYS_NEXT, ACT_KEYS_CLOSE, ACT_CREDITS,
	ACT_ALLIES, ACT_ADDRESSEES, ACT_FRIENDS, ACT_FOES };
enum { CONTROL_CHECK, CONTROL_RADIO, CONTROL_SLIDER };
// cheats of the original game which stay active until they are typed again
enum { CHEAT_GOD = 1, CHEAT_BUILD = 2, CHEAT_HATCHET = 4, CHEAT_SIGHT = 8, CHEAT_NEVER = 16, CHEAT_DISCO = 32, CHEAT_MAGIC = 128 };
enum { SECRET_LEVELS = 1, SECRET_SKIP = 2 }; // these two do not end with a mission: choose one, go to the next one without the screens in between

enum { DIALOG_NONE, DIALOG_MENU, DIALOG_END, DIALOG_ASK, DIALOG_VICTORY, DIALOG_DEFEAT, DIALOG_SAVE, DIALOG_LOAD,
	DIALOG_HELP, DIALOG_OPTIONS, DIALOG_SOUND, DIALOG_SPEED, DIALOG_PREFS, DIALOG_TIPS, DIALOG_OBJECTIVES, DIALOG_KEYS, DIALOG_ALLIES, DIALOG_ADDRESSEES };
enum { ORDER_STOP, ORDER_MOVE, ORDER_ATTACK, ORDER_HARVEST, ORDER_RETURN, ORDER_BUILD, ORDER_DEPOT, ORDER_WALL, ORDER_BOARD, ORDER_ABOARD, ORDER_DEMOLISH, ORDER_CAST, ORDER_PATROL, ORDER_STAND, ORDER_REPAIR, ORDER_GROUND };
enum { TEXT_YELLOW, TEXT_WHITE, TEXT_GAME, TEXT_BOOK, TEXT_ACT }; // TEXT_GAME depends on the race, TEXT_BOOK is grey
enum { COMMAND_NONE, COMMAND_SMART, COMMAND_MOVE, COMMAND_STOP, COMMAND_ATTACK, COMMAND_HARVEST, COMMAND_RETURN, COMMAND_PAGE, COMMAND_PLACE, COMMAND_TRAIN, COMMAND_CANCEL, COMMAND_UNLOAD, COMMAND_UPGRADE, COMMAND_RESEARCH, COMMAND_DEMOLISH, COMMAND_CAST, COMMAND_PATROL, COMMAND_STAND, COMMAND_REPAIR, COMMAND_GROUND };
// variables of the computer scripts, the other ones are not understood yet
enum {
	AI_ATTACK = 0x09, AI_ATTACK_SEA = 0x0a, AI_ATTACK_AIR = 0x0b, // set to send these units to an attack
	AI_SOLDIERS = 0x0d, AI_SOLDIERS_ON = 0x0e, AI_SHIPS = 0x0f, AI_SHIPS_ON = 0x10, AI_FLYERS = 0x11, AI_FLYERS_ON = 0x12,
	AI_WORKERS = 0x13, AI_FOOTMEN = 0x14, AI_ARCHERS = 0x15, AI_CATAPULTS = 0x16, AI_KNIGHTS = 0x17, AI_TANKERS = 0x18, // wanted numbers of units
	AI_DESTROYERS = 0x19, AI_TRANSPORTS = 0x1a, AI_BATTLESHIPS = 0x1b, AI_SUBMARINES = 0x1c, AI_MAGES = 0x1d, AI_MACHINES = 0x1e, AI_GRYPHONS = 0x20,
	AI_BUILDS = 0x22, // number of entries of the build list which are wanted
	AI_VARS = 0x23,
	AI_TYPES = 32, AI_PACE = 4, // number of scripts, ticks for each count of an idle building
};
enum { CARRY_NONE, CARRY_GOLD, CARRY_LUMBER, CARRY_OIL };
enum { ANIM_NONE, ANIM_DIE, ANIM_STILL, ANIM_MOVE, ANIM_ATTACK, ANIM_NOTHING }; // the order of the scripts of a unit

// the archives of the game
// The videos in the order of the original program: one before the second, third and fourth act of each race, then the
// endings of both races
enum { VIDEO_LOGO, VIDEO_INTRO, VIDEO_ACT, VIDEO_ENDING = 8, VIDEO_COUNT = 10 };
enum { ARC_MAIN, ARC_REZ, ARC_SND, ARC_STR, ARC_MUD, ARC_SPEECH, ARC_COUNT };

static const char *ARCHIVES[ARC_COUNT] = { "MAINDAT.WAR", "REZDAT.WAR", "SNDDAT.WAR", "STRDAT.WAR", "MUDDAT.CUD", "SNDDAT.WAR" };

// the spells in the order of their bits in the ALOW section of a map, where 2 and 12 are not used by the game
enum { SPELL_VISION, SPELL_HEALING, SPELL_EXORCISM = 3, SPELL_FLAME_SHIELD, SPELL_FIREBALL, SPELL_SLOW, SPELL_INVISIBILITY, SPELL_POLYMORPH, SPELL_BLIZZARD,
	SPELL_EYE, SPELL_BLOODLUST, SPELL_RAISE_DEAD = 13, SPELL_DEATH_COIL, SPELL_WHIRLWIND, SPELL_HASTE, SPELL_UNHOLY_ARMOR, SPELL_RUNES, SPELL_DECAY, SPELLS };

// a block of memory
typedef struct blob_t {
	const uint8_t *data;
	size_t size;
} blob_t;

// an opened archive, the entries are decompressed on the first access
typedef struct archive_t {
	blob_t file;
	int count;
	blob_t entry[RES_MAX];
} archive_t;

// bits of a Smacker stream, the lowest bit comes first
typedef struct bits_t {
	const uint8_t *data;
	size_t size, pos; // pos is counted in bits
} bits_t;

// Huffman tree of 8 bit values
typedef struct tree8_t {
	uint32_t node[512];
	int count;
} tree8_t;

// Huffman tree of 16 bit values, the last three values are cached in special leaves
typedef struct tree16_t {
	uint32_t *node;
	int count, capacity, last[3];
} tree16_t;

enum { TREE_MMAP, TREE_MCLR, TREE_FULL, TREE_TYPE, TREE_COUNT };

// a playing Smacker video
typedef struct smk_t {
	blob_t file;
	int width, height, frames, frame;
	uint64_t frame_time, next; // in nanoseconds
	uint32_t audio_rate; // flags and sample rate of the first audio track
	const uint8_t *sizes, *types;
	size_t pos; // position of the next frame
	tree16_t tree[TREE_COUNT];
	uint8_t *image;
	uint8_t palette[256][3];
} smk_t;

// a button of a menu
typedef struct button_t {
	int x, y, w, h;
	const char *text;
	int key, action;
	bool enabled;
	bool preferred; // has a border all the time
} button_t;

// a check box, radio button or slider of a dialog
typedef struct control_t {
	int kind, x, y, w;
	uint8_t *value;
	uint8_t set; // value of a radio button
	const char *text;
	int key;
	bool enabled;
} control_t;

// the preferences of the player, they are stored in the preferences directory
typedef struct settings_t {
	uint8_t music, sound, speed, mouse_scroll, key_scroll; // sliders
	uint8_t speech, feedback, building, war1_mouse, fog, terrain, tips; // switches
	uint8_t tip; // the next hint which is shown
	uint8_t intro; // it has been shown, later it is only played on demand
} settings_t;

// a unit or building on the map
typedef struct unit_t {
	bool used, hidden, working, built, escort; // built: still under construction, escort: it is wanted at the circle of power
	uint8_t type, owner, order, carry, train, build, dir, dying; // train is the type + 1, 0 if nothing is trained
	uint8_t research; // upgrade + 1, it uses the timer like the training
	int16_t x, y, ox, oy, tx, ty, target, mine;
	int hp, value, timer, wait;
	uint16_t pc; // position inside of the animation script
	uint8_t anim, sleep, frame;
	uint8_t color; // of the side which it belonged to first
	uint8_t spell, mana, pulse; // the spell of the order, pulse counts the ticks until the mana changes
	uint8_t pause; // seconds until a computer tries a spell or a repair again after a failure
	int16_t from_x, from_y; // the other end of a patrol
	uint8_t strokes; // of the hammers which have not been paid yet
	uint8_t blocked; // calls until a way is searched again after a failure
	int16_t invisible, armored, bloodlust, haste, shield; // ticks until a spell ends, a negative haste is a slow unit
	bool eager; // it has started the fight on its own and turns to more important enemies
} unit_t;

// a button for the selected units
typedef struct command_t {
	uint8_t command, arg;
	uint16_t icon;
	char key;
	const char *text;
} command_t;

// Positions of things in the air: whole numbers with 16 bits behind the point, they are the same on every computer.
typedef int32_t fixed_t;
enum { FIXED = 1 << 16 };

// an arrow or axe on its way, the shooter is copied because it may die before it hits
typedef struct missile_t {
	bool used;
	fixed_t x, y; // position on the map in pixels
	unit_t from;
	int source, target, age;
	int power; // hit points which it takes, 0 for the damage of the unit
	uint8_t target_type, target_owner;
	bool wall; // aimed at the wall on a tile
	int16_t tx, ty;
	uint8_t splash; // kind of a shell which flies to a point and hurts everything around it, or 0
	fixed_t gx, gy, left, way; // direction of the shell, the rest and the length of its flight
} missile_t;

// an explosion, it is only a picture
typedef struct blast_t {
	bool used;
	int x, y, age; // center on the map in pixels, it starts with a negative age if it shows up later
	uint8_t kind;
} blast_t;

// something of a spell on the map: only a picture or something which hurts everything around it
typedef struct effect_t {
	bool used;
	uint8_t kind, target_type, target_owner;
	int age, count, target; // count is the rest of its life
	int power; // damage of the hammers and the breath of dragons
	fixed_t x, y, gx, gy, left; // center, goal or direction, and the rest of the way
	int source; // the caster is copied because he may die before
	unit_t from;
} effect_t;

// runes explode below the first unit which steps on them
typedef struct trap_t { int16_t x, y, left; } trap_t;

// a computer player which follows a script
typedef struct computer_t {
	bool active;
	uint8_t side; // humans or orcs
	uint16_t pc, builds; // position inside of the script and of the build list
	uint32_t wait;
	uint8_t var[AI_VARS];
} computer_t;

// what a unit of a computer player is up to, its order is only the next step
enum { PLAN_NONE, PLAN_GUARD, PLAN_ATTACK, PLAN_WANDER, PLAN_PATROL, PLAN_ESCORT, PLAN_FERRY };
typedef struct plan_t {
	uint8_t plan, tries, nearest; // seconds without success and the shortest distance to the goal so far
	bool lost, sailing; // the goal is on other land, a transport is on its way to the landing
	int16_t x, y, boat; // the goal and the transport + 1 which was assigned
} plan_t;

// what a player orders, this is the only way to change a running game
enum { DO_ORDER, DO_STOP, DO_RETURN, DO_BUILD, DO_TRAIN, DO_UPGRADE, DO_CANCEL, DO_UNLOAD, DO_QUIT, DO_RESEARCH, DO_CAST, DO_STAND, DO_ALLY, DO_CHEAT };
typedef struct action_t {
	uint8_t kind, player, arg, count; // arg is a command or a type
	int16_t x, y, target; // a position in pixels or tiles
	uint16_t unit[9];
} action_t;

// the orders which are executed in one turn
typedef struct turn_t {
	int number;
	bool ready; // all players have sent theirs
	int count;
	action_t action[NET_PLAYERS * NET_ACTIONS];
} turn_t;

// one row of the lobby
typedef struct seat_t {
	uint8_t state, side; // open, closed, taken or a computer; side as the map says, humans or orcs
	bool ready;
	char name[NET_NAME];
} seat_t;

// what the host decides for everybody
typedef struct rules_t {
	uint8_t fog, resources, era, units, position;
	uint8_t enemies; // computer players of an own scenario, 0 for all
} rules_t;

// a game which has been found in the local network
typedef struct found_t {
	NET_Address *address;
	uint64_t seen;
	int taken, seats, scenario;
	char name[NET_NAME];
} found_t;

// the file of an own map, its name has the code page of the game
typedef struct mapfile_t {
	char path[1024], name[MAP_NAME];
	int players, width;
} mapfile_t;

// a place of a menu which can be clicked
typedef struct spot_t {
	int16_t x, y, w, h, arg;
	uint8_t what;
} spot_t;

// the start of a save game, the whole game follows
typedef struct save_t {
	char magic[8];
	uint32_t check; // of everything behind it
	uint32_t version, size;
	int32_t mission, race;
	int32_t custom, scenario; // 1 is an own scenario with its settings, 2 a match; -1 if name and content of its map follow the game
	rules_t rules;
	uint8_t side, cheats; // which has been chosen for an own scenario, and if a match allows cheats
	int64_t time;
	char name[SAVE_NAME];
} save_t;

enum { STAT_UNITS, STAT_BUILDINGS, STAT_GOLD, STAT_LUMBER, STAT_OIL, STAT_KILLS, STAT_RAZINGS, STATS };

// a connection to another computer with the data which has arrived from it
typedef struct peer_t {
	NET_StreamSocket *socket;
	uint8_t *data;
	int size, slot, seat;
	bool joined, rejected;
} peer_t;

// the whole engine state
// FM operator and voice
typedef struct fmop_t { float phase, step, level, sustain, attack, decay, release, env; uint8_t wave, stage, hold; } fmop_t;
typedef struct fmvoice_t { bool on; uint8_t channel, key, feedback, additive; int left; float base, fb[2]; fmop_t op[2]; uint32_t age; } fmvoice_t;

static struct state_t {
	struct {
		bool running, paused;
		jmp_buf error;
		char message[1024];
		char root[1024]; // directory of the game data
		char pref[1024]; // directory for the preferences
	} core;
	struct {
		uint64_t last, accumulator;
		uint32_t tick;
	} time;
	struct {
		SDL_Window *window;
		SDL_Renderer *renderer;
		SDL_Texture *texture;
		uint32_t palette[256];
		uint8_t screen[VIDEO_WIDTH * VIDEO_HEIGHT]; // picture with palette indices
		uint32_t pixels[VIDEO_WIDTH * VIDEO_HEIGHT]; // picture for the texture
		int clip_x1, clip_y1, clip_x2, clip_y2;
	} video;
	struct {
		SDL_AudioDeviceID device;
		SDL_AudioStream *stream; // sound of the videos
		SDL_AudioStream *music_stream;
		SDL_AudioStream *voices[VOICES]; // sound effects, the first one is for the speech of the units
	} audio;
	struct {
		blob_t bank; // instruments
		blob_t song;
		int track; // -1 when silent
		bool loop, mute;
		size_t pos, loop_pos;
		int delay, loop_count;
		float clock;
		uint32_t age;
		struct { uint8_t program, volume, expression; float bend; } channel[16];
		fmvoice_t voice[MUSIC_VOICES];
	} music;
	struct {
		int x, y;
		float fx, fy; // the exact position, a caught mouse only reports its movement
		bool inside, minimap;
		bool up, down, west, east; // scroll keys
		bool dragging;
		int drag_x, drag_y;
	} input;
	struct {
		int screen, ticks;
		int video; // number of the running video
		bool replay; // the intro has been chosen in the menu
		int last_act, last_video; // the last ones of the campaign plus 1, they are not repeated
		int count, pressed, fade;
		button_t button[BUTTONS_MAX];
		command_t command[COMMANDS_MAX];
		int controls, held; // the slider which is dragged
		control_t control[CONTROLS_MAX];
		int scroll, scrolled; // height of a moving text and the tick when it started
		bool credits; // the last words of a campaign are followed by the credits
		int page; // of the list of hotkeys
		bool direct; // a dialog has been opened by a hotkey and not from a menu
	} ui;
	struct { // runs when nobody touches the main menu
		bool active;
		int idle; // ticks without any input
		int next; // maps and the intro take turns
	} demo;
	struct { int unit[SELECT_MAX], age; } group[GROUPS_MAX]; // the last selections, index + 1 of their units or 0
	int group_age;
	int mark[3][2]; // places of the map which are remembered with the function keys
	smk_t smk;
	settings_t settings, before; // the latter is restored by the cancel button of a dialog
	int act_colors[2]; // palette entries of the text of an act
	struct {
		int last, played; // the sound which has been started last and the number of them
		int unit, clicks; // a unit which is selected again and again gets angry
		int help; // tick of the next possible call for help
		bool mute;
	} sound;
	int mission; // of the campaign, starting with 0
	int secrets; // cheats which last longer than a mission
	int score; // of the finished missions
	struct {
		bool won, cheated, campaign;
		int score, players;
		struct { char name[80]; int number, value[STATS]; } player[NET_PLAYERS]; // the own one is the first
		int most[STATS]; // the highest values
	} stats;
	struct {
		int width, height, race;
		int era; // look of the map: forest, winter or wasteland
		bool army; // the player started with units, so losing all of them is a defeat
		int tiles; // first resource of the tileset
		uint16_t map[MAP_MAX * MAP_MAX]; // kind of terrain, as stored in the map
		uint16_t look[MAP_MAX * MAP_MAX]; // megatile which is drawn
		int forest, rocks; // first megatiles with trees and with rocks
		uint16_t occupied[MAP_MAX * MAP_MAX]; // index of the unit + 1
		uint8_t explored[MAP_MAX * MAP_MAX], visible[MAP_MAX * MAP_MAX];
		uint8_t seen[MAP_MAX * MAP_MAX]; // what every player of a match has explored, one bit for each
		uint64_t seed; // of the random numbers of the simulation
		uint32_t allowed[PLAYERS]; // what can be built and trained
		uint32_t upgrades_allowed[PLAYERS], spells_allowed[PLAYERS];
		uint64_t researched[PLAYERS]; // one bit for each upgrade
		bool over; // the match is decided
		int units;
		unit_t unit[UNITS_MAX];
		missile_t missile[MISSILES_MAX];
		blast_t blast[MISSILES_MAX];
		effect_t effect[EFFECTS_MAX];
		trap_t rune[RUNES_MAX];
		uint32_t spells[PLAYERS]; // which ones a player knows
		int unused[4]; // the walls of older saves had hit points
		bool rescue[16]; // the units of these players wait to be rescued
		bool ally[16], rebel[16]; // allies fight against the computers, rebels against everybody
		int goal, needed, arrived, heroes, freed; // of the mission, and what has been done for it
		uint8_t wall_damage[MAP_MAX * MAP_MAX]; // cracks, see WALL_CRACKS
		int selected, select[SELECT_MAX];
		int page, place, targeting, spell, dialog; // state of the command buttons
		int question; // texts of the question which is asked
		int gold[PLAYERS], lumber[PLAYERS], oil[PLAYERS];
		int player; // the human player
		int roster; // one bit for each player who appears in the statistics
		uint8_t nation[PLAYERS]; // humans or orcs
		int stat[PLAYERS][STATS], points[PLAYERS]; // units and buildings only count the lost ones here
		int score; // of the missions before this one
		bool cheated;
		computer_t computer[PLAYERS];
		int cam_x, cam_y;
		int tick;
		int mark_x, mark_y, mark_ticks; // where the last order went to
		int target, target_ticks; // or the unit which it went to
		int cheats;
		bool typing; // a message is being typed
		char typed[CHAT_TEXT];
		int message_ticks;
		char message[96];
		// older saves end here
		plan_t plan[UNITS_MAX];
		uint8_t houses[PLAYERS]; // of the computers a second ago
		uint16_t pace[PLAYERS]; // position of the list with the pace of the buildings
		// saves before version 4 end here
		uint8_t allied[PLAYERS]; // whom a player of a match does not attack, one bit for each
		uint8_t people, shared, gone, fallen; // one bit for each human player of a match: all, who shares a victory, who has left or lost
		uint8_t speed; // of the match
		char names[NET_PLAYERS][NET_NAME];
	} game;
	struct {
		struct { char text[NET_NAME + 3 + CHAT_TEXT]; uint64_t until; } line[CHAT_LINES];
		int next;
		uint8_t mask; // who gets the own messages
	} chat;
	struct { uint8_t slot[NET_PLAYERS], on[NET_PLAYERS], shared; int count; } choice; // the check boxes of the windows for allies and messages
	struct {
		bool active, host, started, initialized;
		bool custom; // not a match but an own scenario against the computer, it shares the settings
		NET_Server *server;
		peer_t peer[NET_PLAYERS]; // the clients of the host, a client only uses the first one for the host
		int peers;
		int players, slot; // wanted players and the own one
		int humans; // one bit for every slot which takes part
		int side[NET_PLAYERS]; // humans or orcs, -1 as the map says
		int wanted; // own side from the command line
		int automatic; // the host of the command line starts as soon as this many players are there
		int seat; // own row of the lobby
		int computers; // slots which the computer plays
		char names[NET_PLAYERS][NET_NAME]; // of the players of each slot
		int saved; // number of the saved match + 1 which the lobby of the host is going to continue
		bool loaded; // the match is a saved one
		bool open; // the game can be found in the local network
		bool cheats; // they are allowed in the match
		bool watching; // the host has lost but the match needs its computer
		uint8_t round; // tells the orders of a match from those before it was started again
		int first; // turn with which the match has been started or loaded
		uint64_t waiting; // since when the orders of others are missing
		seat_t seats[NET_PLAYERS];
		rules_t rules;
		int scenario; // built in map or -1 for a file
		int starts, width; // of the map
		char name[NET_NAME];
		bool answered; // the client knows the lobby
		NET_DatagramSocket *lan; // the host answers searches with it, a searching computer sends them
		found_t found[NET_FOUND];
		int games;
		uint64_t searched;
		int speed;
		char map[MAP_NAME]; // name of a map which is a file
		int outgoing; // orders which wait to be sent
		action_t out[NET_ACTIONS * 2];
		turn_t turn[NET_RING];
		struct { int number, mask, count[NET_PLAYERS]; uint64_t hash[NET_PLAYERS]; action_t action[NET_PLAYERS][NET_ACTIONS]; } pending[NET_RING]; // the host collects here
		int turns; // turns which have been executed
	} net;
	struct { // menus of the multiplayer
		char name[NET_NAME], address[64];
		char notice[160]; // a message which has to be confirmed
		int method, call, chosen, open, scroll; // open is the drop down list which is shown
		bool scenarios; // the dialog which chooses a map
		int type, pick, players, size; // its filters and selection, own maps follow the built in ones, -1 is none
		int scenario; // which has been played last, -1 is the file
		blob_t file; char file_name[MAP_NAME]; // the chosen own map
		mapfile_t *maps; int map_count; // all which have been found
		int spots, pressed;
		struct { int x, y, h, max, page, grab; bool held; } bar; // the scroll bar of the visible list
		spot_t spot[SPOTS_MAX];
	} mp;
	struct { // windows for saving and loading
		int count, chosen; // the chosen entry of the list or -1
		struct { int slot, players, width; int64_t time; char name[SAVE_NAME]; } list[SAVE_SLOTS]; // players and size of a match
		char name[SAVE_NAME]; // the text field
		bool fresh; // the name has been filled in, typing replaces it
		int question, back; // what has to be confirmed and the dialog which is shown again
	} saves;
	archive_t data[ARC_COUNT];
} state;


//==[[ Helper Routines ]]===============================================================================================

// set the error message and invoke the error handler
[[noreturn]] static void fail(const char *fmt, ...) {
	va_list va;
	va_start(va, fmt);
	vsnprintf(state.core.message, sizeof(state.core.message), fmt, va);
	va_end(va);
	longjmp(state.core.error, 1);
}

// read little endian values, outside of the block everything is zero
static uint32_t rd8(const blob_t b, const size_t p) { return p < b.size ? b.data[p] : 0; }
static uint32_t rd16(const blob_t b, const size_t p) { return rd8(b, p) | (rd8(b, p + 1) << 8); }
static uint32_t rd32(const blob_t b, const size_t p) { return rd16(b, p) | (rd16(b, p + 2) << 16); }
static int rds16(const blob_t b, const size_t p) { return (int16_t)rd16(b, p); }

static int clampi(const int v, const int a, const int b) { return v < a ? a : v > b ? b : v; }


//==[[ Resource Routines ]]=============================================================================================

// load a file from the directory of the game data
static blob_t load_file(const char *name) {
	char path[2048]; size_t size = 0;
	SDL_snprintf(path, sizeof(path), "%s/%s", state.core.root, name);
	void *data = SDL_LoadFile(path, &size);
	return (blob_t){ data, data ? size : 0 };
}

// check if the game data is inside of this directory or one of its subdirectories
static bool find_root(const char *path) {
	static const char *subs[] = { "", "/DATA", "/DEMODATA" };
	for (int i = 0; i < (int)SDL_arraysize(subs); i++) {
		char name[2048];
		SDL_snprintf(state.core.root, sizeof(state.core.root), "%s%s", path, subs[i]);
		SDL_snprintf(name, sizeof(name), "%s/%s", state.core.root, ARCHIVES[ARC_MAIN]);
		if (SDL_GetPathInfo(name, nullptr)) return true;
	}
	return false;
}

// locate the game data and open all archives, an explicit path wins
static void open_archives(const char *path) {
	const char *base = SDL_GetBasePath();
	char *pref = SDL_GetPrefPath("echoes", "war2");
	const char *roots[] = { ".", "data", base, pref }; // searched in this order
	bool found = path && find_root(path);
	for (int i = 0; i < (int)SDL_arraysize(roots) && !found && !path; i++) found = roots[i] && find_root(roots[i]);
	SDL_free(pref);
	if (!found) fail("Could not find %s in %s", ARCHIVES[ARC_MAIN], path ? path : "the current directory, ./data, next to the program or in the preferences directory");

	for (int i = 0; i < ARC_COUNT; i++) {
		archive_t *a = &state.data[i];
		// the full version has its sound effects in SFXDAT.SUD, its SNDDAT.WAR is the speech of the CD
		if (i == ARC_SPEECH && ids != &IDS_FULL) continue;
		if (i == ARC_SND) a->file = load_file("SFXDAT.SUD");
		if (!a->file.data) a->file = load_file(ARCHIVES[i]);
		if (!a->file.data && (i == ARC_SND || i == ARC_MUD || i == ARC_SPEECH)) continue; // the game works without them
		if (!a->file.data) fail("Could not load %s/%s", state.core.root, ARCHIVES[i]);
		a->count = (int)rd16(a->file, 4);
		const uint32_t magic = rd32(a->file, 0); // shareware and full version
		if ((magic != 0x18 && magic != 0x19) || a->count > RES_MAX) fail("%s has an unknown format", ARCHIVES[i]);
		if (i == ARC_MAIN && magic == 0x19) ids = &IDS_FULL;
	}
}

// return a resource and decompress it on the first access, missing entries are empty
static blob_t res(const int archive, const int id) {
	archive_t *a = &state.data[archive];
	if (id < 0 || id >= a->count) fail("Resource %d of %s does not exist", id, ARCHIVES[archive]);
	if (a->entry[id].data) return a->entry[id];
	const blob_t f = a->file;
	size_t p = rd32(f, 8 + id * 4);
	if (p == 0xffffffff) return (blob_t){};
	// the shareware version has only a single byte left of the removed entries, they are treated as missing
	size_t end = f.size;
	for (int i = id + 1; i < a->count; i++) {
		const uint32_t next = rd32(f, 8 + i * 4);
		if (next != 0xffffffff) { end = next; break; }
	}
	if (p > end || end > f.size) fail("Resource %d of %s is damaged", id, ARCHIVES[archive]);
	if (end - p < 4) return (blob_t){};
	const uint32_t head = rd32(f, p);
	const size_t size = head & 0xffffff;
	p += 4;
	if (!(head >> 24)) return a->entry[id] = (blob_t){ f.data + p, size < f.size - p ? size : f.size - p };

	// LZSS with a 4 KiB window addressed by absolute positions
	uint8_t *out = SDL_calloc(1, size + 1), window[4096] = {};
	if (!out) fail("Out of memory");
	size_t n = 0;
	while (n < size && p < f.size) {
		const uint32_t flags = rd8(f, p++);
		for (int bit = 0; bit < 8 && n < size; bit++) {
			if (flags & (1u << bit)) {
				window[n & 4095] = out[n] = (uint8_t)rd8(f, p++); n++;
			} else {
				const uint32_t w = rd16(f, p); p += 2;
				for (uint32_t i = 0; i < (w >> 12) + 3 && n < size; i++, n++) window[n & 4095] = out[n] = window[(w + i) & 4095];
			}
		}
	}
	return a->entry[id] = (blob_t){ out, size };
}

// release all archives
static void close_archives(void) {
	for (int k = 0; k < ARC_COUNT; k++) {
		archive_t *a = &state.data[k];
		for (int i = 0; i < a->count && i < RES_MAX; i++) {
			// uncompressed resources are part of the archive
			const uint8_t *data = a->entry[i].data;
			if (data && (data < a->file.data || data >= a->file.data + a->file.size)) SDL_free((void *)data);
		}
		SDL_free((void *)a->file.data);
	}
}


//==[[ Smacker Routines ]]==============================================================================================

// read bits, behind the end of the data everything is zero
static uint32_t get_bits(bits_t *b, const int count) {
	uint32_t value = 0;
	for (int i = 0; i < count; i++, b->pos++) {
		if ((b->pos >> 3) < b->size) value |= (uint32_t)((b->data[b->pos >> 3] >> (b->pos & 7)) & 1) << i;
	}
	return value;
}

// read a tree of 8 bit values
static void build_tree8(tree8_t *t, bits_t *b) {
	if (t->count >= (int)SDL_arraysize(t->node)) fail("Damaged video");
	const int i = t->count++;
	if (!get_bits(b, 1)) { t->node[i] = get_bits(b, 8); return; }
	build_tree8(t, b);
	t->node[i] = SMK_NODE | (uint32_t)t->count;
	build_tree8(t, b);
}

static int decode_tree8(const tree8_t *t, bits_t *b) {
	int i = 0;
	while (t->node[i] & SMK_NODE) i = get_bits(b, 1) ? (int)(t->node[i] & ~SMK_NODE) : i + 1;
	return (int)t->node[i];
}

// read a tree of 16 bit values, their bytes are compressed with two smaller trees
static void build_tree16(tree16_t *t, bits_t *b, const tree8_t *low, const tree8_t *high, const uint32_t *escape) {
	if (t->count >= t->capacity) fail("Damaged video");
	const int i = t->count++;
	if (!get_bits(b, 1)) {
		uint32_t value = (uint32_t)decode_tree8(low, b);
		value |= (uint32_t)decode_tree8(high, b) << 8;
		for (int k = 0; k < 3; k++) if (value == escape[k]) { t->last[k] = i; value = 0; break; }
		t->node[i] = value;
		return;
	}
	build_tree16(t, b, low, high, escape);
	t->node[i] = SMK_NODE | (uint32_t)t->count;
	build_tree16(t, b, low, high, escape);
}

static void load_tree16(tree16_t *t, bits_t *b, const uint32_t size) {
	t->capacity = (int)(size / 4) + 16;
	if (size > 1 << 22 || !(t->node = SDL_calloc((size_t)t->capacity + 3, sizeof(uint32_t)))) fail("Out of memory");
	t->count = 0;
	t->last[0] = t->last[1] = t->last[2] = -1;
	if (get_bits(b, 1)) {
		tree8_t part[2] = {};
		for (int k = 0; k < 2; k++) {
			if (get_bits(b, 1)) { build_tree8(&part[k], b); get_bits(b, 1); } else part[k].count = 1;
		}
		uint32_t escape[3];
		for (int k = 0; k < 3; k++) escape[k] = get_bits(b, 16);
		build_tree16(t, b, &part[0], &part[1], escape);
		get_bits(b, 1);
	} else t->count = 1;
	for (int k = 0; k < 3; k++) if (t->last[k] < 0) t->last[k] = t->count++;
}

static uint32_t decode_tree16(tree16_t *t, bits_t *b) {
	int i = 0;
	while (t->node[i] & SMK_NODE) i = get_bits(b, 1) ? (int)(t->node[i] & ~SMK_NODE) : i + 1;
	const uint32_t value = t->node[i];
	if (value != t->node[t->last[0]]) {
		t->node[t->last[2]] = t->node[t->last[1]];
		t->node[t->last[1]] = t->node[t->last[0]];
		t->node[t->last[0]] = value;
	}
	return value;
}

// stop the running video
static void stop_video(void) {
	for (int i = 0; i < TREE_COUNT; i++) SDL_free(state.smk.tree[i].node);
	SDL_free(state.smk.image);
	state.smk = (smk_t){};
	if (state.audio.stream) SDL_ClearAudioStream(state.audio.stream);
}

// start to play a Smacker video
static bool open_smk(const blob_t f) {
	stop_video();
	if (f.size < 104 || memcmp(f.data, "SMK2", 4)) return false;
	smk_t *m = &state.smk;
	m->file = f;
	m->width = (int)rd32(f, 4); m->height = (int)rd32(f, 8); m->frames = (int)rd32(f, 12);
	if (m->width < 4 || m->height < 4 || m->width > VIDEO_WIDTH || m->height > VIDEO_HEIGHT || m->frames < 1 || m->frames > 100000) return false;
	const int rate = (int32_t)rd32(f, 16);
	m->frame_time = rate > 0 ? (uint64_t)rate * 1000000 : rate < 0 ? (uint64_t)-(int64_t)rate * 10000 : 100000000;
	m->audio_rate = rd32(f, 72);
	const int entries = m->frames + (rd32(f, 20) & 1); // an optional ring frame follows the last one
	const size_t trees = rd32(f, 52), start = 104 + (size_t)entries * 5;
	if (start + trees > f.size) return false;
	m->sizes = f.data + 104;
	m->types = m->sizes + (size_t)entries * 4;
	m->pos = start + trees;
	if (!(m->image = SDL_calloc((size_t)m->width, (size_t)m->height))) fail("Out of memory");
	bits_t b = { .data = f.data + start, .size = trees };
	for (int i = 0; i < TREE_COUNT; i++) load_tree16(&m->tree[i], &b, rd32(f, 56 + i * 4));
	if (state.audio.stream && (m->audio_rate & 0x40000000)) {
		const SDL_AudioSpec spec = { .format = SDL_AUDIO_S16, .freq = (int)(m->audio_rate & 0xffffff), .channels = m->audio_rate & 0x10000000 ? 2 : 1 };
		SDL_SetAudioStreamFormat(state.audio.stream, &spec, nullptr);
	}
	m->next = SDL_GetTicksNS();
	return true;
}

// decode a changed palette, entries can be copied from the previous one
static void smk_palette(const blob_t b) {
	uint8_t old[256][3];
	memcpy(old, state.smk.palette, sizeof(old));
	size_t p = 0;
	for (int i = 0; i < 256 && p < b.size;) {
		const uint32_t code = rd8(b, p++);
		if (code & 0x80) i += (int)(code & 0x7f) + 1;
		else if (code & 0x40) {
			int from = (int)rd8(b, p++);
			for (int n = (int)(code & 0x3f) + 1; n && i < 256 && from < 256; n--) memcpy(state.smk.palette[i++], old[from++], 3);
		} else {
			const uint32_t color[3] = { code & 0x3f, rd8(b, p) & 0x3f, rd8(b, p + 1) & 0x3f };
			p += 2;
			for (int k = 0; k < 3; k++) state.smk.palette[i][k] = (uint8_t)((color[k] << 2) | (color[k] >> 4));
			i++;
		}
	}
}

// decode the sound of one frame and add it to the audio stream
static void smk_audio(const blob_t chunk) {
	const uint32_t flags = state.smk.audio_rate;
	if (!(flags & 0x80000000)) { if (state.audio.stream) SDL_PutAudioStreamData(state.audio.stream, chunk.data, (int)chunk.size); return; }
	const size_t unpacked = rd32(chunk, 0);
	if (chunk.size < 5 || unpacked > 1 << 22) return;
	bits_t b = { .data = chunk.data + 4, .size = chunk.size - 4 };
	if (!get_bits(&b, 1)) return;
	const int stereo = (int)get_bits(&b, 1), wide = (int)get_bits(&b, 1);
	tree8_t tree[4] = {};
	for (int i = 0; i < 1 << (stereo + wide); i++) { get_bits(&b, 1); build_tree8(&tree[i], &b); get_bits(&b, 1); }
	const size_t count = unpacked >> wide;
	int16_t *out = SDL_malloc((count + 2) * sizeof(int16_t));
	if (!out) fail("Out of memory");
	uint32_t value[2] = {};
	for (int c = stereo; c >= 0; c--) {
		value[c] = get_bits(&b, wide ? 16 : 8);
		if (wide) value[c] = ((value[c] & 0xff) << 8) | (value[c] >> 8);
	}
	for (size_t i = 0; i < count; i++) {
		const int c = (int)i & stereo;
		if (i > (size_t)stereo) {
			uint32_t delta = (uint32_t)decode_tree8(&tree[c << wide], &b);
			if (wide) delta |= (uint32_t)decode_tree8(&tree[(c << 1) + 1], &b) << 8;
			value[c] = (value[c] + delta) & (wide ? 0xffff : 0xff);
		}
		out[i] = wide ? (int16_t)value[c] : (int16_t)(((int)value[c] - 128) * 256);
	}
	if (state.audio.stream) SDL_PutAudioStreamData(state.audio.stream, out, (int)(count * sizeof(int16_t)));
	SDL_free(out);
}

// decode the picture of one frame, it is made of blocks of 4x4 pixels
static void smk_image(const blob_t data) {
	static const uint16_t longer[5] = { 128, 256, 512, 1024, 2048 };
	smk_t *m = &state.smk;
	bits_t b = { .data = data.data, .size = data.size };
	for (int i = 0; i < TREE_COUNT; i++) for (int k = 0; k < 3; k++) m->tree[i].node[m->tree[i].last[k]] = 0;
	const int columns = m->width / 4, blocks = columns * (m->height / 4);
	for (int block = 0; block < blocks;) {
		const uint32_t type = decode_tree16(&m->tree[TREE_TYPE], &b);
		const int code = (int)(type >> 2) & 0x3f;
		for (int run = code < 59 ? code + 1 : longer[code - 59]; run && block < blocks; run--, block++) {
			uint8_t *out = m->image + (block / columns) * 4 * m->width + (block % columns) * 4;
			switch (type & 3) {
				case 0: { // two colors
					const uint32_t colors = decode_tree16(&m->tree[TREE_MCLR], &b);
					uint32_t map = decode_tree16(&m->tree[TREE_MMAP], &b);
					for (int y = 0; y < 4; y++, out += m->width) for (int x = 0; x < 4; x++, map >>= 1) out[x] = (uint8_t)(map & 1 ? colors >> 8 : colors);
					break;
				}
				case 1: // all pixels
					for (int y = 0; y < 4; y++, out += m->width) {
						const uint32_t right = decode_tree16(&m->tree[TREE_FULL], &b), left = decode_tree16(&m->tree[TREE_FULL], &b);
						out[0] = (uint8_t)left; out[1] = (uint8_t)(left >> 8); out[2] = (uint8_t)right; out[3] = (uint8_t)(right >> 8);
					}
					break;
				case 2: break; // unchanged
				case 3: // one color
					for (int y = 0; y < 4; y++, out += m->width) memset(out, (int)(type >> 8), 4);
					break;
			}
		}
	}
}

// decode the next frame
static bool next_frame(void) {
	smk_t *m = &state.smk;
	if (!m->image || m->frame >= m->frames) return false;
	const size_t size = rd32((blob_t){ m->sizes, (size_t)m->frames * 4 }, (size_t)m->frame * 4) & ~3u;
	if (m->pos + size > m->file.size) return false;
	const blob_t f = { m->file.data + m->pos, size };
	const uint32_t type = m->types[m->frame];
	size_t p = 0;
	if (type & 1) {
		const size_t length = (size_t)rd8(f, 0) * 4;
		if (!length || length > f.size) return false;
		smk_palette((blob_t){ f.data + 1, length - 1 });
		p = length;
	}
	for (int track = 0; track < 7; track++) {
		if (!(type & (2u << track))) continue;
		const size_t length = rd32(f, p);
		if (length < 4 || p + length > f.size) return false;
		if (!track) smk_audio((blob_t){ f.data + p + 4, length - 4 });
		p += length;
	}
	smk_image((blob_t){ f.data + p, f.size - p });
	m->pos += size;
	m->frame++;
	return true;
}


//==[[ Music Routines ]]================================================================================================

// instruments of the FM synthesizer: an index of patch, bank and offset, then for each a length, a transpose value and
// the registers 0x20, 0x40, 0x60, 0x80, 0xe0 of the modulator, 0xc0 and the same five registers of the carrier
static const uint8_t *find_timbre(const int patch, const int bank) {
	const blob_t b = state.music.bank;
	for (size_t p = 0; p + 6 <= b.size && rd8(b, p) != 0xff; p += 6) {
		const size_t offset = rd32(b, p + 2);
		if ((int)rd8(b, p) == patch && (int)rd8(b, p + 1) == bank && offset + 14 <= b.size) return b.data + offset;
	}
	return nullptr;
}

// the FM instruments of the original sound driver (DRIVERS/WARCRAFT.AD), the archives only hold the songs
static const uint8_t INSTRUMENTS[] = {
	0x00, 0x00, 0x40, 0x04, 0x00, 0x00, 0x01, 0x00, 0x4e, 0x04, 0x00, 0x00, 0x02, 0x00, 0x5c, 0x04, 0x00, 0x00, 0x03, 0x00,
	0x6a, 0x04, 0x00, 0x00, 0x04, 0x00, 0x78, 0x04, 0x00, 0x00, 0x05, 0x00, 0x86, 0x04, 0x00, 0x00, 0x06, 0x00, 0x94, 0x04,
	0x00, 0x00, 0x07, 0x00, 0xa2, 0x04, 0x00, 0x00, 0x08, 0x00, 0xb0, 0x04, 0x00, 0x00, 0x09, 0x00, 0xbe, 0x04, 0x00, 0x00,
	0x0a, 0x00, 0xcc, 0x04, 0x00, 0x00, 0x0b, 0x00, 0xda, 0x04, 0x00, 0x00, 0x0c, 0x00, 0xe8, 0x04, 0x00, 0x00, 0x0d, 0x00,
	0xf6, 0x04, 0x00, 0x00, 0x0e, 0x00, 0x04, 0x05, 0x00, 0x00, 0x0f, 0x00, 0x12, 0x05, 0x00, 0x00, 0x10, 0x00, 0x20, 0x05,
	0x00, 0x00, 0x11, 0x00, 0x2e, 0x05, 0x00, 0x00, 0x12, 0x00, 0x3c, 0x05, 0x00, 0x00, 0x13, 0x00, 0x4a, 0x05, 0x00, 0x00,
	0x14, 0x00, 0x58, 0x05, 0x00, 0x00, 0x15, 0x00, 0x66, 0x05, 0x00, 0x00, 0x16, 0x00, 0x74, 0x05, 0x00, 0x00, 0x17, 0x00,
	0x82, 0x05, 0x00, 0x00, 0x18, 0x00, 0x90, 0x05, 0x00, 0x00, 0x19, 0x00, 0x9e, 0x05, 0x00, 0x00, 0x1a, 0x00, 0xac, 0x05,
	0x00, 0x00, 0x1b, 0x00, 0xba, 0x05, 0x00, 0x00, 0x1c, 0x00, 0xc8, 0x05, 0x00, 0x00, 0x1d, 0x00, 0xd6, 0x05, 0x00, 0x00,
	0x1e, 0x00, 0xe4, 0x05, 0x00, 0x00, 0x1f, 0x00, 0xf2, 0x05, 0x00, 0x00, 0x20, 0x00, 0x00, 0x06, 0x00, 0x00, 0x21, 0x00,
	0x0e, 0x06, 0x00, 0x00, 0x22, 0x00, 0x1c, 0x06, 0x00, 0x00, 0x23, 0x00, 0x2a, 0x06, 0x00, 0x00, 0x24, 0x00, 0x38, 0x06,
	0x00, 0x00, 0x25, 0x00, 0x46, 0x06, 0x00, 0x00, 0x26, 0x00, 0x54, 0x06, 0x00, 0x00, 0x27, 0x00, 0x62, 0x06, 0x00, 0x00,
	0x28, 0x00, 0x70, 0x06, 0x00, 0x00, 0x29, 0x00, 0x7e, 0x06, 0x00, 0x00, 0x2a, 0x00, 0x8c, 0x06, 0x00, 0x00, 0x2b, 0x00,
	0x9a, 0x06, 0x00, 0x00, 0x2c, 0x00, 0xa8, 0x06, 0x00, 0x00, 0x2d, 0x00, 0xb6, 0x06, 0x00, 0x00, 0x2e, 0x00, 0xc4, 0x06,
	0x00, 0x00, 0x2f, 0x00, 0xd2, 0x06, 0x00, 0x00, 0x30, 0x00, 0xe0, 0x06, 0x00, 0x00, 0x31, 0x00, 0xee, 0x06, 0x00, 0x00,
	0x32, 0x00, 0xfc, 0x06, 0x00, 0x00, 0x33, 0x00, 0x0a, 0x07, 0x00, 0x00, 0x34, 0x00, 0x18, 0x07, 0x00, 0x00, 0x35, 0x00,
	0x26, 0x07, 0x00, 0x00, 0x36, 0x00, 0x34, 0x07, 0x00, 0x00, 0x37, 0x00, 0x42, 0x07, 0x00, 0x00, 0x38, 0x00, 0x50, 0x07,
	0x00, 0x00, 0x39, 0x00, 0x5e, 0x07, 0x00, 0x00, 0x3a, 0x00, 0x6c, 0x07, 0x00, 0x00, 0x3b, 0x00, 0x7a, 0x07, 0x00, 0x00,
	0x3c, 0x00, 0x88, 0x07, 0x00, 0x00, 0x3d, 0x00, 0x96, 0x07, 0x00, 0x00, 0x3e, 0x00, 0xa4, 0x07, 0x00, 0x00, 0x3f, 0x00,
	0xb2, 0x07, 0x00, 0x00, 0x40, 0x00, 0xc0, 0x07, 0x00, 0x00, 0x41, 0x00, 0xce, 0x07, 0x00, 0x00, 0x42, 0x00, 0xdc, 0x07,
	0x00, 0x00, 0x43, 0x00, 0xea, 0x07, 0x00, 0x00, 0x44, 0x00, 0xf8, 0x07, 0x00, 0x00, 0x45, 0x00, 0x06, 0x08, 0x00, 0x00,
	0x46, 0x00, 0x14, 0x08, 0x00, 0x00, 0x47, 0x00, 0x22, 0x08, 0x00, 0x00, 0x48, 0x00, 0x30, 0x08, 0x00, 0x00, 0x49, 0x00,
	0x3e, 0x08, 0x00, 0x00, 0x4a, 0x00, 0x4c, 0x08, 0x00, 0x00, 0x4b, 0x00, 0x5a, 0x08, 0x00, 0x00, 0x4c, 0x00, 0x68, 0x08,
	0x00, 0x00, 0x4d, 0x00, 0x76, 0x08, 0x00, 0x00, 0x4e, 0x00, 0x84, 0x08, 0x00, 0x00, 0x4f, 0x00, 0x92, 0x08, 0x00, 0x00,
	0x50, 0x00, 0xa0, 0x08, 0x00, 0x00, 0x51, 0x00, 0xae, 0x08, 0x00, 0x00, 0x52, 0x00, 0xbc, 0x08, 0x00, 0x00, 0x53, 0x00,
	0xca, 0x08, 0x00, 0x00, 0x54, 0x00, 0xd8, 0x08, 0x00, 0x00, 0x55, 0x00, 0xe6, 0x08, 0x00, 0x00, 0x56, 0x00, 0xf4, 0x08,
	0x00, 0x00, 0x57, 0x00, 0x02, 0x09, 0x00, 0x00, 0x58, 0x00, 0x10, 0x09, 0x00, 0x00, 0x59, 0x00, 0x1e, 0x09, 0x00, 0x00,
	0x5a, 0x00, 0x2c, 0x09, 0x00, 0x00, 0x5b, 0x00, 0x3a, 0x09, 0x00, 0x00, 0x5c, 0x00, 0x48, 0x09, 0x00, 0x00, 0x5d, 0x00,
	0x56, 0x09, 0x00, 0x00, 0x5e, 0x00, 0x64, 0x09, 0x00, 0x00, 0x5f, 0x00, 0x72, 0x09, 0x00, 0x00, 0x60, 0x00, 0x80, 0x09,
	0x00, 0x00, 0x61, 0x00, 0x8e, 0x09, 0x00, 0x00, 0x62, 0x00, 0x9c, 0x09, 0x00, 0x00, 0x63, 0x00, 0xaa, 0x09, 0x00, 0x00,
	0x64, 0x00, 0xb8, 0x09, 0x00, 0x00, 0x65, 0x00, 0xc6, 0x09, 0x00, 0x00, 0x66, 0x00, 0xd4, 0x09, 0x00, 0x00, 0x67, 0x00,
	0xe2, 0x09, 0x00, 0x00, 0x68, 0x00, 0xf0, 0x09, 0x00, 0x00, 0x69, 0x00, 0xfe, 0x09, 0x00, 0x00, 0x6a, 0x00, 0x0c, 0x0a,
	0x00, 0x00, 0x6b, 0x00, 0x1a, 0x0a, 0x00, 0x00, 0x6c, 0x00, 0x28, 0x0a, 0x00, 0x00, 0x6d, 0x00, 0x36, 0x0a, 0x00, 0x00,
	0x6e, 0x00, 0x44, 0x0a, 0x00, 0x00, 0x6f, 0x00, 0x52, 0x0a, 0x00, 0x00, 0x70, 0x00, 0x60, 0x0a, 0x00, 0x00, 0x71, 0x00,
	0x6e, 0x0a, 0x00, 0x00, 0x72, 0x00, 0x7c, 0x0a, 0x00, 0x00, 0x73, 0x00, 0x8a, 0x0a, 0x00, 0x00, 0x74, 0x00, 0x98, 0x0a,
	0x00, 0x00, 0x75, 0x00, 0xa6, 0x0a, 0x00, 0x00, 0x76, 0x00, 0xb4, 0x0a, 0x00, 0x00, 0x77, 0x00, 0xc2, 0x0a, 0x00, 0x00,
	0x78, 0x00, 0xd0, 0x0a, 0x00, 0x00, 0x79, 0x00, 0xde, 0x0a, 0x00, 0x00, 0x7a, 0x00, 0xec, 0x0a, 0x00, 0x00, 0x7b, 0x00,
	0xfa, 0x0a, 0x00, 0x00, 0x7c, 0x00, 0x08, 0x0b, 0x00, 0x00, 0x7d, 0x00, 0x16, 0x0b, 0x00, 0x00, 0x7e, 0x00, 0x24, 0x0b,
	0x00, 0x00, 0x7f, 0x00, 0x32, 0x0b, 0x00, 0x00, 0x23, 0x7f, 0x40, 0x0b, 0x00, 0x00, 0x24, 0x7f, 0x4e, 0x0b, 0x00, 0x00,
	0x25, 0x7f, 0x5c, 0x0b, 0x00, 0x00, 0x26, 0x7f, 0x6a, 0x0b, 0x00, 0x00, 0x27, 0x7f, 0x78, 0x0b, 0x00, 0x00, 0x28, 0x7f,
	0x86, 0x0b, 0x00, 0x00, 0x29, 0x7f, 0x94, 0x0b, 0x00, 0x00, 0x2a, 0x7f, 0xa2, 0x0b, 0x00, 0x00, 0x2b, 0x7f, 0xb0, 0x0b,
	0x00, 0x00, 0x2c, 0x7f, 0xbe, 0x0b, 0x00, 0x00, 0x2d, 0x7f, 0xcc, 0x0b, 0x00, 0x00, 0x2e, 0x7f, 0xda, 0x0b, 0x00, 0x00,
	0x2f, 0x7f, 0xe8, 0x0b, 0x00, 0x00, 0x30, 0x7f, 0xf6, 0x0b, 0x00, 0x00, 0x31, 0x7f, 0x04, 0x0c, 0x00, 0x00, 0x32, 0x7f,
	0x12, 0x0c, 0x00, 0x00, 0x33, 0x7f, 0x20, 0x0c, 0x00, 0x00, 0x34, 0x7f, 0x2e, 0x0c, 0x00, 0x00, 0x35, 0x7f, 0x3c, 0x0c,
	0x00, 0x00, 0x36, 0x7f, 0x4a, 0x0c, 0x00, 0x00, 0x37, 0x7f, 0x58, 0x0c, 0x00, 0x00, 0x38, 0x7f, 0x66, 0x0c, 0x00, 0x00,
	0x39, 0x7f, 0x74, 0x0c, 0x00, 0x00, 0x3a, 0x7f, 0x82, 0x0c, 0x00, 0x00, 0x3b, 0x7f, 0x90, 0x0c, 0x00, 0x00, 0x3c, 0x7f,
	0x9e, 0x0c, 0x00, 0x00, 0x3d, 0x7f, 0xac, 0x0c, 0x00, 0x00, 0x3e, 0x7f, 0xba, 0x0c, 0x00, 0x00, 0x3f, 0x7f, 0xc8, 0x0c,
	0x00, 0x00, 0x40, 0x7f, 0xd6, 0x0c, 0x00, 0x00, 0x41, 0x7f, 0xe4, 0x0c, 0x00, 0x00, 0x42, 0x7f, 0xf2, 0x0c, 0x00, 0x00,
	0x43, 0x7f, 0x00, 0x0d, 0x00, 0x00, 0x44, 0x7f, 0x0e, 0x0d, 0x00, 0x00, 0x45, 0x7f, 0x1c, 0x0d, 0x00, 0x00, 0x46, 0x7f,
	0x2a, 0x0d, 0x00, 0x00, 0x47, 0x7f, 0x38, 0x0d, 0x00, 0x00, 0x48, 0x7f, 0x46, 0x0d, 0x00, 0x00, 0x49, 0x7f, 0x54, 0x0d,
	0x00, 0x00, 0x4a, 0x7f, 0x62, 0x0d, 0x00, 0x00, 0x4b, 0x7f, 0x70, 0x0d, 0x00, 0x00, 0x4c, 0x7f, 0x7e, 0x0d, 0x00, 0x00,
	0x4d, 0x7f, 0x8c, 0x0d, 0x00, 0x00, 0x4e, 0x7f, 0x9a, 0x0d, 0x00, 0x00, 0x4f, 0x7f, 0xa8, 0x0d, 0x00, 0x00, 0x50, 0x7f,
	0xb6, 0x0d, 0x00, 0x00, 0x51, 0x7f, 0xc4, 0x0d, 0x00, 0x00, 0x52, 0x7f, 0xd2, 0x0d, 0x00, 0x00, 0x53, 0x7f, 0xe0, 0x0d,
	0x00, 0x00, 0x54, 0x7f, 0xee, 0x0d, 0x00, 0x00, 0x55, 0x7f, 0xfc, 0x0d, 0x00, 0x00, 0x56, 0x7f, 0x0a, 0x0e, 0x00, 0x00,
	0x57, 0x7f, 0x18, 0x0e, 0x00, 0x00, 0xff, 0xff, 0x0e, 0x00, 0x00, 0x01, 0x8f, 0xf2, 0xf4, 0x00, 0x08, 0x01, 0x06, 0xf2,
	0xf7, 0x00, 0x0e, 0x00, 0x00, 0x01, 0x4b, 0xf2, 0xf4, 0x00, 0x08, 0x01, 0x00, 0xf2, 0xf7, 0x00, 0x0e, 0x00, 0x00, 0x01,
	0x49, 0xf2, 0xf4, 0x00, 0x08, 0x01, 0x00, 0xf2, 0xf6, 0x00, 0x0e, 0x00, 0x00, 0x81, 0x12, 0xf2, 0xf7, 0x00, 0x06, 0x41,
	0x00, 0xf2, 0xf7, 0x00, 0x0e, 0x00, 0x00, 0x01, 0x57, 0xf1, 0xf7, 0x00, 0x00, 0x01, 0x00, 0xf2, 0xf7, 0x00, 0x0e, 0x00,
	0x00, 0x01, 0x93, 0xf1, 0xf7, 0x00, 0x00, 0x01, 0x00, 0xf2, 0xf7, 0x00, 0x0e, 0x00, 0x00, 0x13, 0x80, 0xfa, 0x32, 0x01,
	0x08, 0x11, 0x0a, 0xf2, 0xf9, 0x01, 0x0e, 0x00, 0x00, 0x01, 0x92, 0xc2, 0xf8, 0x00, 0x0a, 0x01, 0x00, 0xc2, 0xf8, 0x00,
	0x0e, 0x00, 0x00, 0x0c, 0x5c, 0xf6, 0xf4, 0x00, 0x00, 0x81, 0x00, 0xf3, 0xf5, 0x00, 0x0e, 0x00, 0x00, 0x09, 0x1b, 0xf4,
	0xf2, 0x00, 0x02, 0x11, 0x80, 0xf2, 0xe2, 0x00, 0x0e, 0x00, 0x00, 0x17, 0x21, 0x54, 0xf4, 0x00, 0x02, 0x01, 0x00, 0xf4,
	0xf4, 0x00, 0x0e, 0x00, 0x00, 0x98, 0x62, 0xf3, 0xf6, 0x00, 0x00, 0x81, 0x00, 0xf2, 0xf6, 0x00, 0x0e, 0x00, 0x00, 0x18,
	0x23, 0xf6, 0xf6, 0x00, 0x00, 0x01, 0x00, 0xe7, 0xf7, 0x00, 0x0e, 0x00, 0x00, 0x15, 0x91, 0xf6, 0xf6, 0x00, 0x04, 0x01,
	0x00, 0xf6, 0xf6, 0x00, 0x0e, 0x00, 0x00, 0x03, 0x94, 0xd4, 0xf3, 0x00, 0x06, 0x40, 0x40, 0xa3, 0xf3, 0x00, 0x0e, 0x00,
	0x00, 0x03, 0x49, 0x75, 0xf5, 0x01, 0x04, 0x81, 0x80, 0xb5, 0xf5, 0x00, 0x0e, 0x00, 0x00, 0x71, 0x92, 0xf6, 0x14, 0x00,
	0x02, 0x31, 0x00, 0xf1, 0x07, 0x00, 0x0e, 0x00, 0x00, 0x72, 0x14, 0xc7, 0x58, 0x00, 0x02, 0x30, 0x00, 0xc7, 0x08, 0x00,
	0x0e, 0x00, 0x00, 0x70, 0x44, 0xaa, 0x18, 0x00, 0x04, 0xb1, 0x00, 0x8a, 0x08, 0x00, 0x0e, 0x00, 0x00, 0x61, 0x80, 0x87,
	0x05, 0x01, 0x07, 0x30, 0x03, 0x87, 0x05, 0x00, 0x0e, 0x00, 0x00, 0x61, 0x13, 0x97, 0x04, 0x01, 0x00, 0xb1, 0x80, 0x55,
	0x04, 0x00, 0x0e, 0x00, 0x00, 0x24, 0x48, 0x98, 0x2a, 0x01, 0x0c, 0xb1, 0x00, 0x46, 0x1a, 0x00, 0x0e, 0x00, 0x00, 0x61,
	0x13, 0x91, 0x06, 0x01, 0x0a, 0x21, 0x00, 0x61, 0x07, 0x00, 0x0e, 0x00, 0x00, 0x21, 0x13, 0x71, 0x06, 0x00, 0x06, 0xa1,
	0x89, 0x61, 0x07, 0x00, 0x0e, 0x00, 0x00, 0x23, 0x9d, 0xa4, 0x74, 0x01, 0x0c, 0x71, 0x80, 0xf2, 0xf8, 0x00, 0x0e, 0x00,
	0x00, 0x03, 0x54, 0xf3, 0x9a, 0x01, 0x0c, 0x11, 0x00, 0xf1, 0xe7, 0x00, 0x0e, 0x00, 0x00, 0x23, 0x5f, 0xf1, 0x3a, 0x00,
	0x00, 0x21, 0x00, 0xf2, 0xf8, 0x00, 0x0e, 0x00, 0x00, 0x03, 0x87, 0xf6, 0x22, 0x01, 0x06, 0x21, 0x80, 0xf3, 0xf8, 0x00,
	0x0e, 0x00, 0x00, 0x03, 0x47, 0xf9, 0x54, 0x00, 0x00, 0x21, 0x00, 0xf6, 0x3a, 0x00, 0x0e, 0x00, 0x00, 0x23, 0x4a, 0x91,
	0x41, 0x01, 0x08, 0x21, 0x05, 0x84, 0x19, 0x00, 0x0e, 0x00, 0x00, 0x23, 0x4a, 0x95, 0x19, 0x01, 0x08, 0x21, 0x00, 0x94,
	0x19, 0x00, 0x0e, 0x00, 0x00, 0x09, 0xa1, 0x20, 0x4f, 0x00, 0x08, 0x84, 0x80, 0xd1, 0xf8, 0x00, 0x0e, 0x00, 0x00, 0x21,
	0x1e, 0x94, 0x06, 0x00, 0x02, 0xa2, 0x00, 0xc3, 0xa6, 0x00, 0x0e, 0x00, 0x00, 0x31, 0x12, 0xf1, 0x28, 0x00, 0x0a, 0x31,
	0x00, 0xf1, 0x18, 0x00, 0x0e, 0x00, 0x00, 0x31, 0x8d, 0xf1, 0xe8, 0x00, 0x0a, 0x31, 0x00, 0xf1, 0x78, 0x00, 0x0e, 0x00,
	0x00, 0x31, 0x5b, 0x51, 0x28, 0x00, 0x0c, 0x32, 0x00, 0x71, 0x48, 0x00, 0x0e, 0x00, 0x00, 0x01, 0x8b, 0xa1, 0x9a, 0x00,
	0x08, 0x21, 0x40, 0xf2, 0xdf, 0x00, 0x0e, 0x00, 0x00, 0x21, 0x8b, 0xa2, 0x16, 0x00, 0x08, 0x21, 0x08, 0xa1, 0xdf, 0x00,
	0x0e, 0x00, 0x00, 0x31, 0x8b, 0xf4, 0xe8, 0x00, 0x0a, 0x31, 0x00, 0xf1, 0x78, 0x00, 0x0e, 0x00, 0x00, 0x31, 0x12, 0xf1,
	0x28, 0x00, 0x0a, 0x31, 0x00, 0xf1, 0x18, 0x00, 0x0e, 0x00, 0x00, 0x31, 0x15, 0xdd, 0x13, 0x01, 0x08, 0x21, 0x00, 0x56,
	0x26, 0x00, 0x0e, 0x00, 0x00, 0x31, 0x16, 0xdd, 0x13, 0x01, 0x08, 0x21, 0x00, 0x66, 0x06, 0x00, 0x0e, 0x00, 0x00, 0x71,
	0x49, 0xd1, 0x1c, 0x01, 0x08, 0x31, 0x00, 0x61, 0x0c, 0x00, 0x0e, 0x00, 0x00, 0x21, 0x4d, 0x71, 0x12, 0x01, 0x02, 0x23,
	0x80, 0x72, 0x06, 0x00, 0x0e, 0x00, 0x00, 0xf1, 0x8d, 0x7f, 0x00, 0x00, 0x00, 0x21, 0x00, 0x7f, 0x16, 0x01, 0x0e, 0x00,
	0x00, 0x11, 0x0d, 0x95, 0x75, 0x00, 0x00, 0x01, 0x80, 0xc5, 0xf5, 0x01, 0x0e, 0x00, 0x00, 0x22, 0x97, 0xf2, 0x73, 0x00,
	0x02, 0x31, 0x80, 0xf3, 0xf3, 0x00, 0x0e, 0x00, 0x00, 0x10, 0x41, 0xf5, 0x05, 0x01, 0x06, 0x11, 0x00, 0xf4, 0xc3, 0x00,
	0x0e, 0x00, 0x00, 0xc1, 0x8b, 0x96, 0x10, 0x00, 0x06, 0x21, 0x00, 0x62, 0x16, 0x01, 0x0e, 0x00, 0x00, 0xc1, 0x8e, 0x96,
	0x10, 0x00, 0x06, 0x21, 0x00, 0x32, 0x15, 0x01, 0x0e, 0x00, 0x00, 0xa1, 0x97, 0xc4, 0x12, 0x00, 0x0e, 0x61, 0x00, 0x5f,
	0x06, 0x00, 0x0e, 0x00, 0x00, 0x21, 0x18, 0xc1, 0x22, 0x00, 0x0c, 0x61, 0x00, 0x4f, 0x05, 0x00, 0x0e, 0x00, 0x00, 0xb1,
	0xcd, 0xe4, 0x10, 0x00, 0x00, 0x62, 0x83, 0x6a, 0x05, 0x00, 0x0e, 0x00, 0x00, 0xa1, 0x90, 0x74, 0x39, 0x00, 0x00, 0x61,
	0x00, 0x71, 0x67, 0x00, 0x0e, 0x00, 0x00, 0x71, 0x57, 0x54, 0x05, 0x00, 0x0c, 0x72, 0x00, 0x7a, 0x05, 0x00, 0x0e, 0x00,
	0x00, 0x91, 0x0d, 0x75, 0xf5, 0x00, 0x0e, 0x40, 0x00, 0xa4, 0x44, 0x01, 0x0e, 0x00, 0x00, 0x21, 0x92, 0x64, 0x25, 0x00,
	0x0c, 0x21, 0x01, 0x8f, 0x08, 0x00, 0x0e, 0x00, 0x00, 0x21, 0x93, 0x74, 0x16, 0x00, 0x0c, 0x21, 0x00, 0x8f, 0x07, 0x00,
	0x0e, 0x00, 0x00, 0x21, 0x94, 0x64, 0x17, 0x00, 0x0c, 0x61, 0x00, 0x82, 0x37, 0x00, 0x0e, 0x00, 0x00, 0x31, 0x43, 0x9e,
	0x17, 0x01, 0x02, 0x21, 0x00, 0x62, 0x2c, 0x01, 0x0e, 0x00, 0x00, 0x61, 0x94, 0x53, 0x19, 0x00, 0x0a, 0x21, 0x04, 0x7f,
	0x07, 0x00, 0x0e, 0x00, 0x00, 0x61, 0x8f, 0x74, 0x18, 0x00, 0x0a, 0x22, 0x00, 0x84, 0x08, 0x00, 0x0e, 0x00, 0x00, 0xa1,
	0x86, 0x72, 0x55, 0x01, 0x00, 0x21, 0x83, 0x71, 0x18, 0x00, 0x0e, 0x00, 0x00, 0x21, 0x4d, 0x54, 0x3c, 0x00, 0x08, 0x21,
	0x00, 0xa6, 0x1c, 0x00, 0x0e, 0x00, 0x00, 0x31, 0x8f, 0x93, 0x02, 0x01, 0x08, 0x61, 0x00, 0x72, 0x0b, 0x00, 0x0e, 0x00,
	0x00, 0x31, 0x8e, 0x93, 0x03, 0x01, 0x08, 0x61, 0x00, 0x72, 0x09, 0x00, 0x0e, 0x00, 0x00, 0x31, 0x91, 0x93, 0x03, 0x01,
	0x0a, 0x61, 0x00, 0x82, 0x09, 0x00, 0x0e, 0x00, 0x00, 0x31, 0x8e, 0x93, 0x0f, 0x01, 0x0a, 0x61, 0x00, 0x72, 0x0f, 0x00,
	0x0e, 0x00, 0x00, 0x71, 0x4a, 0xa5, 0x16, 0x00, 0x08, 0x21, 0x00, 0x8f, 0x0a, 0x00, 0x0e, 0x00, 0x00, 0x31, 0x90, 0x7e,
	0x17, 0x01, 0x06, 0x21, 0x00, 0x8b, 0x0c, 0x01, 0x0e, 0x00, 0x00, 0x71, 0x4a, 0x88, 0x0a, 0x00, 0x00, 0x31, 0x00, 0x81,
	0x19, 0x01, 0x0e, 0x00, 0x00, 0x32, 0x4a, 0x96, 0x21, 0x00, 0x04, 0x61, 0x00, 0x72, 0x18, 0x00, 0x0e, 0x00, 0x00, 0xe2,
	0x59, 0x85, 0x4a, 0x00, 0x00, 0xe1, 0x00, 0x85, 0x1a, 0x00, 0x0e, 0x00, 0x00, 0xe1, 0x48, 0x87, 0x28, 0x00, 0x00, 0xe1,
	0x00, 0x75, 0x19, 0x00, 0x0e, 0x00, 0x00, 0xa1, 0x9c, 0x75, 0x1f, 0x00, 0x02, 0x21, 0x00, 0x75, 0x0a, 0x00, 0x0e, 0x00,
	0x00, 0x31, 0x8b, 0x84, 0x58, 0x00, 0x00, 0x21, 0x00, 0x65, 0x1a, 0x00, 0x0e, 0x00, 0x00, 0xe1, 0x4c, 0x66, 0x56, 0x00,
	0x00, 0xa1, 0x00, 0x65, 0x26, 0x00, 0x0e, 0x00, 0x00, 0x62, 0xcb, 0x76, 0x46, 0x00, 0x00, 0xa1, 0x00, 0x55, 0x36, 0x00,
	0x0e, 0x00, 0x00, 0x62, 0x99, 0x57, 0x07, 0x00, 0x0b, 0xa1, 0x00, 0x56, 0x07, 0x00, 0x0e, 0x00, 0x00, 0x62, 0x93, 0x77,
	0x07, 0x00, 0x0b, 0xa1, 0x00, 0x76, 0x07, 0x00, 0x0e, 0x00, 0x00, 0x22, 0x59, 0xff, 0x03, 0x02, 0x00, 0x21, 0x00, 0xff,
	0x0f, 0x00, 0x0e, 0x00, 0x00, 0x21, 0x0e, 0xff, 0x0f, 0x01, 0x00, 0x21, 0x00, 0xff, 0x0f, 0x01, 0x0e, 0x00, 0x00, 0x22,
	0x46, 0x86, 0x55, 0x00, 0x00, 0x21, 0x80, 0x64, 0x18, 0x00, 0x0e, 0x00, 0x00, 0x21, 0x45, 0x66, 0x12, 0x00, 0x00, 0xa1,
	0x00, 0x96, 0x0a, 0x00, 0x0e, 0x00, 0x00, 0x21, 0x8b, 0x92, 0x2a, 0x01, 0x00, 0x22, 0x00, 0x91, 0x2a, 0x00, 0x0e, 0x00,
	0x00, 0xa2, 0x9e, 0xdf, 0x05, 0x00, 0x02, 0x61, 0x40, 0x6f, 0x07, 0x00, 0x0e, 0x00, 0x00, 0x20, 0x1a, 0xef, 0x01, 0x00,
	0x00, 0x60, 0x00, 0x8f, 0x06, 0x02, 0x0e, 0x00, 0x00, 0x21, 0x8f, 0xf1, 0x29, 0x00, 0x0a, 0x21, 0x80, 0xf4, 0x09, 0x00,
	0x0e, 0x00, 0x00, 0x77, 0xa5, 0x53, 0x94, 0x00, 0x02, 0xa1, 0x00, 0xa0, 0x05, 0x00, 0x0e, 0x00, 0x00, 0x61, 0x1f, 0xa8,
	0x11, 0x00, 0x0a, 0xb1, 0x80, 0x25, 0x03, 0x00, 0x0e, 0x00, 0x00, 0x61, 0x17, 0x91, 0x34, 0x00, 0x0c, 0x61, 0x00, 0x55,
	0x16, 0x00, 0x0e, 0x00, 0x00, 0x71, 0x5d, 0x54, 0x01, 0x00, 0x00, 0x72, 0x00, 0x6a, 0x03, 0x00, 0x0e, 0x00, 0x00, 0x21,
	0x97, 0x21, 0x43, 0x00, 0x08, 0xa2, 0x00, 0x42, 0x35, 0x00, 0x0e, 0x00, 0x00, 0xa1, 0x1c, 0xa1, 0x77, 0x01, 0x00, 0x21,
	0x00, 0x31, 0x47, 0x01, 0x0e, 0x00, 0x00, 0x21, 0x89, 0x11, 0x33, 0x00, 0x0a, 0x61, 0x03, 0x42, 0x25, 0x00, 0x0e, 0x00,
	0x00, 0x61, 0x8e, 0x12, 0x45, 0x00, 0x08, 0x21, 0x84, 0x5f, 0x04, 0x01, 0x0e, 0x00, 0x00, 0x3a, 0xce, 0xf8, 0xf6, 0x00,
	0x02, 0x51, 0x00, 0x86, 0x02, 0x00, 0x0e, 0x00, 0x00, 0x21, 0x15, 0x21, 0x23, 0x01, 0x00, 0x21, 0x00, 0x41, 0x13, 0x00,
	0x0e, 0x00, 0x00, 0x06, 0x5b, 0x74, 0x95, 0x00, 0x00, 0x01, 0x00, 0xa5, 0x72, 0x00, 0x0e, 0x00, 0x00, 0x22, 0x92, 0xb1,
	0x81, 0x00, 0x0c, 0x61, 0x83, 0xf2, 0x26, 0x00, 0x0e, 0x00, 0x00, 0x41, 0x4d, 0xf1, 0x51, 0x01, 0x00, 0x42, 0x00, 0xf2,
	0xf5, 0x00, 0x0e, 0x00, 0x00, 0x61, 0x94, 0x11, 0x51, 0x01, 0x06, 0xa3, 0x80, 0x11, 0x13, 0x00, 0x0e, 0x00, 0x00, 0x61,
	0x8c, 0x11, 0x31, 0x00, 0x06, 0xa1, 0x80, 0x1d, 0x03, 0x00, 0x0e, 0x00, 0x00, 0xa4, 0x4c, 0xf3, 0x73, 0x01, 0x04, 0x61,
	0x00, 0x81, 0x23, 0x00, 0x0e, 0x00, 0x00, 0x02, 0x85, 0xd2, 0x53, 0x00, 0x00, 0x07, 0x03, 0xf2, 0xf6, 0x01, 0x0e, 0x00,
	0x00, 0x11, 0x0c, 0xa3, 0x11, 0x01, 0x00, 0x13, 0x80, 0xa2, 0xe5, 0x00, 0x0e, 0x00, 0x00, 0x11, 0x06, 0xf6, 0x41, 0x01,
	0x04, 0x11, 0x00, 0xf2, 0xe6, 0x02, 0x0e, 0x00, 0x00, 0x93, 0x91, 0xd4, 0x32, 0x00, 0x08, 0x91, 0x00, 0xeb, 0x11, 0x01,
	0x0e, 0x00, 0x00, 0x04, 0x4f, 0xfa, 0x56, 0x00, 0x0c, 0x01, 0x00, 0xc2, 0x05, 0x00, 0x0e, 0x00, 0x00, 0x21, 0x49, 0x7c,
	0x20, 0x00, 0x06, 0x22, 0x00, 0x6f, 0x0c, 0x01, 0x0e, 0x00, 0x00, 0x31, 0x85, 0xdd, 0x33, 0x01, 0x0a, 0x21, 0x00, 0x56,
	0x16, 0x00, 0x0e, 0x00, 0x00, 0x20, 0x04, 0xda, 0x05, 0x02, 0x06, 0x21, 0x81, 0x8f, 0x0b, 0x00, 0x0e, 0x00, 0x00, 0x05,
	0x6a, 0xf1, 0xe5, 0x00, 0x06, 0x03, 0x80, 0xc3, 0xe5, 0x00, 0x0e, 0x00, 0x00, 0x07, 0x15, 0xec, 0x26, 0x00, 0x0a, 0x02,
	0x00, 0xf8, 0x16, 0x00, 0x0e, 0x00, 0x00, 0x05, 0x9d, 0x67, 0x35, 0x00, 0x08, 0x01, 0x00, 0xdf, 0x05, 0x00, 0x0e, 0x00,
	0x00, 0x18, 0x96, 0xfa, 0x28, 0x00, 0x0a, 0x12, 0x00, 0xf8, 0xe5, 0x00, 0x0e, 0x00, 0x00, 0x10, 0x86, 0xa5, 0x06, 0x01,
	0x06, 0x00, 0x03, 0xfa, 0x04, 0x00, 0x0e, 0x00, 0x00, 0x11, 0x41, 0xf8, 0x47, 0x02, 0x04, 0x10, 0x03, 0xf3, 0x03, 0x00,
	0x0e, 0x00, 0x00, 0x0e, 0x09, 0xa5, 0x02, 0x02, 0x0e, 0x00, 0x00, 0xa7, 0x17, 0x00, 0x0e, 0x00, 0x00, 0x0e, 0x00, 0x1e,
	0x00, 0x00, 0x0e, 0x00, 0x00, 0x18, 0xfe, 0x03, 0x0e, 0x00, 0x00, 0x06, 0x80, 0xf8, 0x24, 0x00, 0x0e, 0x03, 0x88, 0x56,
	0x84, 0x02, 0x0e, 0x00, 0x00, 0x0e, 0x00, 0xf8, 0x00, 0x00, 0x0e, 0xd0, 0x05, 0x34, 0x04, 0x03, 0x0e, 0x00, 0x00, 0x0e,
	0x00, 0xf6, 0x00, 0x00, 0x0e, 0xc0, 0x00, 0x1f, 0x02, 0x03, 0x0e, 0x00, 0x00, 0xd5, 0x95, 0x37, 0xa3, 0x00, 0x00, 0xda,
	0x40, 0x56, 0x37, 0x00, 0x0e, 0x00, 0x00, 0x35, 0x5c, 0xb2, 0x61, 0x02, 0x0a, 0x14, 0x08, 0xf4, 0x15, 0x00, 0x0e, 0x00,
	0x00, 0x0e, 0x00, 0xf6, 0x00, 0x00, 0x0e, 0xd0, 0x00, 0x4f, 0xf5, 0x03, 0x0e, 0x00, 0x00, 0x26, 0x00, 0xff, 0x01, 0x00,
	0x0e, 0xe4, 0x00, 0x12, 0x16, 0x01, 0x0e, 0x00, 0x00, 0x00, 0x00, 0xf3, 0xf0, 0x00, 0x0e, 0x00, 0x00, 0xf6, 0xc9, 0x02,
	0x0e, 0x00, 0x23, 0x10, 0x40, 0xb7, 0xf6, 0x00, 0x06, 0x11, 0x00, 0xf0, 0x05, 0x00, 0x0e, 0x00, 0x23, 0x10, 0x40, 0xb7,
	0xf6, 0x00, 0x06, 0x11, 0x00, 0xf0, 0x05, 0x00, 0x0e, 0x00, 0x31, 0x06, 0x07, 0xf5, 0x0b, 0x00, 0x0a, 0x02, 0x00, 0xf6,
	0x08, 0x00, 0x0e, 0x00, 0x30, 0x0e, 0x09, 0xa5, 0x02, 0x02, 0x0e, 0x00, 0x00, 0xa7, 0x17, 0x00, 0x0e, 0x00, 0x3a, 0x0e,
	0x00, 0xff, 0x01, 0x00, 0x0e, 0x0e, 0x00, 0xff, 0x08, 0x00, 0x0e, 0x00, 0x3c, 0x0e, 0x09, 0xa5, 0x02, 0x02, 0x0e, 0x00,
	0x00, 0xa7, 0x17, 0x00, 0x0e, 0x00, 0x2f, 0x00, 0x06, 0xf3, 0x09, 0x02, 0x04, 0x00, 0x00, 0xf6, 0x05, 0x00, 0x0e, 0x00,
	0x3c, 0x0c, 0x00, 0xf6, 0x06, 0x00, 0x0e, 0x12, 0x00, 0xfb, 0x47, 0x02, 0x0e, 0x00, 0x31, 0x00, 0x06, 0xf3, 0x09, 0x02,
	0x04, 0x00, 0x00, 0xf6, 0x05, 0x00, 0x0e, 0x00, 0x48, 0x0c, 0x00, 0xf6, 0x04, 0x00, 0x0e, 0x12, 0x05, 0xcb, 0x44, 0x02,
	0x0e, 0x00, 0x33, 0x00, 0x06, 0xf3, 0x09, 0x02, 0x04, 0x00, 0x00, 0xf6, 0x05, 0x00, 0x0e, 0x00, 0x54, 0x0c, 0x00, 0xf6,
	0x01, 0x00, 0x0a, 0x12, 0x00, 0xcb, 0x42, 0x02, 0x0e, 0x00, 0x36, 0x00, 0x06, 0xf3, 0x09, 0x02, 0x04, 0x00, 0x00, 0xf6,
	0x05, 0x00, 0x0e, 0x00, 0x39, 0x00, 0x06, 0xf3, 0x09, 0x02, 0x04, 0x00, 0x00, 0xf6, 0x05, 0x00, 0x0e, 0x00, 0x48, 0x0e,
	0x00, 0xf0, 0x00, 0x00, 0x0e, 0x40, 0x00, 0x9f, 0x04, 0x03, 0x0e, 0x00, 0x3c, 0x00, 0x06, 0xf3, 0x09, 0x02, 0x04, 0x00,
	0x00, 0xf6, 0x05, 0x00, 0x0e, 0x00, 0x4c, 0x0e, 0x08, 0xf8, 0x42, 0x00, 0x0e, 0x07, 0x4a, 0xf4, 0xe4, 0x03, 0x0e, 0x00,
	0x24, 0x0e, 0x00, 0xf5, 0x30, 0x00, 0x0e, 0x50, 0x04, 0x9f, 0x03, 0x00, 0x0e, 0x00, 0x24, 0x0e, 0x0a, 0xe4, 0xe4, 0x03,
	0x06, 0x07, 0x5d, 0xf5, 0xe5, 0x01, 0x0e, 0x00, 0x5d, 0x0e, 0x02, 0x94, 0x04, 0x02, 0x0a, 0x00, 0x0a, 0x87, 0xf7, 0x00,
	0x0e, 0x00, 0x48, 0x4e, 0x00, 0xf6, 0x00, 0x00, 0x0e, 0x1e, 0x00, 0x9f, 0x03, 0x02, 0x0e, 0x00, 0x53, 0x11, 0x45, 0xf8,
	0x37, 0x02, 0x08, 0x10, 0x08, 0xf3, 0x05, 0x00, 0x0e, 0x00, 0x54, 0x0e, 0x00, 0xf6, 0x00, 0x00, 0x0e, 0x50, 0x00, 0x9f,
	0x02, 0x03, 0x0e, 0x00, 0x24, 0x00, 0x00, 0xff, 0x00, 0x01, 0x0c, 0x10, 0x00, 0xff, 0x14, 0x00, 0x0e, 0x00, 0x4d, 0x0e,
	0x08, 0xf8, 0x42, 0x00, 0x0e, 0x07, 0x4a, 0xf4, 0xe4, 0x03, 0x0e, 0x00, 0x3c, 0x06, 0x0b, 0xf5, 0x0c, 0x00, 0x06, 0x02,
	0x00, 0xf5, 0x08, 0x00, 0x0e, 0x00, 0x41, 0x01, 0x00, 0xfa, 0xbf, 0x00, 0x07, 0x02, 0x00, 0xc8, 0x97, 0x00, 0x0e, 0x00,
	0x3b, 0x01, 0x51, 0xfa, 0x87, 0x00, 0x06, 0x01, 0x00, 0xfa, 0xb7, 0x00, 0x0e, 0x00, 0x33, 0x01, 0x54, 0xfa, 0x8d, 0x00,
	0x06, 0x02, 0x00, 0xf8, 0xb8, 0x00, 0x0e, 0x00, 0x2d, 0x01, 0x59, 0xfa, 0x88, 0x00, 0x06, 0x02, 0x00, 0xf8, 0xb6, 0x00,
	0x0e, 0x00, 0x47, 0x01, 0x00, 0xf9, 0x0a, 0x03, 0x0e, 0x00, 0x00, 0xfa, 0x06, 0x00, 0x0e, 0x00, 0x3c, 0x00, 0x80, 0xf9,
	0x89, 0x03, 0x0e, 0x00, 0x00, 0xf6, 0x6c, 0x00, 0x0e, 0x00, 0x3a, 0x03, 0x80, 0xf8, 0x88, 0x03, 0x0f, 0x0c, 0x08, 0xf6,
	0xb6, 0x00, 0x0e, 0x00, 0x35, 0x03, 0x85, 0xf8, 0x88, 0x03, 0x0f, 0x0c, 0x00, 0xf6, 0xb6, 0x00, 0x0e, 0x00, 0x40, 0x0e,
	0x40, 0x76, 0x4f, 0x00, 0x0e, 0x00, 0x03, 0x77, 0x18, 0x02, 0x0e, 0x00, 0x47, 0x0e, 0x40, 0xc8, 0x49, 0x00, 0x0e, 0x03,
	0x00, 0x9b, 0x69, 0x02, 0x0e, 0x00, 0x3d, 0xd7, 0xdc, 0xad, 0x05, 0x03, 0x0e, 0xc7, 0x00, 0x8d, 0x05, 0x00, 0x0e, 0x00,
	0x3d, 0xd7, 0xdc, 0xa8, 0x04, 0x03, 0x0e, 0xc7, 0x00, 0x88, 0x04, 0x00, 0x0e, 0x00, 0x2c, 0x80, 0x00, 0xf6, 0x06, 0x03,
	0x0e, 0x11, 0x00, 0x67, 0x17, 0x03, 0x0e, 0x00, 0x28, 0x80, 0x00, 0xf5, 0x05, 0x02, 0x0e, 0x11, 0x09, 0x46, 0x16, 0x03,
	0x0e, 0x00, 0x45, 0x06, 0x3f, 0x00, 0xf4, 0x00, 0x01, 0x15, 0x00, 0xf7, 0xf5, 0x00, 0x0e, 0x00, 0x44, 0x02, 0x00, 0xfc,
	0xf4, 0x01, 0x06, 0x12, 0x05, 0xf7, 0xf4, 0x00, 0x0e, 0x00, 0x3f, 0x06, 0x3f, 0x00, 0xf4, 0x00, 0x01, 0x12, 0x00, 0xf7,
	0xf5, 0x00, 0x0e, 0x00, 0x4a, 0x01, 0x58, 0x67, 0xe7, 0x00, 0x00, 0x02, 0x00, 0x75, 0x07, 0x00, 0x0e, 0x00, 0x3c, 0x41,
	0x45, 0xf8, 0x48, 0x00, 0x00, 0x42, 0x08, 0x75, 0x05, 0x00, 0x0e, 0x00, 0x50, 0x0a, 0x40, 0xe0, 0xf0, 0x03, 0x08, 0x1e,
	0x4e, 0xff, 0x05, 0x00, 0x0e, 0x00, 0x40, 0x0a, 0x7c, 0xe0, 0xf0, 0x03, 0x08, 0x1e, 0x52, 0xff, 0x02, 0x00, 0x0e, 0x00,
	0x48, 0x0e, 0x40, 0x7a, 0x4a, 0x00, 0x0e, 0x00, 0x08, 0x7b, 0x1b, 0x02, 0x0e, 0x00, 0x49, 0x0e, 0x0a, 0xe4, 0xe4, 0x03,
	0x06, 0x07, 0x40, 0x55, 0x39, 0x01, 0x0e, 0x00, 0x46, 0x05, 0x05, 0xf9, 0x32, 0x03, 0x0e, 0x04, 0x40, 0xd6, 0xa5, 0x00,
	0x0e, 0x00, 0x44, 0x02, 0x3f, 0x00, 0xf3, 0x03, 0x08, 0x15, 0x00, 0xf7, 0xf5, 0x00, 0x0e, 0x00, 0x30, 0x01, 0x4f, 0xfa,
	0x8d, 0x00, 0x07, 0x02, 0x00, 0xf8, 0xb5, 0x00, 0x0e, 0x00, 0x35, 0x00, 0x00, 0xf6, 0x0c, 0x00, 0x04, 0x00, 0x00, 0xf6,
	0x06, 0x00,
};

static void load_instruments(void) {
	state.music.bank = (blob_t){ INSTRUMENTS, sizeof(INSTRUMENTS) };
}

// find a chunk of a XMIDI file, returns the position of its data or 0
static size_t xmi_chunk(const blob_t b, const char *id) {
	for (size_t p = 0; p + 8 <= b.size; p += 2) if (memcmp(b.data + p, id, 4) == 0) return p + 8;
	return 0;
}

// start a song, a looping song repeats itself and others are followed by the next one
static void play_music(const int track, const bool loop) {
	auto m = &state.music;
	if (m->track == track) return;
	m->track = track;
	m->loop = loop;
	m->song = (blob_t){};
	memset(m->voice, 0, sizeof(m->voice));
	if (state.audio.music_stream) SDL_ClearAudioStream(state.audio.music_stream);
	if (track < 0 || !m->bank.data) return;
	int best = 1 << 30;
	for (int version = 0; version < MUSIC_VERSIONS; version++) { // use the one with the most known instruments
		const int id = ids->music + version * MUSIC_SONGS + track;
		if (id >= state.data[ARC_MAIN].count) continue;
		const blob_t b = res(ARC_MAIN, id);
		const size_t timb = xmi_chunk(b, "TIMB"), events = xmi_chunk(b, "EVNT");
		if (!events) continue;
		int missing = 0;
		if (timb) for (uint32_t i = 0; i < rd16(b, timb); i++) if (!find_timbre((int)rd8(b, timb + 2 + i * 2), (int)rd8(b, timb + 3 + i * 2))) missing++;
		if (missing < best) { best = missing; m->song = b; m->pos = m->loop_pos = events; }
	}
	m->delay = m->loop_count = 0;
	for (int i = 0; i < 16; i++) {
		m->channel[i].program = 0; m->channel[i].volume = 100;
		m->channel[i].expression = 127; m->channel[i].bend = 1.0f;
	}
}

// start a note on a free FM voice
static void note_on(const int channel, const int key, const int velocity, const int duration) {
	const uint8_t *t = channel == 9 ? find_timbre(key, 127) : find_timbre(state.music.channel[channel].program, 0);
	if (!t || !velocity) return;
	fmvoice_t *v = &state.music.voice[0];
	for (int i = 0; i < MUSIC_VOICES; i++) {
		fmvoice_t *o = &state.music.voice[i];
		if (!o->on) { v = o; break; }
		if (o->age < v->age) v = o;
	}
	*v = (fmvoice_t){ .on = true, .channel = (uint8_t)channel, .key = (uint8_t)key, .left = duration, .age = ++state.music.age };
	const int transpose = (int8_t)t[2], note = channel == 9 ? transpose : key + transpose; // drums have a fixed note
	const uint8_t *reg = t + 3;
	v->base = 440.0f * SDL_powf(2.0f, (float)(note - 69) / 12.0f);
	v->feedback = (reg[5] >> 1) & 7; v->additive = reg[5] & 1;
	const float gain = ((float)velocity / 127.0f) * ((float)state.music.channel[channel].volume / 127.0f) * ((float)state.music.channel[channel].expression / 127.0f);
	for (int i = 0; i < 2; i++) {
		fmop_t *o = &v->op[i];
		const uint8_t *r = reg + i * 6;
		const uint32_t am = r[0], tl = r[1], ad = r[2], sr = r[3];
		static const float multiple[16] = { 0.5f, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 12, 12, 15, 15 };
		o->step = v->base * multiple[am & 15] / AUDIO_RATE;
		o->wave = r[4] & 3;
		o->hold = (am >> 5) & 1;
		o->level = (float)(tl & 63) * 0.75f;
		if (i == 1 || v->additive) o->level += -20.0f * SDL_log10f((float)SDL_max((int)(gain * 1000), 1) / 1000.0f);
		o->sustain = (sr >> 4) == 15 ? 93.0f : (float)(sr >> 4) * 3.0f;
		const float scale = (float)clampi(note / 12 - 1, 0, 7) * ((am & 16) ? 0.5f : 0.125f);
		const int rates[3] = { (int)(ad >> 4), (int)(ad & 15), (int)(sr & 15) };
		float speed[3];
		for (int k = 0; k < 3; k++) speed[k] = rates[k] ? SDL_powf(2.0f, (float)(rates[k] - 1) + scale) / AUDIO_RATE : 0;
		o->attack = speed[0] * 96.0f / 2.826f * 2.0f;
		o->decay = speed[1] * 96.0f / 39.28f;
		o->release = speed[2] * 96.0f / 39.28f;
		o->env = 96.0f;
	}
}

// read a variable length number
static uint32_t read_varlen(void) {
	uint32_t v = 0, c;
	do { c = rd8(state.music.song, state.music.pos++); v = (v << 7) | (c & 127); } while ((c & 128) && state.music.pos < state.music.song.size);
	return v;
}

// the song has reached its end
static void end_music(void) {
	auto m = &state.music;
	if (m->loop) { m->pos = m->loop_pos; m->delay = MUSIC_RATE; return; }
	// the songs of the battle take turns: two of the humans or two of the orcs
	const int next = m->track ^ 1;
	m->track = -1;
	play_music(next, false);
}

// process one tick of the XMIDI sequence
static void music_tick(void) {
	auto m = &state.music;
	const blob_t s = m->song;
	for (int i = 0; i < MUSIC_VOICES; i++) {
		fmvoice_t *v = &m->voice[i];
		if (v->on && v->left > 0 && !--v->left) v->op[0].stage = v->op[1].stage = 3;
	}
	if (m->delay > 0) { m->delay--; return; }
	while (m->pos < s.size) {
		const uint32_t c = rd8(s, m->pos);
		if (c < 0x80) { // delta time
			int d = 0;
			while (m->pos < s.size && rd8(s, m->pos) < 0x80) d += (int)rd8(s, m->pos++);
			if (d) { m->delay = d - 1; return; }
			continue;
		}
		m->pos++;
		const int ch = c & 15;
		const uint32_t a = rd8(s, m->pos), b = rd8(s, m->pos + 1);
		switch (c >> 4) {
			case 0x9: { // XMIDI notes carry their length
				m->pos += 2;
				const int duration = (int)read_varlen(); // not inside of the macro, it would be read twice
				note_on(ch, (int)a, (int)b, SDL_max(duration, 1));
				break;
			}
			case 0xb:
				m->pos += 2;
				if (a == 7) m->channel[ch].volume = (uint8_t)b;
				if (a == 11) m->channel[ch].expression = (uint8_t)b;
				if (a == 116) { m->loop_pos = m->pos; m->loop_count = (int)b; } // start of a loop
				if (a == 117 && m->loop) { // end of a loop, a count of zero means forever
					if (m->loop_count != 1) m->pos = m->loop_pos;
					if (m->loop_count > 1) m->loop_count--;
				}
				break;
			case 0xc: m->pos++; m->channel[ch].program = (uint8_t)a; break;
			case 0xe: m->pos += 2; m->channel[ch].bend = SDL_powf(2.0f, (float)((int)((b << 7) | a) - 8192) / 8192.0f * 2.0f / 12.0f); break;
			case 0xd: m->pos++; break;
			case 0xf:
				if (ch == 15) m->pos++;
				if (ch == 15 && a == 0x2f) { end_music(); return; }
				m->pos += read_varlen();
				break;
			default: m->pos += 2; break;
		}
	}
	end_music();
}

// calculate one sample of an FM operator
static float fm_sample(fmop_t *o, const float bend, const float modulation) {
	switch (o->stage) {
		case 0: o->env -= o->attack * (o->env * 0.08f + 0.5f); if (o->env <= 0) { o->env = 0; o->stage = 1; } break;
		case 1: o->env += o->decay; if (o->env >= o->sustain) { o->env = o->sustain; o->stage = 2; } break;
		case 2: if (!o->hold) o->env += o->release; break;
		default: o->env += o->release; break;
	}
	if (o->env > 96.0f) o->env = 96.0f;
	o->phase += o->step * bend;
	o->phase -= SDL_floorf(o->phase);
	float p = o->phase + modulation;
	p -= SDL_floorf(p);
	float v = SDL_sinf(p * 2.0f * SDL_PI_F);
	if (o->wave == 1) v = v > 0 ? v : 0;
	if (o->wave == 2) v = SDL_fabsf(v);
	if (o->wave == 3) v = (p < 0.25f || (p >= 0.5f && p < 0.75f)) ? SDL_fabsf(v) : 0;
	return v * SDL_powf(2.0f, (o->env + o->level) * -0.16609640f);
}

// render the music
static void mix_music(int16_t *out, const int count) {
	auto m = &state.music;
	for (int i = 0; i < count; i++) {
		float sum = 0;
		if (m->song.data && !m->mute) {
			m->clock += (float)MUSIC_RATE / AUDIO_RATE;
			if (m->clock >= 1.0f) { m->clock -= 1.0f; music_tick(); }
			for (int k = 0; k < MUSIC_VOICES; k++) {
				fmvoice_t *v = &m->voice[k];
				if (!v->on) continue;
				const float bend = m->channel[v->channel].bend;
				const float fb = v->feedback ? (v->fb[0] + v->fb[1]) * 0.5f * SDL_powf(2.0f, (float)v->feedback - 6.0f) : 0;
				const float mod = fm_sample(&v->op[0], bend, fb);
				v->fb[1] = v->fb[0]; v->fb[0] = mod;
				const float car = fm_sample(&v->op[1], bend, v->additive ? 0 : mod * 4.0f);
				sum += (v->additive ? mod + car : car) * 2500.0f;
				if (v->op[1].env >= 96.0f && v->op[1].stage) v->on = false;
			}
		}
		out[i] = (int16_t)clampi((int)sum, -32768, 32767);
	}
}

// select the song which fits to what is on the screen
static void choose_music(void) {
	const int race = state.game.race;
	switch (state.ui.screen) {
		case SCREEN_VIDEO: case SCREEN_ACT: play_music(-1, false); break; // videos and acts have their own sound
		case SCREEN_BRIEFING: play_music(SONG_BRIEFING + race, true); break;
		case SCREEN_STATS: play_music((state.stats.won ? SONG_VICTORY : SONG_DEFEAT) + race, true); break;
		case SCREEN_ENDING: play_music(SONG_ENDING + race * 4, true); break;
		case SCREEN_CREDITS: play_music(SONG_CREDITS, true); break;
		case SCREEN_GAME:
			if (state.game.cheats & CHEAT_DISCO) play_music(SONG_DISCO, true);
			else {
				const int first = race ? SONG_ORC : SONG_HUMAN;
				if (state.music.track != first + 1) play_music(first, false);
			}
			break;
		default: play_music(SONG_MENU, true); break;
	}
}

// keep enough music queued
static void update_music(void) {
	int16_t samples[AUDIO_CHUNK];
	if (!state.audio.music_stream || state.core.paused) return;
	choose_music();
	while (SDL_GetAudioStreamQueued(state.audio.music_stream) < AUDIO_BUFFER * (int)sizeof(int16_t)) {
		mix_music(samples, AUDIO_CHUNK);
		if (!SDL_PutAudioStreamData(state.audio.music_stream, samples, sizeof(samples))) break;
	}
}


//==[[ Drawing Routines ]]==============================================================================================

// limit all drawing to an area
static void set_clip(const int x, const int y, const int w, const int h) {
	state.video.clip_x1 = clampi(x, 0, VIDEO_WIDTH); state.video.clip_y1 = clampi(y, 0, VIDEO_HEIGHT);
	state.video.clip_x2 = clampi(x + w, 0, VIDEO_WIDTH); state.video.clip_y2 = clampi(y + h, 0, VIDEO_HEIGHT);
}

static void pset(const int x, const int y, const int color) {
	if (x < state.video.clip_x1 || y < state.video.clip_y1 || x >= state.video.clip_x2 || y >= state.video.clip_y2) return;
	state.video.screen[y * VIDEO_WIDTH + x] = (uint8_t)color;
}

static void fill_rect(const int x, const int y, const int w, const int h, const int color) {
	for (int v = 0; v < h; v++) for (int u = 0; u < w; u++) pset(x + u, y + v, color);
}

static void draw_rect(const int x, const int y, const int w, const int h, const int color) {
	fill_rect(x, y, w, 1, color); fill_rect(x, y + h - 1, w, 1, color);
	fill_rect(x, y, 1, h, color); fill_rect(x + w - 1, y, 1, h, color);
}

// activate a palette of the VGA hardware with 6 bits per color
static void set_palette(const blob_t pal) {
	for (int i = 0; i < 256; i++) {
		uint32_t color = 0;
		for (int k = 0; k < 3; k++) {
			const uint32_t c = rd8(pal, (size_t)i * 3 + (size_t)k) & 0x3f;
			color = (color << 8) | (c << 2) | (c >> 4);
		}
		state.video.palette[i] = (color << 8) | 255;
	}
}

// The water and the waves at the coast are animated by rotating ranges of the palette.
static const struct { uint8_t first, last; } CYCLES[] = { { 38, 47 }, { 240, 244 } };

static void cycle_palette(const uint64_t step) {
	for (int i = 0; i < (int)SDL_arraysize(CYCLES); i++) {
		const int first = CYCLES[i].first, count = CYCLES[i].last - first + 1, shift = (int)(step % (uint64_t)count);
		uint32_t colors[16];
		for (int k = 0; k < count; k++) colors[(k + shift) % count] = state.video.palette[first + k];
		memcpy(&state.video.palette[first], colors, (size_t)count * sizeof(uint32_t));
	}
}

// find the palette entry which is closest to a color
static int find_color(const int r, const int g, const int b) {
	int best = 0, distance = INT32_MAX;
	for (int i = 0; i < 256; i++) {
		const uint32_t c = state.video.palette[i];
		const int dr = (int)(c >> 24) - r, dg = (int)((c >> 16) & 255) - g, db = (int)((c >> 8) & 255) - b;
		const int d = dr * dr + dg * dg + db * db;
		if (d < distance) { distance = d; best = i; }
	}
	return best;
}

// draw pixels, the transparent color is skipped (-1 for none)
static void draw_pixels(const uint8_t *pixels, const int w, const int h, const int x, const int y, const int transparent) {
	for (int v = 0; v < h; v++) for (int u = 0; u < w; u++) if (pixels[v * w + u] != transparent) pset(x + u, y + v, pixels[v * w + u]);
}

// draw a picture with its size in front of the pixels
static void draw_image(const int archive, const int id, const int x, const int y) {
	const blob_t b = res(archive, id);
	const int w = (int)rd16(b, 0), h = (int)rd16(b, 2);
	if (w && h && (size_t)w * (size_t)h + 4 <= b.size) draw_pixels(b.data + 4, w, h, x, y, -1);
}

// draw a frame of the buttons, their pixels are not compressed
static void draw_widget(const int race, const int frame, const int x, const int y) {
	const blob_t b = res(ARC_REZ, REZ_WIDGETS + race);
	if (frame < 0 || frame >= (int)rd16(b, 0)) return;
	const size_t head = 6 + (size_t)frame * 8, offset = rd32(b, head + 4);
	const int w = (int)rd8(b, head + 2), h = (int)rd8(b, head + 3);
	if (offset + (size_t)w * (size_t)h <= b.size) draw_pixels(b.data + offset, w, h, x + (int)rd8(b, head), y + (int)rd8(b, head + 1), 255);
}

// the original has a table for the eight players, the entries of the last one are not next to the others
static int player_color(const int player) { return (player & 7) == 7 ? 12 : PLAYER_COLOR + (player & 7) * 4; }

// draw a compressed frame of a sprite, the player colors are replaced
static void draw_sprite(const int id, const int frame, const int x, const int y, const bool flip, const int player) {
	const blob_t b = res(ARC_MAIN, id);
	if (frame < 0 || frame >= (int)rd16(b, 0)) return;
	const int width = (int)rd16(b, 2);
	const size_t head = 6 + (size_t)frame * 8, offset = rd32(b, head + 4);
	const int left = (int)rd8(b, head), top = (int)rd8(b, head + 1), w = (int)rd8(b, head + 2), h = (int)rd8(b, head + 3);
	for (int v = 0; v < h; v++) {
		size_t p = offset + rd16(b, offset + (size_t)v * 2);
		for (int u = 0; u < w && p < b.size;) {
			const uint32_t code = rd8(b, p++);
			if (code & 0x80) { u += (int)(code & 0x7f); continue; }
			const bool repeat = code & 0x40;
			const int count = (int)(repeat ? code & 0x3f : code);
			if (!count) break;
			for (int i = 0; i < count && u < w; i++, u++) {
				int color = (int)rd8(b, repeat ? p : p + (size_t)i);
				if (color >= PLAYER_COLOR && color < PLAYER_COLOR + 4) color += player_color(player) - PLAYER_COLOR;
				pset(x + (flip ? width - 1 - left - u : left + u), y + top + v, color);
			}
			p += repeat ? 1 : (size_t)count;
		}
	}
}

// draw an uncompressed frame of a sprite
static void draw_frame(const int id, const int frame, const int x, const int y) {
	const blob_t b = res(ARC_MAIN, id);
	if (frame < 0 || frame >= (int)rd16(b, 0)) return;
	const size_t head = 6 + (size_t)frame * 8, offset = rd32(b, head + 4);
	const int w = (int)rd8(b, head + 2), h = (int)rd8(b, head + 3);
	if (offset + (size_t)w * (size_t)h <= b.size) draw_pixels(b.data + offset, w, h, x + (int)rd8(b, head), y + (int)rd8(b, head + 1), 255);
}

// return the offset of a character inside of the font or 0
static size_t glyph(const blob_t f, const int c) {
	if (c < (int)rd8(f, 4) || c > (int)rd8(f, 5)) return 0;
	return rd32(f, 8 + (size_t)(c - (int)rd8(f, 4)) * 4);
}

// width of a space, measured in the original for the large and the small font
static int space_width(const int font) {
	const int width = (int)rd8(res(ARC_MAIN, font), 6);
	return font == (ids->font + 2) ? width / 3 : width / 2 + 1;
}

// a tab goes to the next multiple of twice the width of the font
static int next_tab(const int font, const int x) {
	const int tab = SDL_max((int)rd8(res(ARC_MAIN, font), 6) * 2, 1);
	return (x / tab + 1) * tab;
}

// return the width of a text, the codes to highlight letters are not visible
static int text_width(const int font, const char *s) {
	const blob_t f = res(ARC_MAIN, font);
	int width = 0;
	for (; *s; s++) {
		const size_t p = (uint8_t)*s >= 32 ? glyph(f, (uint8_t)*s) : 0;
		if (p) width += (int)(rd8(f, p) + rd8(f, p + 2)) + 1;
		else if (*s == ' ') width += space_width(font);
		else if (*s == '\t') width = next_tab(font, width);
	}
	return width;
}

// draw a text, letters between \x04 and \x01 have the second color
static void draw_text(const int font, int x, const int y, const char *s, const int style) {
	static const uint8_t ramps[3][5][3] = { // yellow, white and the grey of the briefing, the last one is the shadow
		{ { 244, 224, 32 }, { 208, 192, 28 }, { 168, 140, 16 }, { 96, 48, 0 }, { 0, 0, 0 } },
		{ { 252, 252, 252 }, { 252, 252, 252 }, { 156, 156, 156 }, { 108, 108, 108 }, { 0, 0, 0 } },
		{ { 231, 231, 231 }, { 198, 198, 198 }, { 166, 166, 166 }, { 138, 138, 138 }, { 0, 0, 0 } },
	};
	const blob_t f = res(ARC_MAIN, font);
	int colors[3][8] = {};
	for (int k = 0; k < 3; k++) for (int i = 1; i <= 5; i++) colors[k][i] = find_color(ramps[k][i - 1][0], ramps[k][i - 1][1], ramps[k][i - 1][2]);
	// inside of the game humans read white text with yellow letters, orcs the other way round
	const bool orc_text = style == TEXT_GAME && state.game.race;
	const int start = x;
	bool marked = false;
	for (; *s; s++) {
		if (*s == 4 || *s == 1) { marked = *s == 4; continue; }
		const size_t p = (uint8_t)*s >= 32 ? glyph(f, (uint8_t)*s) : 0;
		if (!p) { if (*s == ' ') x += space_width(font); else if (*s == '\t') x = start + next_tab(font, x - start); continue; }
		const int w = (int)rd8(f, p), h = (int)rd8(f, p + 1), left = (int)rd8(f, p + 2), top = (int)rd8(f, p + 3);
		size_t at = p + 4;
		for (int i = 0; i < w * h && at < f.size; i++) {
			const uint32_t code = rd8(f, at++);
			i += (int)(code >> 3);
			const int color = (int)(code & 7);
			if (i < w * h && color >= 1 && color <= 5) pset(x + left + i % w, y + top + i / w, style == TEXT_ACT ? state.act_colors[color == 5] : colors[style == TEXT_BOOK ? 2 : orc_text ? marked : style == TEXT_GAME ? !marked : marked || style][color]);
		}
		x += w + left + 1;
	}
}


//==[[ Game Data Routines ]]============================================================================================

// return the n-th text of a table
static const char *game_text(const int id, const int n) {
	const blob_t b = res(ARC_STR, id);
	if (n < 0 || n >= (int)rd16(b, 0)) return "";
	const size_t p = rd16(b, 2 + (size_t)n * 2);
	if (p >= b.size || !memchr(b.data + p, 0, b.size - p)) return "";
	return (const char *)b.data + p;
}

// The full version is used in its own language, its texts are encoded with code page 437. The shareware does not
// have all of them in the same places and gets the English ones of the engine.
static const char *localized(const int table, const int n, const char *english) {
	if (!ids->full) return english;
	const char *text = game_text(table, n);
	return *text ? text : english;
}

// Texts which the original does not have or which only are pictures there. The letter in front is the key of a button. The
// characters are those of the fonts (code page 437).
enum { PHRASE_NEW_CAMPAIGN, PHRASE_LOAD, PHRASE_CUSTOM, PHRASE_VERSION, PHRASE_CONTINUE, PHRASE_OK, PHRASE_NO_WAY, PHRASE_OIL_EMPTY, PHRASE_MINE_EMPTY, PHRASE_DEFEAT_ALL, PHRASE_MENU,
	PHRASE_SETUP, PHRASE_ENEMIES, PHRASE_MAP, PHRASE_CHOOSE, PHRASE_START, PHRASE_CANCEL, PHRASE_READY, PHRASE_NOT_READY, PHRASE_NO_MAPS,
	PHRASE_LAN, PHRASE_ABOUT_TCP, PHRASE_ABOUT_LAN, PHRASE_ADDRESS, PHRASE_PLAYER, PHRASE_ANONYMOUS, PHRASE_DESYNC, PHRASE_LOST, PHRASE_VERSIONS, PHRASE_NO_NETWORK,
	PHRASE_NO_STARTS, PHRASE_PORT, PHRASE_UNKNOWN_ADDRESS, PHRASE_NO_GAME, PHRASE_WATCH };
static const char *const PHRASES[][2] = { // English and German
	[PHRASE_NEW_CAMPAIGN] = { "n\x04N\x01""ew Campaign", "n\x04n\x01""euer Feldzug" },
	[PHRASE_LOAD] = { "l\x04L\x01oad Game", "s\x04S\x01piel laden" },
	[PHRASE_CUSTOM] = { "c\x04""C\x01ustom Scenario", "e\x04""e\x01igenes Szenario" },
	[PHRASE_VERSION] = { "WARCRAFT 2 RETAIL v1.0", "WARCRAFT 2 RETAIL v1.0GERM" },
	[PHRASE_CONTINUE] = { "c\x04""C\x01ontinue", "w\x04W\x01""eiter" },
	[PHRASE_OK] = { "o\x04O\x01K", "o\x04O\x01K" },
	[PHRASE_NO_WAY] = { "You cannot reach that spot.", "Dorthin f\x81hrt kein Weg." },
	[PHRASE_OIL_EMPTY] = { "Oil platform is exhausted.", "Die \x99lquelle ist ersch\x94pft." },
	[PHRASE_MINE_EMPTY] = { "Gold mine collapsed.", "Die Goldmine ist eingest\x81rzt." },
	[PHRASE_DEFEAT_ALL] = { "-defeat all enemies", "-alle Gegner besiegen" },
	[PHRASE_MENU] = { "Menu (\x04""F10\x01)", "Men\x81 (\x04""F10\x01)" },
	[PHRASE_SETUP] = { "Custom Game Setup", "eigenes Spiel einrichten" },
	[PHRASE_ENEMIES] = { "Opponents:", "Gegner:" },
	[PHRASE_MAP] = { "Map:", "Karte:" },
	[PHRASE_CHOOSE] = { "s\x04S\x01""elect Scenario", "s\x04S\x01zenario ausw\x84hlen" },
	[PHRASE_START] = { "b\x04""B\x01""egin Game", "bSpiel \x04""b\x01""eginnen" },
	[PHRASE_CANCEL] = { "c\x04""C\x01""ancel Game", "aSpiel \x04""a\x01""bbrechen" },
	[PHRASE_READY] = { "r\x04R\x01""eady", "b\x04""B\x01""ereit" },
	[PHRASE_NOT_READY] = { "rNot \x04r\x01""eady", "bNicht \x04""b\x01""ereit" },
	[PHRASE_NO_MAPS] = { "no maps (*.PUD) found", "keine Karten (*.PUD) gefunden" },
	[PHRASE_LAN] = { "Local Network", "LAN-Netzwerk" },
	[PHRASE_ABOUT_TCP] = { "Maximum players: 8\nThe computers connect directly with their IP addresses.",
		"m\x94gliche Spielerzahl: 8\nDie Computer verbinden sich direkt \x81""ber ihre IP-Adresse." },
	[PHRASE_ABOUT_LAN] = { "Maximum players: 8\nAll computers must be in the same local network.",
		"m\x94gliche Spielerzahl: 8\nAlle Computer m\x81ssen sich im selben lokalen Netzwerk befinden." },
	[PHRASE_ADDRESS] = { "IP Address:", "IP-Adresse:" },
	[PHRASE_PLAYER] = { "Player", "Spieler" },
	[PHRASE_ANONYMOUS] = { "anonymous", "anonym" },
	[PHRASE_DESYNC] = { "The games of the players differ, the match has to end.", "Die Spiele der Teilnehmer weichen voneinander ab, die Partie muss enden." },
	[PHRASE_LOST] = { "The connection to the host is lost.", "Die Verbindung zum Spiel-Verwalter ist abgebrochen." },
	[PHRASE_VERSIONS] = { "The host runs another version of the engine or of the game.", "Der Spiel-Verwalter hat eine andere Version der Engine oder des Spiels." },
	[PHRASE_NO_NETWORK] = { "The network cannot be used.", "Das Netzwerk kann nicht benutzt werden." },
	[PHRASE_NO_STARTS] = { "This is not a map with start positions.", "Das ist keine Karte mit Startpositionen." },
	[PHRASE_PORT] = { "The port of the game is in use.", "Der Port des Spiels ist schon belegt." },
	[PHRASE_UNKNOWN_ADDRESS] = { "This address is unknown.", "Diese Adresse ist unbekannt." },
	[PHRASE_WATCH] = { "The others play on, your computer runs the match.", "Die anderen spielen weiter, Ihr Computer verwaltet die Partie." },
	[PHRASE_NO_GAME] = { "There is no game at this address.", "Unter dieser Adresse gibt es kein Spiel." },
};

// The language is the one of the data: a German word in the names of the units tells it, everything else gets English.
static const char *phrase(const int n) { return PHRASES[n][ids->full && !SDL_strcmp(game_text(STR_UNITS, 93), "Goldmine")]; }

// the unit types of the first missions with their sprite and icon, the statistics are read from the data files
typedef struct info_t {
	uint8_t type;
	uint16_t sprite, icon;
	int size, hp, armor, basic, pierce, range, sight, react_computer, react_human, gold, lumber, time, oil, box; // box is the size of the selection
	bool arms, plates; // better weapons and armor work for this unit
	uint32_t flags;
	int missile, targets; // kind of the missile and what can be attacked: 1 land, 2 sea, 4 air
	int points; // for the player who destroys it
	int annoy; // the computers repair the most important buildings first
	int threat; // enemies with a high value are attacked first
	int decay; // ticks between two losses of a unit which does not live forever
} info_t;

enum { FLAG_AIR = 1 << 1, FLAG_SUBMERGED = 1 << 6, FLAG_DETECTOR = 1 << 7, FLAG_WORKER = 1 << 8, FLAG_TANKER = 1 << 9, FLAG_COASTAL = 1 << 10, FLAG_GROUND = 1 << 14, FLAG_UNDEAD = 1 << 15, FLAG_MAGIC = 1 << 17, FLAG_FIGHTER = 1 << 19, FLAG_SAPPER = 1 << 25, FLAG_CASTER = 1 << 26, FLAG_ORGANIC = 1 << 27 };

enum { FLAGS_AFLOAT = 1 << 3 | 1 << 11 | 1 << 16 }; // ships, platforms and the buildings at the coast

// The missiles of the original, the number gives the sprite: 15 is the arrow. Those of the first line hurt everything
// around the place they hit.
enum { MISSILE_SHELL = 7, MISSILE_ROCK = 13, MISSILE_BOLT = 14, MISSILE_BALL = 24,
	MISSILE_HAMMER = 1, MISSILE_BREATH = 2, MISSILE_ARROW = 15, MISSILE_AXE = 16, MISSILE_TORPEDO = 17, MISSILE_NONE = 29 };
enum { BLAST_FIRE = 19, BLAST_BIG = 23, BLAST_SIEGE = 21, BLAST_SMOKE = 25, BLAST_BALL = 26 }; // the explosions

static info_t RESEARCH[UPGRADES]; // only the icon, the time and the costs are used
static uint32_t RESEARCH_BIT[UPGRADES]; // permission of a map

// The pictures are those of the winter and only used by the shareware, see look_of().
static info_t INFO[] = {
	{ .type = 0, .sprite = 45, .icon = 2 }, // footman
	{ .type = 1, .sprite = 46, .icon = 3 }, // grunt
	{ .type = 2, .sprite = 47, .icon = 0 }, // peasant
	{ .type = 3, .sprite = 48, .icon = 1 }, // peon
	{ .type = 8, .sprite = 53, .icon = 4 }, // elven archer
	{ .type = 9, .sprite = 54, .icon = 5 }, // troll axethrower
	{ .type = 26, .sprite = 59, .icon = 18 }, // oil tanker
	{ .type = 27, .sprite = 60, .icon = 19 },
	{ .type = 30, .sprite = 61, .icon = 22 }, // destroyer
	{ .type = 31, .sprite = 62, .icon = 23 },
	{ .type = 16, .sprite = 47, .icon = 0 }, // workers which only fight
	{ .type = 17, .sprite = 48, .icon = 1 },
	{ .type = 49, .sprite = 52, .icon = 36 }, // Cho'gall
	{ .type = 50, .sprite = 51, .icon = 32 }, // Lothar
	{ .type = 51, .sprite = 58, .icon = 33 }, // Gul'dan
	{ .type = 52, .sprite = 51, .icon = 34 }, // Uther Lightbringer
	{ .type = 53, .sprite = 54, .icon = 35 }, // Zuljin
	{ .type = 58, .sprite = 134, .icon = 38 }, // farm
	{ .type = 59, .sprite = 135, .icon = 39 }, // pig farm
	{ .type = 60, .sprite = 136, .icon = 42 }, // barracks
	{ .type = 61, .sprite = 137, .icon = 43 },
	{ .type = 64, .sprite = 140, .icon = 60 }, // scout tower
	{ .type = 65, .sprite = 141, .icon = 61 },
	{ .type = 72, .sprite = 150, .icon = 48 }, // shipyard
	{ .type = 73, .sprite = 151, .icon = 49 },
	{ .type = 74, .sprite = 142, .icon = 40 }, // town hall
	{ .type = 75, .sprite = 143, .icon = 41 }, // great hall
	{ .type = 76, .sprite = 144, .icon = 44 }, // lumber mill
	{ .type = 77, .sprite = 145, .icon = 45 },
	{ .type = 84, .sprite = 154, .icon = 50 }, // oil refinery
	{ .type = 85, .sprite = 155, .icon = 51 },
	{ .type = 86, .sprite = 156, .icon = 54 }, // oil platform
	{ .type = 87, .sprite = 157, .icon = 55 },
	{ .type = 57, .sprite = 66, .icon = 115 }, // critter, its look depends on the tileset
	{ .type = 4, .sprite = 49, .icon = 16 }, // ballista
	{ .type = 5, .sprite = 50, .icon = 17 }, // catapult
	{ .type = 6, .sprite = 51, .icon = 8 }, // knight
	{ .type = 7, .sprite = 52, .icon = 9 }, // ogre
	{ .type = 10, .sprite = 55, .icon = 14 }, // mage
	{ .type = 11, .sprite = 58, .icon = 15 }, // death knight
	{ .type = 12, .sprite = 51, .icon = 10 }, // paladin
	{ .type = 13, .sprite = 52, .icon = 11 }, // ogre-mage
	{ .type = 14, .sprite = 33, .icon = 12 }, // dwarven demolition squad
	{ .type = 15, .sprite = 34, .icon = 13 }, // goblin sappers
	{ .type = 18, .sprite = 53, .icon = 6 }, // ranger
	{ .type = 19, .sprite = 54, .icon = 7 }, // berserker
	{ .type = 28, .sprite = 39, .icon = 20 }, // transport
	{ .type = 29, .sprite = 40, .icon = 21 },
	{ .type = 32, .sprite = 41, .icon = 24 }, // battleship
	{ .type = 33, .sprite = 42, .icon = 25 }, // juggernaught
	{ .type = 38, .sprite = 43, .icon = 26 }, // submarine
	{ .type = 39, .sprite = 44, .icon = 27 }, // giant turtle
	{ .type = 40, .sprite = 38, .icon = 28 }, // flying machine
	{ .type = 41, .sprite = 63, .icon = 29 }, // zeppelin
	{ .type = 42, .sprite = 35, .icon = 30 }, // gryphon
	{ .type = 43, .sprite = 36, .icon = 31 }, // dragon
	{ .type = 56, .sprite = 70, .icon = 37 }, // daemon
	{ .type = 45, .sprite = 37, .icon = 111 }, // eye of Kilrogg
	{ .type = 55, .sprite = 69, .icon = 114 }, // skeleton
	{ .type = 62, .sprite = 138, .icon = 62 }, // church
	{ .type = 63, .sprite = 139, .icon = 63 }, // altar of storms
	{ .type = 66, .sprite = 146, .icon = 56 }, // stables
	{ .type = 67, .sprite = 147, .icon = 57 }, // ogre mound
	{ .type = 68, .sprite = 132, .icon = 58 }, // inventor
	{ .type = 69, .sprite = 133, .icon = 59 }, // alchemist
	{ .type = 70, .sprite = 130, .icon = 72 }, // gryphon aviary
	{ .type = 71, .sprite = 131, .icon = 73 }, // dragon roost
	{ .type = 78, .sprite = 152, .icon = 52 }, // foundry
	{ .type = 79, .sprite = 153, .icon = 53 },
	{ .type = 80, .sprite = 160, .icon = 64 }, // mage tower
	{ .type = 81, .sprite = 161, .icon = 65 }, // temple of the damned
	{ .type = 82, .sprite = 148, .icon = 46 }, // blacksmith
	{ .type = 83, .sprite = 149, .icon = 47 },
	{ .type = 88, .sprite = 128, .icon = 66 }, // keep
	{ .type = 89, .sprite = 129, .icon = 67 }, // stronghold
	{ .type = 90, .sprite = 158, .icon = 68 }, // castle
	{ .type = 91, .sprite = 159, .icon = 69 }, // fortress
	{ .type = 96, .sprite = 169, .icon = 75 }, // guard towers
	{ .type = 97, .sprite = 170, .icon = 77 },
	{ .type = 98, .sprite = 171, .icon = 76 }, // cannon towers
	{ .type = 99, .sprite = 172, .icon = 78 },
	{ .type = 101, .sprite = 184, .icon = 80 }, // dark portal
	{ .type = 102, .sprite = 186, .icon = 82 }, // runestone
	{ .type = 103, .sprite = 273, .icon = 92 }, // walls while they are built, then they become a part of the map
	{ .type = 104, .sprite = 273, .icon = 93 },
	{ .type = 92, .sprite = 162, .icon = 74 }, // gold mine
	{ .type = 93, .sprite = 118, .icon = 79 }, // oil patch
	{ .type = 100, .sprite = 166, .icon = 81 }, // circle of power
	{ .type = 106 }, { .type = 107 }, { .type = 108 }, { .type = 109 }, // ruins, only in the full version
};

static bool is_naval(const int type) { return (type >= UNIT_TANKER && type <= UNIT_BATTLESHIP + 1) || type == UNIT_SUBMARINE || type == UNIT_SUBMARINE + 1; }
static bool is_flyer(const int type) { return (type >= UNIT_MACHINE && type <= UNIT_DRAGON) || type == UNIT_DAEMON || type == UNIT_EYE; }
static bool is_siege(const int type) { return type == UNIT_BALLISTA || type == UNIT_CATAPULT; } // ballista and catapult
static bool is_sapper(const int type) { return type == UNIT_DWARVES || type == UNIT_SAPPERS; } // demolition squad and sappers
// ships, flying units and catapults move on a grid of 2x2 tiles, the daemon walks like everybody else
static bool on_grid(const int type) { return is_naval(type) || is_siege(type) || (is_flyer(type) && type != UNIT_DAEMON); }

// The statistics have the layout of the UDTA chunk of the maps (without its first word). A map either uses the
// default values or brings its own ones.
enum { UNIT_DATA_SIZE = 5694 };
static void load_unit_data(const blob_t chunk) {
	blob_t d = res(ARC_MAIN, RES_UNIT_DATA);
	if (chunk.size > 2 && !rd16(chunk, 0)) d = (blob_t){ chunk.data + 2, chunk.size - 2 };
	if (d.size < UNIT_DATA_SIZE) fail("The unit data is damaged");
	for (int i = 0; i < (int)SDL_arraysize(INFO); i++) {
		info_t *u = &INFO[i];
		const size_t t = u->type;
		u->sight = (int)rd32(d, 1236 + t * 4);
		u->hp = (int)rd16(d, 1676 + t * 2);
		u->time = (int)rd8(d, 2006 + t);
		u->gold = (int)rd8(d, 2116 + t) * 10;
		u->lumber = (int)rd8(d, 2226 + t) * 10;
		u->oil = (int)rd8(d, 2336 + t) * 10;
		u->box = SDL_clamp(((int)rd16(d, 2886 + t * 4) + 1) / TILE, 1, 4);
		u->size = SDL_clamp((int)rd16(d, 2446 + t * 4), 1, 4);
		if (on_grid(u->type)) u->size = 2; // the data counts in cells of the grid for them
		u->range = (int)rd8(d, 3326 + t);
		u->react_computer = (int)rd8(d, 3436 + t);
		u->react_human = (int)rd8(d, 3546 + t);
		u->armor = (int)rd8(d, 3656 + t);
		u->basic = (int)rd8(d, 3986 + t);
		u->pierce = (int)rd8(d, 4096 + t);
		u->arms = rd8(d, 4206 + t) != 0;
		u->plates = rd8(d, 4316 + t) != 0;
		u->decay = (int)rd8(d, 4646 + t);
		u->threat = (int)rd8(d, 3876 + t);
		u->annoy = (int)rd8(d, 4756 + t);
		u->points = (int)rd16(d, 4924 + t * 2);
		u->missile = (int)rd8(d, 4426 + t);
		u->targets = (int)rd8(d, 5144 + t);
		u->flags = rd32(d, 5254 + t * 4);
	}
}

// the upgrades have the layout of the UGRD chunk, which works in the same way
static void load_upgrade_data(const blob_t chunk) {
	blob_t d = res(ARC_MAIN, RES_UPGRADE_DATA);
	if (chunk.size >= UPGRADE_SIZE + 2 && !rd16(chunk, 0)) d = (blob_t){ chunk.data + 2, chunk.size - 2 };
	if (d.size < UPGRADE_SIZE) return; // no upgrades
	for (int i = 0; i < UPGRADES; i++) {
		const size_t k = (size_t)i * 2;
		RESEARCH[i] = (info_t){ .time = (int)rd8(d, (size_t)i), .gold = (int)rd16(d, 52 + k), .lumber = (int)rd16(d, 156 + k), .oil = (int)rd16(d, 260 + k), .icon = (uint16_t)rd16(d, 364 + k) };
		RESEARCH_BIT[i] = rd32(d, 572 + 2 * k);
	}
}

// random numbers of the simulation, sounds use the global ones of SDL
static int sim_rand(const int n) { return SDL_rand_r(&state.game.seed, n); }

static int count_bits(int mask) {
	int count = 0;
	for (; mask; mask &= mask - 1) count++;
	return count;
}

static bool is_human(const int owner) { return state.net.active ? owner < NET_PLAYERS && (state.game.people >> owner & 1) : owner == state.game.player; }
static int side_of(const int owner) {
	if (state.game.computer[owner & 15].active) return state.game.computer[owner & 15].side;
	return state.net.active && owner < NET_PLAYERS ? state.net.side[owner] : state.game.race;
}

// has a human player explored this place
static bool knows(const int owner, const int at) { return state.net.active ? state.game.seen[at] >> owner & 1 : state.game.explored[at]; }

static const info_t *info(const int type) {
	for (int i = 0; i < (int)SDL_arraysize(INFO); i++) if (INFO[i].type == type) return &INFO[i];
	return nullptr;
}

static bool is_building(const int type) { return type >= UNIT_FARM; }
static bool is_transport(const int type) { return type == UNIT_TRANSPORT || type == UNIT_TRANSPORT + 1; }
static bool is_wall(const int type) { return type == UNIT_WALL || type == UNIT_WALL + 1; } // a building site of a wall
static bool is_tower(const int type) { return type >= UNIT_GUARD_TOWER && type <= UNIT_CANNON_TOWER + 1; }
static bool is_tanker(const int type) { return type == UNIT_TANKER || type == UNIT_TANKER + 1; }
static bool is_shipyard(const int type) { return type == UNIT_SHIPYARD || type == UNIT_SHIPYARD + 1; }
static bool is_refinery(const int type) { return type == UNIT_REFINERY || type == UNIT_REFINERY + 1; }
static bool is_platform(const int type) { return type == UNIT_PLATFORM || type == UNIT_PLATFORM + 1; }
static bool is_shore(const int type) { return type == UNIT_SHIPYARD || type == UNIT_SHIPYARD + 1 || type == UNIT_REFINERY || type == UNIT_REFINERY + 1 || (type & ~1) == UNIT_FOUNDRY; }
static bool is_inert(const int type) { return type == UNIT_MINE || type == UNIT_PATCH || type == UNIT_CIRCLE; }
static bool is_worker(const int type) { return type == UNIT_PEASANT || type == UNIT_PEON; }
static bool is_hall(const int type) { return type == UNIT_HALL || type == UNIT_HALL + 1 || (type >= UNIT_KEEP && type <= UNIT_CASTLE + 1); } // keeps and castles too
static bool is_mill(const int type) { return type == UNIT_MILL || type == UNIT_MILL + 1; }
static const info_t *unit_info(const unit_t *u) { return info(u->type); }
static bool is_archer(const int type) { return type == UNIT_ARCHER || type == UNIT_AXETHROWER || type == UNIT_RANGER || type == UNIT_BERSERKER || type == UNIT_ZULJIN; }

// The upgrades in the order of the data. Those of one kind follow each other: two steps for humans, then two for orcs.
enum { UP_SWORDS = 0, UP_ARROWS = 4, UP_SHIELDS = 8, UP_CANNONS = 12, UP_HULLS = 16, UP_SIEGE = 20,
	UP_RANGERS = 24, UP_LONGBOW, UP_SCOUTING, UP_MARKSMEN, UP_BERSERKERS, UP_LIGHT_AXES, UP_ORC_SCOUTING, UP_REGENERATION, UP_OGRE_MAGES, UP_PALADINS,
	UP_HEALING = 35, UP_EXORCISM, UP_FLAME_SHIELD, UP_SLOW = 39, UP_INVISIBILITY, UP_POLYMORPH, UP_BLIZZARD, UP_BLOODLUST = 44, UP_RAISE_DEAD,
	UP_WHIRLWIND = 47, UP_HASTE, UP_UNHOLY_ARMOR, UP_RUNES, UP_DECAY };

static bool has_upgrade(const int owner, const int id) { return state.game.researched[owner & 15] >> id & 1; }
// how many steps of a kind are finished, nobody has those of both races
static int steps_of(const int owner, const int kind) {
	int n = 0;
	for (int i = 0; i < 4; i++) n += has_upgrade(owner, kind + i);
	return n;
}

// an upgrade of rangers (id) or berserkers (id + 4)
static bool elite_upgrade(const unit_t *u, const int id) { return (u->type == UNIT_RANGER || u->type == UNIT_BERSERKER) && has_upgrade(u->owner, id + (u->type == UNIT_BERSERKER ? 4 : 0)); }

static int weapon_kind(const int type) { return is_naval(type) ? UP_CANNONS : is_siege(type) ? UP_SIEGE : is_archer(type) ? UP_ARROWS : UP_SWORDS; }
static int weapon_steps(const unit_t *u) { return unit_info(u)->arms ? steps_of(u->owner, weapon_kind(u->type)) : 0; }
static int armor_steps(const unit_t *u) { return unit_info(u)->plates ? steps_of(u->owner, is_naval(u->type) ? UP_HULLS : UP_SHIELDS) : 0; }

// what the upgrades add to the values of a unit
static int extra_damage(const unit_t *u) {
	const int kind = weapon_kind(u->type), step = kind == UP_CANNONS ? 5 : kind == UP_SIEGE ? 15 : kind == UP_ARROWS ? 1 : 2;
	return weapon_steps(u) * step;
}
static int extra_armor(const unit_t *u) { return armor_steps(u) * (is_naval(u->type) ? 5 : 2); }
static bool is_marksman(const unit_t *u) { return u->type == UNIT_RANGER && has_upgrade(u->owner, UP_MARKSMEN); }

// The damage of a unit against an armor. Better arrows and axes always pierce it, all other weapons have to get through
// with their upgrades. Nothing stops the arrows of a trained marksman.
static int might_of(const unit_t *u, const int armor) {
	const info_t *from = unit_info(u);
	const bool arrows = weapon_kind(u->type) == UP_ARROWS;
	int basic = from->basic + (arrows ? 0 : extra_damage(u)), pierce = from->pierce + (arrows ? extra_damage(u) : 0);
	if (is_marksman(u)) { pierce += basic; basic = 0; }
	const int rage = u->bloodlust ? 2 : 1;
	return SDL_min(SDL_max(basic * rage - armor, 0) + pierce * rage, 255);
}
// a hit takes between a half and all of the damage
static int vary(const int power) { const int half = (power + 1) / 2; return half + sim_rand(half + 1); }
static int extra_range(const unit_t *u) { return elite_upgrade(u, UP_LONGBOW); }
static int extra_sight(const unit_t *u) { return elite_upgrade(u, UP_SCOUTING) ? 3 : 0; }
static int range_of(const unit_t *u) { return unit_info(u)->range + extra_range(u); }
static int sight_of(const unit_t *u) { return unit_info(u)->sight + extra_sight(u); }

// every upgrade which helps a unit raises its level
static int level_of(const unit_t *u) {
	const bool elite = u->type == UNIT_RANGER || u->type == UNIT_BERSERKER || u->type == UNIT_PALADIN || u->type == UNIT_OGRE_MAGE;
	return 1 + elite + weapon_steps(u) + armor_steps(u) + elite_upgrade(u, UP_LONGBOW) + elite_upgrade(u, UP_SCOUTING) + elite_upgrade(u, UP_MARKSMEN);
}

// archers, axethrowers, knights and ogres are replaced by better units
static int promoted(const int owner, const int type) {
	switch (type) {
		case UNIT_KNIGHT: return has_upgrade(owner, UP_PALADINS) ? UNIT_PALADIN : type;
		case UNIT_OGRE: return has_upgrade(owner, UP_OGRE_MAGES) ? UNIT_OGRE_MAGE : type;
		case UNIT_ARCHER: return has_upgrade(owner, UP_RANGERS) ? UNIT_RANGER : type;
		case UNIT_AXETHROWER: return has_upgrade(owner, UP_BERSERKERS) ? UNIT_BERSERKER : type;
		default: return type;
	}
}
// the common unit behind the better ones and the heroes
static int plain_type(const int type) {
	switch (type) {
		case UNIT_PALADIN: case UNIT_OGRE_MAGE: return type - 6;
		case UNIT_MILITIA: case UNIT_MILITIA + 1: return type - 14;
		case UNIT_RANGER: case UNIT_BERSERKER: return type - 10;
		case 49: return UNIT_OGRE;
		case 50: case 52: return UNIT_KNIGHT;
		case 51: return UNIT_DEATH_KNIGHT;
		case UNIT_ZULJIN: return UNIT_AXETHROWER;
		default: return type;
	}
}
// whose spells does a unit cast, some heroes are magicians
static int caster_of(const int type) { return type == 49 ? 13 : type == 51 ? 11 : type == 52 ? 12 : type; }
static bool knows_spell(const unit_t *u, const int spell) { return state.game.spells[u->owner] >> spell & 1 || u->type == 49; } // Cho'gall needs no research

// The game ticks which the original needs for the time value of the unit data: a construction site advances with
// every tick and needs 12 ticks per time unit and 12 more. Training counts two steps per time unit, but buildings
// only act with every fifth tick (the rate of their idle animation script).
static int build_ticks(const info_t *what) { return 12 * (what->time + 1); }
static int train_ticks(const info_t *what) { return 10 * what->time; }

// find a chunk of a map file
static blob_t pud_chunk(const blob_t f, const char *name) {
	for (size_t p = 0; p + 8 <= f.size;) {
		const size_t size = rd32(f, p + 4);
		if (size > f.size - p - 8) break;
		if (!memcmp(f.data + p, name, 4)) return (blob_t){ f.data + p + 8, size };
		p += 8 + size;
	}
	return (blob_t){};
}

// a new game starts with the places of the function keys at the current one
static void reset_marks(void) {
	memset(state.group, 0, sizeof(state.group)); state.group_age = 0;
	for (int i = 0; i < 3; i++) { state.mark[i][0] = state.game.cam_x; state.mark[i][1] = state.game.cam_y; }
}

// keep the camera inside of the map
static void move_camera(const int x, const int y) {
	const int w = state.game.width * TILE - VIEW_W, h = state.game.height * TILE - VIEW_H;
	state.game.cam_x = clampi(x, 0, w > 0 ? w : 0);
	state.game.cam_y = clampi(y, 0, h > 0 ? h : 0);
}

// show a message in the status line
static void message(const char *text) {
	SDL_snprintf(state.game.message, sizeof(state.game.message), "%s", text);
	state.game.message_ticks = TICK_RATE * 4;
}

// put a name into a text of the data files
static void insert_name(char *line, const size_t size, const char *text, const char *name) {
	const char *mark = SDL_strstr(text, "%s");
	SDL_snprintf(line, size, "%.*s%s%s", mark ? (int)(mark - text) : 0, text, name, mark ? mark + 2 : "");
}

static void tell_player(const int player, const int text, const char *english) {
	char line[96];
	insert_name(line, sizeof(line), localized(STR_MESSAGES, text, english), state.game.names[player]);
	message(line);
}


//==[[ Map Routines ]]==================================================================================================

static bool on_map(const int x, const int y) { return x >= 0 && y >= 0 && x < state.game.width && y < state.game.height; }

// the tile numbers tell the kind of terrain, mixed tiles have a second digit
static bool is_tree(const int x, const int y) {
	if (!on_map(x, y)) return false;
	const int tile = state.game.map[y * state.game.width + x];
	return (tile >> 4) == 0x07 || (tile >> 8) == 0x07;
}

static bool is_rock(const int x, const int y) {
	if (!on_map(x, y)) return false;
	const int tile = state.game.map[y * state.game.width + x];
	return (tile >> 4) == 0x08 || (tile >> 8) == 0x04;
}

static bool is_ground(const int x, const int y) {
	if (!on_map(x, y)) return false;
	const int tile = state.game.map[y * state.game.width + x];
	const int kind = tile >> 8 ? tile >> 8 : tile >> 4;
	return tile >> 8 ? kind == 3 || kind == 5 || kind == 6 : kind >= 3 && kind <= 6;
}

static bool is_water(const int x, const int y) {
	if (!on_map(x, y)) return false;
	const int tile = state.game.map[y * state.game.width + x];
	return tile >> 8 ? tile >> 8 == 1 : tile >> 4 == 1 || tile >> 4 == 2;
}

// The tileset has flags for each group of tiles behind its 16 big tiles: 0x01 land, 0x02 corner of the coast, 0x40 water,
// 0x80 blocked and 0x10 for the sand, which carries no buildings.
static bool is_solid(const int x, const int y) {
	if (!is_ground(x, y)) return false;
	const int tile = state.game.map[y * state.game.width + x];
	return !(rd16(res(ARC_MAIN, state.game.tiles + 3), (size_t)(tile >> 4) * 42 + 40) & 0x10);
}

static bool is_coast_edge(const int x, const int y) { return on_map(x, y) && state.game.map[y * state.game.width + x] >> 8 == 2; }

// mark the tiles of a unit as used or free
static void occupy(const int i, const bool on) {
	const unit_t *u = &state.game.unit[i];
	const int size = unit_info(u)->size;
	if (u->type == UNIT_CIRCLE || is_flyer(u->type)) return; // units walk onto it or below them
	for (int y = u->y; y < u->y + size; y++) for (int x = u->x; x < u->x + size; x++) {
		if (!on_map(x, y)) continue;
		uint16_t *o = &state.game.occupied[y * state.game.width + x];
		if (on) *o = (uint16_t)(i + 1);
		else if (*o == i + 1) *o = 0; // somebody else may stand above a corpse
	}
}

static bool is_free(const int x, const int y) { return is_ground(x, y) && !state.game.occupied[y * state.game.width + x]; }
// ships move on water, everything else on land
static bool is_open(const bool naval, const int x, const int y) { return (naval ? is_water(x, y) : is_ground(x, y)) && !state.game.occupied[y * state.game.width + x]; }

// distance of a square of tiles to another one
static int square_distance(const int x, const int y, const int side, const int left, const int top, const int size) {
	const int dx = SDL_max(SDL_max(left - (x + side - 1), x - (left + size - 1)), 0);
	const int dy = SDL_max(SDL_max(top - (y + side - 1), y - (top + size - 1)), 0);
	return SDL_max(dx, dy);
}

static int unit_distance(const unit_t *u, const int left, const int top, const int size) {
	return square_distance(u->x, u->y, unit_info(u)->size, left, top, size);
}

// ships cannot come as close to buildings and resources as units on land, their grid may be in the way
static int reach(const unit_t *u) { return on_grid(u->type) ? 2 : 1; }

// can a unit of this kind be at this position
static bool can_stand(const int type, const int x, const int y) {
	if (!on_grid(type)) return is_flyer(type) ? on_map(x, y) : is_open(false, x, y);
	if (!on_map(x, y) || !on_map(x + 1, y + 1)) return false;
	if (is_flyer(type)) return true; // they fly past each other
	const bool naval = is_naval(type);
	return is_open(naval, x, y) && is_open(naval, x + 1, y) && is_open(naval, x, y + 1) && is_open(naval, x + 1, y + 1);
}

static const int DIR_X[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, DIR_Y[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };

// find the first step towards a position which is near enough to the goal, or as near as possible
static int find_step(const unit_t *u, const int left, const int top, const int size, const int range) {
	static uint16_t queue[MAP_MAX * MAP_MAX];
	static uint8_t first[MAP_MAX * MAP_MAX];
	const int w = state.game.width, side = unit_info(u)->size, stride = on_grid(u->type) ? 2 : 1;
	memset(first, 0, (size_t)(w * state.game.height));
	int head = 0, tail = 0, best = -1, best_distance = unit_distance(u, left, top, size) * 1000;
	queue[tail++] = (uint16_t)(u->y * w + u->x);
	first[u->y * w + u->x] = 255;
	while (head < tail) {
		const int c = queue[head++], x = c % w, y = c / w;
		if (c != u->y * w + u->x) {
			const int d = square_distance(x, y, side, left, top, size);
			if (d <= range) return first[c] - 1;
			if (d * 1000 + abs(x - left) + abs(y - top) < best_distance) { best_distance = d * 1000 + abs(x - left) + abs(y - top); best = c; }
		}
		for (int k = 0; k < 8; k++) {
			const int d = (k & 3) * 2 + (k > 3), nx = x + DIR_X[d] * stride, ny = y + DIR_Y[d] * stride, n = ny * w + nx; // straight lines first
			if (!on_map(nx, ny) || first[n] || !can_stand(u->type, nx, ny)) continue;
			first[n] = first[c] == 255 ? (uint8_t)(d + 1) : first[c];
			queue[tail++] = (uint16_t)n;
		}
	}
	return best < 0 ? -1 : first[best] - 1;
}


// every tile of the map has a big tile (megatile) of the tileset
static int tile_mega(const int tile) {
	return (int)rd16(res(ARC_MAIN, state.game.tiles + 3), (size_t)(tile >> 4) * 42 + (size_t)(tile & 15) * 2);
}

// side of the wall on a tile: 1 for humans, 2 for orcs, 0 if there is none
static int wall_at(const int x, const int y) {
	if (!on_map(x, y)) return 0;
	const int tile = state.game.map[y * state.game.width + x], kind = tile >> 8 ? tile >> 8 : tile >> 4;
	if (tile >> 8) return kind == 8 ? 1 : kind == 9 ? 2 : 0;
	return kind == 9 || kind == 11 ? 1 : kind == 10 || kind == 12 ? 2 : 0;
}

// a pixel of a megatile, 4x4 small tiles of 8x8 pixels make a big one
static uint8_t mega_pixel(const size_t index, const int x, const int y) {
	const blob_t mega = res(ARC_MAIN, state.game.tiles + 1), mini = res(ARC_MAIN, state.game.tiles + 2);
	const uint32_t part = rd16(mega, index * 32 + (size_t)((y / 8) * 4 + x / 8) * 2);
	const int u = part & 2 ? 7 - x % 8 : x % 8, v = part & 1 ? 7 - y % 8 : y % 8;
	return (uint8_t)rd8(mini, (size_t)(part >> 2) * 64 + (size_t)(v * 8 + u));
}

static void mega_pixels(const size_t index, uint8_t *pixels) {
	for (int y = 0; y < TILE; y++) for (int x = 0; x < TILE; x++) pixels[y * TILE + x] = mega_pixel(index, x, y);
}


//==[[ Unit Routines ]]=================================================================================================

// every unit type has a table with the scripts of its animations
static uint16_t script_start(const int type, const int anim) {
	const blob_t b = res(ARC_MAIN, ids->scripts);
	return (uint16_t)rd16(b, rd16(b, (size_t)type * 2) + (size_t)anim * 2);
}

static void set_anim(unit_t *u, const int anim) {
	if (u->anim == anim) return;
	u->anim = (uint8_t)anim; u->pc = script_start(u->type, anim); u->sleep = 0;
}

// The unit data also has a table with the pictures: one row for everything which looks the same everywhere and one for
// each tileset. Behind the units it goes on with the goods of the workers and the building sites.
static int look_of(const int number) {
	const blob_t d = res(ARC_MAIN, RES_UNIT_DATA);
	enum { ROWS = 220, ROW = 127 * 2, NOTHING = 0xffff };
	int id = (int)rd16(d, ROWS + (size_t)number * 2);
	if (id == NOTHING) id = (int)rd16(d, ROWS + (size_t)(1 + state.game.era) * ROW + (size_t)number * 2);
	return id == NOTHING ? 0 : (id & 0x7fff) - 1000; // the other bit marks pictures which are shared
}

// the shareware only has the winter
static int unit_sprite(const info_t *type) { return ids->full ? look_of(type->type) : type->sprite; }

// the first half of a construction, every type knows its building site
static int site_sprite(const int type) { return look_of(LOOK_SITES + (int)rd16(res(ARC_MAIN, RES_UNIT_DATA), (size_t)type * 2)); }

// new magicians have some mana, units which do not live forever start with all of it and lose it
static void start_magic(unit_t *u) {
	const info_t *type = unit_info(u);
	u->mana = type->flags & FLAG_MAGIC ? MANA_START : type->decay ? MANA_MAX : 0;
	u->pulse = (uint8_t)(type->flags & FLAG_MAGIC ? MANA_TICKS : type->decay);
}

static int add_unit(const int type, const int owner, const int x, const int y) {
	auto g = &state.game;
	int i = 0;
	while (i < g->units && g->unit[i].used) i++;
	if (i >= UNITS_MAX || !info(type)) return -1;
	if (i == g->units) g->units++;
	int px = x, py = y;
	if (on_grid(type)) {
		px &= ~1; py &= ~1;
		// a catapult of a map may stand where its cell of the grid is not free
		static const int8_t around[][2] = { { 0, 0 }, { 2, 0 }, { 0, 2 }, { 2, 2 }, { -2, 0 }, { 0, -2 }, { -2, -2 }, { 2, -2 }, { -2, 2 } };
		if (is_siege(type)) for (int k = 0; k < (int)SDL_arraysize(around); k++) {
			if (!can_stand(type, px + around[k][0], py + around[k][1])) continue;
			px += around[k][0]; py += around[k][1];
			break;
		}
	}
	g->unit[i] = (unit_t){ .used = true, .type = (uint8_t)type, .owner = (uint8_t)owner, .color = (uint8_t)owner, .x = (int16_t)px, .y = (int16_t)py, .hp = info(type)->hp, .dir = 4, .target = -1, .mine = -1 };
	g->plan[i] = (plan_t){};
	if (type < UNIT_FARM) set_anim(&g->unit[i], ANIM_STILL); // only units are animated
	start_magic(&g->unit[i]);
	occupy(i, true);
	return i;
}

static void set_order(unit_t *u, const int order, const int x, const int y, const int target) {
	u->order = (uint8_t)order; u->tx = (int16_t)x; u->ty = (int16_t)y; u->target = (int16_t)target; u->timer = 0; u->wait = 0; u->blocked = 0; u->eager = false;
}

// The statistics show how many units a player had, which are the living and the lost ones. Somebody else who destroys one
// gets points for it, killer is -1 if there is nobody.
static void count_loss(const unit_t *u, const int killer) {
	auto g = &state.game;
	const bool building = is_building(u->type);
	g->stat[u->owner][building ? STAT_BUILDINGS : STAT_UNITS]++;
	if (killer < 0 || killer == u->owner) return;
	g->stat[killer][building ? STAT_RAZINGS : STAT_KILLS]++;
	g->points[killer] += unit_info(u)->points;
}

// a unit belongs to the last selection only
static void forget_group(const int i) {
	for (int n = 0; n < GROUPS_MAX; n++) for (int k = 0; k < SELECT_MAX; k++) if (state.group[n].unit[k] == i + 1) state.group[n].unit[k] = 0;
}

static void remove_unit(const int i) {
	auto g = &state.game;
	for (int k = 0; k < g->units; k++) { // the passengers go down with their transport
		if (!g->unit[k].used || g->unit[k].order != ORDER_ABOARD || g->unit[k].target != i) continue;
		g->unit[k].used = false;
		g->stat[g->unit[k].owner][STAT_UNITS]++;
	}
	if (!g->unit[i].hidden) occupy(i, false);
	g->unit[i].used = false;
	forget_group(i);
	for (int k = 0; k < g->units; k++) {
		if (g->unit[k].target == i) g->unit[k].target = -1;
		if (g->unit[k].mine == i) g->unit[k].mine = -1;
	}
	for (int k = 0; k < g->selected; k++) {
		if (g->select[k] != i) continue;
		memmove(&g->select[k], &g->select[k + 1], (size_t)(g->selected - k - 1) * sizeof(g->select[0]));
		g->selected--; k--;
	}
}

// find a free place for a unit around a building
static bool find_place(const unit_t *b, const int type, const int range, int *x, int *y) {
	const bool grid = on_grid(type);
	const int size = unit_info(b)->size, side = grid ? 2 : 1;
	for (int r = 1; r <= range; r++) {
		for (int v = b->y + size - 1 + r; v >= b->y - r - side + 1; v--) for (int u = b->x - r - side + 1; u < b->x + size + r; u++) {
			if (grid && (u | v) & 1) continue;
			if (square_distance(u, v, side, b->x, b->y, size) == r && can_stand(type, u, v)) { *x = u; *y = v; return true; }
		}
	}
	return false;
}

static bool find_exit(const unit_t *b, const int type, int *x, int *y) { return find_place(b, type, is_siege(type) ? 9 : 5, x, y); } // catapults need more space

// does a player own as many units as possible
static bool is_full(const int owner) {
	int count[NET_PLAYERS] = {}, players = 0;
	if (owner >= NET_PLAYERS) return false;
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *u = &state.game.unit[i];
		if (u->used && !u->dying && u->owner < NET_PLAYERS && !count[u->owner]++) players++;
	}
	return count[owner] >= UNIT_LIMIT / SDL_max(players, 1);
}

static int cargo(const int transport) {
	int n = 0;
	for (int i = 0; i < state.game.units; i++) n += state.game.unit[i].used && state.game.unit[i].order == ORDER_ABOARD && state.game.unit[i].target == transport;
	return n;
}

// put all passengers onto the land next to the transport
static bool is_aboard(const int i, const int transport) {
	const unit_t *u = &state.game.unit[i];
	return u->used && u->order == ORDER_ABOARD && u->target == transport;
}

// false if there is no coast
static bool unload_unit(const int transport, const int i) {
	const unit_t *t = &state.game.unit[transport];
	unit_t *u = &state.game.unit[i];
	int x, y;
	if (!find_exit(t, u->type, &x, &y) || square_distance(x, y, unit_info(u)->size, t->x, t->y, unit_info(t)->size) > SHORE_REACH) return false;
	u->x = (int16_t)x; u->y = (int16_t)y; u->ox = u->oy = 0; u->hidden = false;
	set_order(u, ORDER_STOP, 0, 0, -1);
	occupy(i, true);
	return true;
}

static void unload(const int transport) {
	for (int i = 0; i < state.game.units; i++) if (is_aboard(i, transport) && !unload_unit(transport, i)) return;
}

// hidden units are inside of a building or a mine
static void hide(const int i) {
	auto g = &state.game;
	occupy(i, false);
	g->unit[i].hidden = true;
	for (int k = 0; k < g->selected; k++) { // they are not selected anymore
		if (g->select[k] != i) continue;
		memmove(&g->select[k], &g->select[k + 1], (size_t)(g->selected - k - 1) * sizeof(g->select[0]));
		g->selected--; k--;
	}
}

static void unhide(const int i, const unit_t *from) {
	unit_t *u = &state.game.unit[i];
	int x = u->x, y = u->y;
	find_exit(from, u->type, &x, &y);
	u->x = (int16_t)x; u->y = (int16_t)y; u->ox = u->oy = 0; u->hidden = false;
	occupy(i, true);
}

// count the food of a side
static int food_supply(const int owner) {
	int n = 0;
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *u = &state.game.unit[i];
		if (u->used && u->owner == owner && !u->built && !u->dying) n += u->type == UNIT_FARM || u->type == UNIT_FARM + 1 ? 4 : is_hall(u->type);
	}
	return n;
}

static int food_used(const int owner) {
	int n = 0;
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *u = &state.game.unit[i];
		if (u->used && u->owner == owner && !u->dying) n += (!is_building(u->type) && u->type != UNIT_EYE && u->type != UNIT_SKELETON) + (u->train && !is_building(u->train - 1));
	}
	return n;
}

// check if the player has enough resources and tell him what is missing
static bool can_pay(const int owner, const info_t *what) {
	const bool me = owner == state.game.player;
	if (state.game.gold[owner] < what->gold) { if (me) message(localized(STR_UNITS, 387, "Not enough gold... mine more gold.")); return false; }
	if (state.game.lumber[owner] < what->lumber) { if (me) message(localized(STR_UNITS, 388, "Not enough lumber... chop more wood.")); return false; }
	if (state.game.oil[owner] < what->oil) { if (me) message(localized(STR_UNITS, 389, "Not enough oil... drill for more oil.")); return false; }
	return true;
}

static void pay(const int owner, const info_t *what, const int sign) {
	state.game.gold[owner] -= what->gold * sign;
	state.game.lumber[owner] -= what->lumber * sign;
	state.game.oil[owner] -= what->oil * sign;
}

// the oil patch on a tile or -1
static int patch_at(const int x, const int y) {
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *u = &state.game.unit[i];
		if (u->used && u->type == UNIT_PATCH && x >= u->x && x < u->x + 3 && y >= u->y && y < u->y + 3) return i;
	}
	return -1;
}

// platforms are placed on the patch below the mouse
static void place_position(const int type, int *x, int *y) {
	const int patch = is_platform(type) ? patch_at(*x, *y) : -1;
	if (patch >= 0) { *x = state.game.unit[patch].x; *y = state.game.unit[patch].y; }
}

// the ruins of a building lie on the ground for a while, at the coast it is only rubble in the water
static void leave_ruin(const unit_t *b) {
	if (!ids->full) return;
	const int i = add_unit(UNIT_RUIN + unit_info(b)->size - 1, b->owner, b->x, b->y);
	if (i < 0) return;
	unit_t *u = &state.game.unit[i];
	occupy(i, false);
	u->color = b->color; u->hp = 0; u->dying = 2;
	u->pc = script_start(u->type, unit_info(b)->flags & FLAGS_AFLOAT ? 5 : 4);
}

// the oil patch shows up again when a platform is gone
static void remove_building(const int i) {
	const unit_t b = state.game.unit[i];
	remove_unit(i);
	leave_ruin(&b);
	if (!is_platform(b.type) || b.value <= 0) return;
	const int patch = add_unit(UNIT_PATCH, NEUTRAL, b.x, b.y);
	if (patch >= 0) state.game.unit[patch].value = b.value;
}

// may a single tile carry a part of a building
static bool is_known(const int x, const int y, const int builder) {
	const int owner = state.game.unit[builder].owner; // the computer knows the whole map
	return !is_human(owner) || knows(owner, y * state.game.width + x);
}

static bool fits_tile(const int type, const int x, const int y, const int builder, const int patch) {
	if (!on_map(x, y) || !is_known(x, y, builder)) return false;
	if (is_shore(type)) { // half in the water, but never on sand or grass
		if (!is_water(x, y) && !is_coast_edge(x, y)) return false;
	} else if (!(is_platform(type) ? is_water(x, y) : is_solid(x, y))) return false;
	const int o = state.game.occupied[y * state.game.width + x];
	return !o || o - 1 == builder || o - 1 == patch;
}

// is a place too close to a gold mine, or to the oil
static bool is_near(const int x, const int y, const int size, const bool oil, const int range) {
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *u = &state.game.unit[i];
		if (!u->used || u->dying || !(oil ? u->type == UNIT_PATCH || is_platform(u->type) : u->type == UNIT_MINE)) continue;
		const int other = unit_info(u)->size + range;
		if (x < u->x + other && u->x < x + size + range && y < u->y + other && u->y < y + size + range) return true;
	}
	return false;
}

// Why a building cannot be placed, with the order of the original if there is more than one reason.
enum { SITE_FINE, SITE_OUTSIDE, SITE_BLOCKED, SITE_MINE, SITE_OIL, SITE_INLAND, SITE_NO_PATCH, SITE_UNKNOWN };

static int check_site(const int type, const int x, const int y, const int builder) {
	const int size = info(type)->size;
	const int patch = is_platform(type) ? patch_at(x, y) : -1;
	const bool shore = is_shore(type);
	if (!on_map(x, y) || !on_map(x + size - 1, y + size - 1)) return SITE_OUTSIDE;
	int problem = SITE_FINE;
	if (is_hall(type) && is_near(x, y, size, false, 3)) problem = SITE_MINE;
	if (shore && (type & ~1) != UNIT_FOUNDRY && is_near(x, y, size, true, 4)) problem = SITE_OIL;
	if (is_platform(type) && (patch < 0 || state.game.unit[patch].x != x || state.game.unit[patch].y != y)) problem = SITE_NO_PATCH;
	bool wet = false, dry = false;
	for (int v = y; v < y + size; v++) for (int u = x; u < x + size; u++) {
		if (!is_known(u, v, builder)) problem = SITE_UNKNOWN;
		else if (!problem && !fits_tile(type, u, v, builder, patch)) problem = SITE_BLOCKED;
		wet |= is_water(u, v); dry |= is_coast_edge(u, v);
	}
	return shore && !(wet && dry) ? SITE_INLAND : problem;
}

static bool can_build(const int type, const int x, const int y, const int builder) { return check_site(type, x, y, builder) == SITE_FINE; }

static void tell_site(const int problem) {
	static const struct { int entry; const char *text; } texts[] = {
		[SITE_OUTSIDE] = { 390, "You cannot build off the map." }, [SITE_BLOCKED] = { 391, "You cannot build there." },
		[SITE_MINE] = { 395, "Too close to a gold mine." }, [SITE_OIL] = { 396, "Too close to an oil patch." },
		[SITE_INLAND] = { 392, "This building has to be at the coast." }, [SITE_NO_PATCH] = { 394, "An oil platform needs an oil patch." },
		[SITE_UNKNOWN] = { 393, "You have to explore this place first." },
	};
	message(localized(STR_UNITS, texts[problem].entry, texts[problem].text));
}

static void train_unit(const int i, int type) {
	unit_t *b = &state.game.unit[i];
	if (b->built || b->train || b->research) return;
	type = promoted(b->owner, type);
	if (food_used(b->owner) >= food_supply(b->owner)) { if (b->owner == state.game.player) message(localized(STR_UNITS, 386, "Not enough food... build more farms.")); return; }
	if (!can_pay(b->owner, info(type))) return;
	pay(b->owner, info(type), 1);
	b->train = (uint8_t)(type + 1); b->timer = 0;
}

// a building becomes a stronger one, this works like training
static void upgrade_building(const int i, const int type) {
	unit_t *b = &state.game.unit[i];
	if (b->built || b->train || b->research || !can_pay(b->owner, info(type))) return;
	pay(b->owner, info(type), 1);
	b->train = (uint8_t)(type + 1); b->timer = 0;
}

static bool has_building(int owner, int type);

// The tech tree: the buildings which are needed for a unit or a building, taken from the conditions of the buttons in
// WAR2.EXE. A castle counts as a keep.
static bool has_needed(const int owner, const int type) {
	static const struct { uint8_t type, needs[3]; } tree[] = {
		{ UNIT_BALLISTA, { UNIT_MILL, UNIT_SMITH } }, { UNIT_KNIGHT, { UNIT_STABLES, UNIT_SMITH } }, { UNIT_ARCHER, { UNIT_MILL } },
		{ UNIT_TRANSPORT, { UNIT_FOUNDRY } }, { UNIT_BATTLESHIP, { UNIT_FOUNDRY } }, { UNIT_SUBMARINE, { UNIT_INVENTOR } },
		{ UNIT_MACHINE, { UNIT_INVENTOR, UNIT_MILL } }, { UNIT_DWARVES, { UNIT_INVENTOR } },
		{ UNIT_KEEP, { UNIT_BARRACKS } }, { UNIT_CASTLE, { UNIT_STABLES, UNIT_MILL, UNIT_SMITH } }, { UNIT_GUARD_TOWER, { UNIT_MILL } }, { UNIT_CANNON_TOWER, { UNIT_SMITH } },
		{ UNIT_SHIPYARD, { UNIT_MILL } }, { UNIT_FOUNDRY, { UNIT_SHIPYARD } }, { UNIT_REFINERY, { UNIT_SHIPYARD } },
		{ UNIT_STABLES, { UNIT_KEEP } }, { UNIT_INVENTOR, { UNIT_KEEP } },
		{ UNIT_CHURCH, { UNIT_CASTLE } }, { UNIT_AVIARY, { UNIT_CASTLE } }, { UNIT_MAGE_TOWER, { UNIT_CASTLE } },
	};
	for (int i = 0; i < (int)SDL_arraysize(tree); i++) {
		if (tree[i].type != (plain_type(type) & ~1)) continue;
		for (int k = 0; k < 3; k++) {
			const int house = tree[i].needs[k];
			if (house && !has_building(owner, house) && !(house == UNIT_KEEP && has_building(owner, UNIT_CASTLE))) return false;
		}
	}
	return true;
}

// Where the upgrades are researched. Each entry has the building, the button, the upgrades of humans and orcs, the
// number of steps which follow each other and the labels.
typedef struct research_t {
	uint8_t house, slot, id[2], steps;
	uint16_t label[2];
} research_t;

static const research_t RESEARCHES[] = {
	{ UNIT_SMITH, 0, { UP_SWORDS, UP_SWORDS + 2 }, 2, { 277, 278 } },
	{ UNIT_SMITH, 1, { UP_SHIELDS, UP_SHIELDS + 2 }, 2, { 281, 282 } },
	{ UNIT_SMITH, 2, { UP_SIEGE + 2, UP_SIEGE }, 2, { 295, 294 } }, // here the orcs come first
	{ UNIT_MILL, 0, { UP_ARROWS, UP_ARROWS + 2 }, 2, { 280, 279 } },
	{ UNIT_MILL, 3, { UP_RANGERS, UP_BERSERKERS }, 1, { 286, 290 } },
	{ UNIT_MILL, 3, { UP_SCOUTING, UP_ORC_SCOUTING }, 1, { 288, 292 } },
	{ UNIT_MILL, 4, { UP_LONGBOW, UP_LIGHT_AXES }, 1, { 287, 291 } },
	{ UNIT_MILL, 5, { UP_MARKSMEN, UP_REGENERATION }, 1, { 289, 293 } },
	{ UNIT_FOUNDRY, 0, { UP_CANNONS, UP_CANNONS + 2 }, 2, { 283, 283 } },
	{ UNIT_FOUNDRY, 1, { UP_HULLS, UP_HULLS + 2 }, 2, { 284, 284 } },
	{ UNIT_CHURCH, 0, { UP_PALADINS, UP_OGRE_MAGES }, 1, { 318, 319 } },
	{ UNIT_CHURCH, 0, { UP_HEALING, UP_BLOODLUST }, 1, { 333, 337 } }, // the spells
	{ UNIT_CHURCH, 1, { UP_EXORCISM, UP_RUNES }, 1, { 335, 330 } },
	{ UNIT_MAGE_TOWER, 1, { UP_SLOW, UP_HASTE }, 1, { 322, 328 } },
	{ UNIT_MAGE_TOWER, 2, { UP_FLAME_SHIELD, UP_RAISE_DEAD }, 1, { 321, 339 } },
	{ UNIT_MAGE_TOWER, 3, { UP_INVISIBILITY, UP_WHIRLWIND }, 1, { 323, 331 } },
	{ UNIT_MAGE_TOWER, 4, { UP_POLYMORPH, UP_UNHOLY_ARMOR }, 1, { 324, 329 } },
	{ UNIT_MAGE_TOWER, 5, { UP_BLIZZARD, UP_DECAY }, 1, { 325, 326 } },
};

// the next step of an entry which a player can research, -1 if there is none
static int next_upgrade(const int owner, const research_t *r) {
	const auto g = &state.game;
	int id = r->id[side_of(owner) & 1], left = r->steps;
	while (left && has_upgrade(owner, id)) { id++; left--; }
	if (!left || !RESEARCH[id].icon) return -1;
	const uint32_t allowed = r->house == UNIT_CHURCH || r->house == UNIT_MAGE_TOWER ? g->spells_allowed[owner] : g->upgrades_allowed[owner];
	if (!(allowed & RESEARCH_BIT[id])) return -1;
	if (id == UP_RANGERS || id == UP_BERSERKERS) { if (!has_building(owner, UNIT_KEEP) && !has_building(owner, UNIT_CASTLE)) return -1; } // a keep
	else if ((id == UP_HEALING || id == UP_EXORCISM) && !has_upgrade(owner, UP_PALADINS)) return -1;
	else if ((id == UP_BLOODLUST || id == UP_RUNES) && !has_upgrade(owner, UP_OGRE_MAGES)) return -1;
	else if (id > UP_RANGERS && id < UP_OGRE_MAGES && !has_upgrade(owner, id < UP_BERSERKERS ? UP_RANGERS : UP_BERSERKERS)) return -1;
	for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == owner && g->unit[i].research == id + 1) return -1; // in another building
	return id;
}

static void start_research(const int i, const int id) {
	unit_t *b = &state.game.unit[i];
	if (b->built || b->train || b->research) return;
	for (int k = 0; k < (int)SDL_arraysize(RESEARCHES); k++) {
		if (RESEARCHES[k].house != (b->type & ~1) || next_upgrade(b->owner, &RESEARCHES[k]) != id) continue;
		if (!can_pay(b->owner, &RESEARCH[id])) return;
		pay(b->owner, &RESEARCH[id], 1);
		b->research = (uint8_t)(id + 1); b->timer = 0;
		return;
	}
}

// the upgrade works at once for all units of the player
static void finish_research(const int owner, const int id) {
	auto g = &state.game;
	g->researched[owner] |= 1ull << id;
	if (id >= UP_HEALING) g->spells[owner] |= RESEARCH_BIT[id];
	for (int i = 0; i < g->units; i++) {
		unit_t *u = &g->unit[i];
		if (!u->used || u->dying || u->owner != owner) continue;
		if (u->train) u->train = (uint8_t)(promoted(owner, u->train - 1) + 1);
		const int type = promoted(owner, u->type);
		if (type == u->type) continue;
		u->hp += info(type)->hp - unit_info(u)->hp;
		u->type = (uint8_t)type;
		start_magic(u);
		const int anim = u->anim;
		u->anim = ANIM_NONE; set_anim(u, anim); // it has scripts of its own
	}
}

// Cancel the training, the research or the construction of a building. Only the latter does not return everything: three
// quarters of the gold and the lumber, but no oil.
static void cancel_building(const int i) {
	unit_t *b = &state.game.unit[i];
	if (b->train) { pay(b->owner, info(b->train - 1), -1); b->train = 0; return; }
	if (b->research) { pay(b->owner, &RESEARCH[b->research - 1], -1); b->research = 0; return; }
	if (!b->built) return;
	state.game.gold[b->owner] += unit_info(b)->gold * 3 / 4;
	state.game.lumber[b->owner] += unit_info(b)->lumber * 3 / 4;
	for (int k = 0; k < state.game.units; k++) {
		unit_t *u = &state.game.unit[k];
		if (u->used && u->hidden && u->order == ORDER_BUILD && u->target == i) { unhide(k, b); set_order(u, ORDER_STOP, 0, 0, -1); }
	}
	remove_building(i);
}


//==[[ Sound Routines ]]================================================================================================

// Entries of SFXDAT.SUD, the second entry of the archive lists their names. Speech exists for humans and orcs in
// turns, some units have their own voice. Only the sounds of the full version are known.
enum {
	SFX_CAPTURE = 94, SFX_RESCUE = 96, // for humans and orcs
	SFX_DOCK = 85, SFX_BURNING = 86, SFX_CRITTER = 286, SFX_SIEGE_MOVES = 292, // the animals follow each other by tileset, each has a normal and an angry sound
	SFX_PLACE_ERROR = 2, SFX_PLACE = 3, SFX_CONSTRUCTION = 4,
	SFX_WORK_DONE = 41, SFX_WORKER_DONE = 42, SFX_READY = 43, SFX_HELP = 45, SFX_DEATH = 49,
	SFX_COLLAPSE = 52, SFX_CHOP = 56, SFX_SIEGE = 55, SFX_SWORD = 60, SFX_FIST = 63, SFX_FLAME_HIT = 64, SFX_SHOT = 65, // cannons and fireballs
	 SFX_ARROW = 66, SFX_ARROW_HIT = 67, SFX_FARM = 74, SFX_MINE = 76, SFX_AXE = 77,
	SFX_SPELLS = 98, // followed by the spells in the order of their names in the data
	SFX_WORKER_ATTACK = 81, SFX_LUMBER_MILL = 84,
	SFX_CLICK = 432, SFX_ACT = 433, SFX_STATS = 435, // MAINDAT, the sound of an act for humans and orcs, a counting number and a new column
};
enum { SPEECH_SELECTED, SPEECH_ANNOYED, SPEECH_ORDER };

typedef struct speech_t {
	uint16_t first, count, step;
} speech_t;

static void play_wave(const int voice, const int archive, const int id) {
	if (!ids->full || state.sound.mute || id >= state.data[archive].count) return;
	const blob_t b = res(archive, id);
	if (b.size < 44 || memcmp(b.data, "RIFF", 4)) return;
	state.sound.last = id; state.sound.played++;
	SDL_AudioStream *stream = state.audio.voices[voice];
	SDL_AudioSpec spec;
	uint8_t *data;
	uint32_t length;
	if (!stream || !SDL_LoadWAV_IO(SDL_IOFromConstMem(b.data, b.size), true, &spec, &data, &length)) return;
	SDL_ClearAudioStream(stream);
	if (SDL_SetAudioStreamFormat(stream, &spec, nullptr) && SDL_PutAudioStreamData(stream, data, (int)length)) SDL_FlushAudioStream(stream);
	SDL_free(data);
}

// effects use any free voice and are dropped if all of them are busy
static void play_sound(const int id) {
	int voice = 1;
	while (voice < VOICES - 1 && state.audio.voices[voice] && SDL_GetAudioStreamQueued(state.audio.voices[voice]) > 0) voice++;
	play_wave(voice, ARC_SND, id);
}

// a unit never talks while another one is still speaking
static void voice_over(const int id) {
	if (!state.settings.speech) return;
	if (state.audio.voices[0] && SDL_GetAudioStreamQueued(state.audio.voices[0]) > 0) return;
	play_wave(0, ARC_SND, id);
}

// only things which can be seen on the screen make noise
static bool is_heard(const int x, const int y) {
	const int left = x * TILE - state.game.cam_x, top = y * TILE - state.game.cam_y;
	return left > -TILE && top > -TILE && left < VIEW_W && top < VIEW_H && state.game.visible[y * state.game.width + x];
}

static int orc_voice(const int owner) { return owner == state.game.player ? state.game.race : !state.game.race; }

// The lines of a unit when it is selected, when it is angry and when it gets an order. Without any of them only a click is heard.
static speech_t find_speech(const unit_t *u, const int kind) {
	const int type = u->type == 50 ? UNIT_KNIGHT : u->type == 49 ? UNIT_OGRE_MAGE : u->type == 51 ? UNIT_DEATH_KNIGHT : u->type == 52 ? UNIT_PALADIN :
		u->type == UNIT_PALADIN || u->type == UNIT_OGRE_MAGE ? u->type : plain_type(u->type);
	const uint16_t orc = u->type & 1; // the types of both races follow each other
	if (is_tanker(type) && kind == SPEECH_ORDER) return (speech_t){ SFX_TANKER, 1, 1 };
	if (type == UNIT_SUBMARINE + 1 && kind == SPEECH_ANNOYED) return (speech_t){ 239, 4, 1 }; // only the turtles have it
	if (is_naval(type)) return (speech_t[]){ { SFX_SHIP_SELECTED + orc, 3, 2 }, { SFX_SHIP_ANNOYED + orc, 3, 2 }, { SFX_SHIP_ORDER + orc, 3, 2 } }[kind];
	switch (type) {
		case UNIT_PEASANT: return (speech_t[]){ { 271, 4, 1 }, { 264, 7, 1 }, { 275, 4, 1 } }[kind];
		case UNIT_BALLISTA: case UNIT_CATAPULT: return (speech_t[]){ {}, {}, { SFX_SIEGE_MOVES, 1, 1 } }[kind];
		case UNIT_KNIGHT: return (speech_t[]){ { 175, 4, 1 }, { 171, 3, 1 }, { 179, 4, 1 } }[kind];
		case UNIT_OGRE: return (speech_t[]){ { 201, 4, 1 }, { 195, 5, 1 }, { 205, 3, 1 } }[kind];
		case UNIT_ARCHER: return (speech_t[]){ { 140, 4, 1 }, { 136, 3, 1 }, { 144, 4, 1 } }[kind];
		case UNIT_AXETHROWER: return (speech_t[]){ { 247, 3, 1 }, { 243, 3, 1 }, { 250, 3, 1 } }[kind];
		case UNIT_MAGE: return (speech_t[]){ { 257, 3, 1 }, { 253, 3, 1 }, { 260, 3, 1 } }[kind];
		case UNIT_DEATH_KNIGHT: return (speech_t[]){ { 120, 2, 1 }, { 116, 3, 1 }, { 122, 3, 1 } }[kind];
		case UNIT_PALADIN: return (speech_t[]){ { 187, 4, 1 }, { 183, 3, 1 }, { 191, 4, 1 } }[kind];
		case UNIT_OGRE_MAGE: return (speech_t[]){ { 212, 4, 1 }, { 208, 3, 1 }, { 216, 3, 1 } }[kind];
		case UNIT_DWARVES: return (speech_t[]){ { 129, 2, 1 }, { 125, 3, 1 }, { 131, 5, 1 } }[kind];
		case UNIT_SAPPERS: return (speech_t[]){ { 159, 4, 1 }, { 155, 3, 1 }, { 163, 4, 1 } }[kind];
		case UNIT_MACHINE: return (speech_t[]){ {}, { 148, 5, 1 }, { 154, 1, 1 } }[kind];
		case UNIT_MACHINE + 1: return (speech_t[]){ {}, { 167, 2, 1 }, { 170, 1, 1 } }[kind];
		case UNIT_GRYPHON: return (speech_t[]){ { 283, 1, 1 }, { 283, 1, 1 }, { 284, 2, 1 } }[kind];
		case UNIT_DRAGON: return (speech_t[]){ { 280, 1, 1 }, { 280, 1, 1 }, { 281, 2, 1 } }[kind];
		case UNIT_EYE: case UNIT_SKELETON: case UNIT_DAEMON: return (speech_t){};
	}
	return (speech_t[]){ { 5 + orc, 6, 2 }, { 17 + orc, 7, 2 }, { 32 + orc, 4, 2 } }[kind];
}

static void speak(const unit_t *u, const int kind) {
	if (kind == SPEECH_ORDER && !state.settings.feedback) return;
	speech_t line = find_speech(u, kind);
	int n = state.sound.clicks - 4; // angry units say their lines one after another, then they calm down again
	if (kind == SPEECH_ANNOYED && n >= line.count) { line = find_speech(u, SPEECH_SELECTED); state.sound.clicks = 0; }
	else if (kind == SPEECH_ANNOYED) { voice_over(line.first + n * line.step); return; }
	if (!line.count) { play_wave(1, ARC_MAIN, SFX_CLICK); return; }
	n = SDL_rand(line.count);
	voice_over(line.first + n * line.step);
}

// The fire on a building: the small one below 3/4 of the hit points, the big one below the half, or 0
static int find_fire(const unit_t *u) {
	const int max = unit_info(u)->hp;
	if (!is_building(u->type) || is_wall(u->type) || is_inert(u->type) || u->built || u->dying) return 0;
	return u->hp < max / 2 ? BLAST_FIRE + 1 : u->hp < max * 3 / 4 ? BLAST_FIRE : 0;
}

static int building_sound(const unit_t *u) {
	const int orc = u->type & 1;
	if (find_fire(u) > BLAST_FIRE) return SFX_BURNING;
	if (is_platform(u->type)) return 82;
	switch (u->type & ~1) {
		case UNIT_FARM: return SFX_FARM + orc;
		case UNIT_CHURCH: return 70 + orc;
		case UNIT_STABLES: return 72 + orc;
		case UNIT_INVENTOR: return 90 + orc;
		case UNIT_AVIARY: return 87 + orc;
		case UNIT_SHIPYARD: return 80;
		case UNIT_MILL: return SFX_LUMBER_MILL;
		case UNIT_FOUNDRY: return 89;
		case UNIT_MAGE_TOWER: return 92 + orc;
		case UNIT_SMITH: return 69;
		case UNIT_REFINERY: return 83;
		default: return 0;
	}
}

static void kill(int i, int killer);
static void add_blast_at(int kind, int x, int y);

// Animals make noise when they are selected. As in the original they explode after the tenth click, but not in a match.
static void annoy_critter(const int i) {
	const unit_t *u = &state.game.unit[i];
	if (state.sound.clicks < 10) { play_sound(SFX_CRITTER + state.game.era * 2 + (state.sound.clicks == 4)); return; }
	state.sound.clicks = 0;
	if (state.net.active) { play_sound(SFX_CRITTER + state.game.era * 2); return; }
	add_blast_at(BLAST_BIG, u->x * TILE + u->ox + TILE / 2, u->y * TILE + u->oy + TILE / 2);
	kill(i, -1);
	play_sound(SFX_EXPLOSION);
}

// the sound of a selection, buildings make the noise of their work
static void sound_selection(void) {
	auto g = &state.game;
	if (!g->selected) return;
	const int i = g->select[0];
	const unit_t *u = &g->unit[i];
	state.sound.clicks = state.sound.unit == i + 1 ? state.sound.clicks + 1 : 1;
	state.sound.unit = i + 1;
	const bool noise = state.settings.building;
	if (u->type == UNIT_MINE) { if (noise) play_sound(SFX_MINE); return; }
	if (u->type == UNIT_CRITTER) { annoy_critter(i); return; }
	if (is_inert(u->type) || u->owner != g->player) return;
	if (!is_building(u->type)) { speak(u, state.sound.clicks > 3 ? SPEECH_ANNOYED : SPEECH_SELECTED); return; }
	if (!noise) return;
	const int id = u->built ? SFX_CONSTRUCTION : building_sound(u);
	if (id) play_sound(id);
	else play_wave(1, ARC_MAIN, SFX_CLICK);
}

// the news are only written if nobody can tell them
static bool is_silent(void) { return !ids->full || state.sound.mute || !state.settings.speech; }

static void sound_ready(const unit_t *u) {
	if (u->owner != state.game.player) return;
	if (is_silent()) { message(localized(STR_MESSAGES, 72, "Training complete.")); return; }
	if (is_naval(u->type)) { voice_over(SFX_SHIP_READY + (u->type & 1)); return; }
	static const uint16_t lines[][2] = { { UNIT_PEASANT, 263 }, { UNIT_PEON, 115 }, { UNIT_KNIGHT, 174 }, { UNIT_OGRE, 200 }, { UNIT_PALADIN, 186 }, { UNIT_OGRE_MAGE, 211 },
		{ UNIT_ARCHER, 139 }, { UNIT_RANGER, 139 }, { UNIT_AXETHROWER, 246 }, { UNIT_BERSERKER, 246 }, { UNIT_MAGE, 256 }, { UNIT_DEATH_KNIGHT, 119 }, { UNIT_DWARVES, 128 },
		{ UNIT_SAPPERS, 158 }, { UNIT_MACHINE, 153 }, { UNIT_MACHINE + 1, 169 }, { UNIT_GRYPHON, 283 }, { UNIT_DRAGON, 279 } };
	int id = SFX_READY + (u->type & 1);
	for (int k = 0; k < (int)SDL_arraysize(lines); k++) if (lines[k][0] == u->type) id = lines[k][1];
	voice_over(id);
}

static void sound_work_done(void) {
	if (is_silent()) message(localized(STR_MESSAGES, 73, "Work complete."));
	else voice_over(state.game.race ? SFX_WORK_DONE : SFX_WORKER_DONE);
}

static void sound_hit(const unit_t *a) {
	if (!is_heard(a->x, a->y)) return;
	const int type = plain_type(a->type);
	if (is_flyer(a->type) || a->type == UNIT_DAEMON) return; // only their hits are heard
	if (is_siege(a->type)) play_sound(SFX_SIEGE);
	else if (is_naval(a->type) || a->type == UNIT_CANNON_TOWER || a->type == UNIT_CANNON_TOWER + 1 || a->type == UNIT_MAGE || a->type == 49 || a->type == 51) play_sound(SFX_SHOT); // Cho'gall and Gul'dan too
	else if (type == UNIT_ARCHER || a->type == UNIT_GUARD_TOWER || a->type == UNIT_GUARD_TOWER + 1) play_sound(SFX_ARROW);
	else if (type == UNIT_AXETHROWER) play_sound(SFX_AXE);
	else if (is_worker(type)) play_sound(SFX_WORKER_ATTACK);
	else if (type == UNIT_OGRE || a->type == UNIT_SKELETON) play_sound(SFX_FIST);
	else if (a->type == UNIT_DEATH_KNIGHT) play_sound(SFX_SPELLS + 14); // touch of darkness
	else play_sound(SFX_SWORD + SDL_rand(3));
}

// own units which are attacked from somewhere off the screen cry for help
static void sound_help(const unit_t *a, const unit_t *t) {
	if (is_heard(a->x, a->y) || t->owner != state.game.player || state.game.tick < state.sound.help) return;
	state.sound.help = state.game.tick + TICK_RATE * 10;
	const bool town = is_building(t->type);
	if (is_silent()) message(town ? localized(STR_MESSAGES, 75, "The town is under attack!") : localized(STR_MESSAGES, 74, "We are under attack!"));
	else voice_over(SFX_HELP + orc_voice(t->owner) + 2 * town);
}

static void sound_death(const unit_t *t) {
	if (is_building(t->type) && !is_wall(t->type) && is_silent() && (t->owner == state.game.player || is_heard(t->x, t->y))) message(localized(STR_MESSAGES, 76, "Building destroyed."));
	if (!is_heard(t->x, t->y)) return;
	if (t->type == UNIT_CRITTER) { play_sound(SFX_CRITTER + state.game.era * 2 + 1); return; }
	play_sound(is_naval(t->type) ? SFX_SINK : is_building(t->type) ? SFX_COLLAPSE + SDL_rand(3) : SFX_DEATH + orc_voice(t->owner));
}


//==[[ Unit Behaviour ]]================================================================================================

static bool are_enemies(const unit_t *a, const unit_t *b) {
	auto g = &state.game;
	const int p = a->owner & 15, q = b->owner & 15;
	if (p == q || p == NEUTRAL || q == NEUTRAL) return false;
	if (state.demo.active) return g->nation[p] != g->nation[q]; // two computers play against each other
	if (g->rebel[p] || g->rebel[q]) return !(g->rebel[p] ? g->rescue[q] && !g->ally[q] : g->rescue[p] && !g->ally[p]);
	if (g->ally[p] || g->ally[q]) { // they fight against the computers, but the player is their friend
		const int o = g->ally[p] ? q : p;
		return !is_human(o) && (g->ally[o] || !g->rescue[o]);
	}
	if (g->rescue[p] || g->rescue[q]) return false;
	if (is_human(p) && is_human(q)) return !(g->allied[p] >> q & 1); // it is up to both sides, there can be traitors
	return is_human(p) || is_human(q); // all computer players fight together
}

// submarines, turtles, towers and the flying scouts show submerged ships to their owner
static bool is_detected(const unit_t *u, const int owner) {
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *d = &state.game.unit[i];
		if (!d->used || d->owner != owner || d->dying || d->hidden || !(unit_info(d)->flags & FLAG_DETECTOR)) continue;
		if (abs(d->x - u->x) <= DETECT_REACH && abs(d->y - u->y) <= DETECT_REACH) return true;
	}
	return false;
}

// units of others which cannot be seen because of a spell or the water above them
static bool is_unseen(const unit_t *u, const int owner) {
	if (u->owner == owner) return false;
	return u->invisible || ((unit_info(u)->flags & FLAG_SUBMERGED) && !is_detected(u, owner));
}

// The number of walls below a unit at a place, -1 if there is something else. Units do not count, they will move on.
static int count_walls(const int x, const int y, const int span) {
	int n = 0;
	for (int v = y; v < y + span; v++) for (int u = x; u < x + span; u++) {
		if (wall_at(u, v)) n++;
		else if (!is_ground(u, v)) return -1;
	}
	return n;
}

// The first wall on the way to a goal which has the fewest of them, false if there is a way around or none at all.
static bool find_wall(const unit_t *u, const int left, const int top, const int size, const int range, int *px, int *py) {
	static uint16_t queue[MAP_MAX * MAP_MAX], from[MAP_MAX * MAP_MAX];
	static uint8_t cost[MAP_MAX * MAP_MAX]; // walls on the way, 255 is unknown
	const int w = state.game.width, span = on_grid(u->type) ? 2 : 1, start = u->y * w + u->x;
	memset(cost, 255, sizeof(cost));
	cost[start] = 0;
	int goal = -1;
	for (int walls = 0, any = 1; any && goal < 0 && walls < 8; walls++) { // all places behind one more wall at a time
		int head = 0, tail = 0;
		any = 0;
		for (int c = 0; c < w * state.game.height; c++) if (cost[c] == walls) queue[tail++] = (uint16_t)c;
		while (head < tail && goal < 0) {
			const int c = queue[head++], x = c % w, y = c / w;
			any = 1;
			if (square_distance(x, y, span, left, top, size) <= range) { goal = c; break; }
			for (int d = 0; d < 8; d++) {
				const int nx = x + DIR_X[d] * span, ny = y + DIR_Y[d] * span, n = ny * w + nx;
				if (!on_map(nx, ny) || !on_map(nx + span - 1, ny + span - 1) || cost[n] <= walls) continue;
				const int more = count_walls(nx, ny, span);
				if (more < 0 || (more && cost[n] == walls + 1)) continue;
				cost[n] = (uint8_t)(walls + (more > 0));
				from[n] = (uint16_t)c;
				if (!more) queue[tail++] = (uint16_t)n;
			}
		}
	}
	if (goal < 0 || !cost[goal]) return false;
	int first = -1;
	for (int c = goal; c != start; c = from[c]) if (count_walls(c % w, c / w, span) > 0) first = c;
	for (int y = first / w; y < first / w + span; y++) for (int x = first % w; x < first % w + span; x++) if (wall_at(x, y)) { *px = x; *py = y; }
	return first >= 0;
}

// The soldiers of the computers tear down the walls which stop them.
static bool breach(unit_t *u, const int x, const int y, const int size, const int range) {
	const info_t *type = unit_info(u);
	if (is_human(u->owner) || !state.game.computer[u->owner].active || is_flyer(u->type) || is_naval(u->type) || is_worker(u->type) || (type->flags & FLAG_SAPPER) || !(type->basic + type->pierce)) return false;
	if (u->order != ORDER_ATTACK && u->order != ORDER_PATROL && u->order != ORDER_MOVE) return false;
	int wx, wy;
	if (!find_wall(u, x, y, size, SDL_max(range, 1), &wx, &wy)) return false;
	set_order(u, ORDER_WALL, wx, wy, -1); // the plan goes on when it is done
	return true;
}

// walk one tile towards the goal, false if there is no way
static bool walk(const int i, const int x, const int y, const int size, const int range) {
	unit_t *u = &state.game.unit[i];
	if (u->blocked) { u->blocked--; return false; }
	const int d = find_step(u, x, y, size, range);
	if (d < 0 && breach(u, x, y, size, range)) return false;
	if (d < 0) { // The whole surroundings have been searched. These orders go on until there is a way, the others give up soon.
		if (u->order == ORDER_ATTACK || u->order == ORDER_HARVEST || u->order == ORDER_RETURN || u->order == ORDER_BOARD || (u->order == ORDER_MOVE && u->target >= 0)) u->blocked = BLOCKED_TICKS;
		return false;
	}
	occupy(i, false);
	const int stride = on_grid(u->type) ? 2 : 1;
	u->x = (int16_t)(u->x + DIR_X[d] * stride); u->y = (int16_t)(u->y + DIR_Y[d] * stride);
	occupy(i, true);
	u->dir = (uint8_t)d;
	u->ox = (int16_t)(-DIR_X[d] * stride * TILE); u->oy = (int16_t)(-DIR_Y[d] * stride * TILE);
	return true;
}

static void face(unit_t *u, const int x, const int y) {
	const int far = unit_info(u)->size - 1;
	const int dx = (x > u->x + far) - (x < u->x), dy = (y > u->y + far) - (y < u->y);
	for (int d = 0; d < 8; d++) if (DIR_X[d] == dx && DIR_Y[d] == dy) u->dir = (uint8_t)d;
}

// does a ship lie at the coast
static bool is_docked(const unit_t *u) {
	const int size = unit_info(u)->size;
	for (int y = u->y - 1; y <= u->y + size; y++) for (int x = u->x - 1; x <= u->x + size; x++) if (is_coast_edge(x, y)) return true;
	return false;
}

// The data tells for every unit if it reaches land, sea and air. Submarines only hit what swims or stands at the coast,
// and a transport at the coast can be reached from the land.
static bool can_attack(const unit_t *a, const unit_t *t) {
	const info_t *from = unit_info(a), *to = unit_info(t);
	if (!(from->basic + from->pierce)) return false;
	if (is_flyer(t->type)) return from->targets & 4;
	if (from->flags & FLAG_SUBMERGED) return to->flags & FLAGS_AFLOAT;
	if ((to->flags & FLAG_COASTAL) && is_docked(t)) return from->targets & 3;
	return from->targets & (is_naval(t->type) || is_platform(t->type) ? 2 : 1);
}

// Catapults and battleships do not fight on their own if it would hurt their friends: computers accept two of
// them next to the target, for others there must be none.
static bool is_risky(const unit_t *u, const unit_t *t) {
	const auto g = &state.game;
	if (!(unit_info(u)->flags & FLAG_GROUND)) return false;
	int friends = is_human(u->owner) ? 0 : 2;
	for (int i = 0; i < g->units; i++) {
		const unit_t *f = &g->unit[i];
		if (!f->used || f->dying || f->hidden || f->owner != u->owner || is_flyer(f->type)) continue;
		if (square_distance(t->x, t->y, 1, f->x, f->y, unit_info(f)->size) <= 1 && --friends < 0) return true;
	}
	return false;
}

// How important is an enemy? Fighters in reach come first, those which fly or dive before the others, then the ones
// which are farther away and at last everything without weapons. The unit data has a value for each type.
static int threat_of(const unit_t *u, const unit_t *e, const int distance) {
	int score = unit_info(e)->threat - distance * distance / 4;
	if (unit_info(e)->flags & FLAG_FIGHTER) score += distance > range_of(u) ? 0x10000 : unit_info(e)->flags & (FLAG_AIR | FLAG_SUBMERGED) ? 0x30000 : 0x20000;
	return SDL_max(score, 1);
}

// Search the most important enemy which can be seen. The current one, or -1, is only replaced by a better one.
static int find_enemy(const unit_t *u, const int radius, const int current) {
	const info_t *type = unit_info(u);
	if (!(type->basic + type->pierce)) return -1;
	const int least = is_siege(u->type) ? 2 : 1; // a rock does not hit what is next to the catapult
	int best = current, most = 0;
	if (current >= 0) {
		const unit_t *e = &state.game.unit[current];
		most = threat_of(u, e, unit_distance(u, e->x, e->y, unit_info(e)->size));
	}
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *e = &state.game.unit[i];
		if (i == current || !e->used || e->hidden || e->dying || !are_enemies(u, e)) continue;
		if (!can_attack(u, e) || is_unseen(e, u->owner)) continue;
		if (is_flyer(u->type) && is_flyer(e->type) && !(unit_info(e)->flags & FLAG_FIGHTER)) continue; // scouts are not worth it
		const int d = unit_distance(u, e->x, e->y, unit_info(e)->size);
		if (d > radius || d < least) continue;
		const int score = threat_of(u, e, d);
		if (score > most && !is_risky(u, e)) { most = score; best = i; }
	}
	return best;
}

static int find_depot(const unit_t *u, const int goods) {
	int best = -1, range = INT32_MAX;
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *b = &state.game.unit[i];
		if (!b->used || b->built || b->dying || b->owner != u->owner || !(goods == CARRY_OIL ? is_shipyard(b->type) || is_refinery(b->type) : is_hall(b->type) || (goods == CARRY_LUMBER && is_mill(b->type)))) continue;
		const int d = unit_distance(u, b->x, b->y, unit_info(b)->size);
		if (d < range) { range = d; best = i; }
	}
	return best;
}

static bool reached[MAP_MAX * MAP_MAX];
static void explore(const unit_t *u);

// only one worker fits at a tree, it belongs to the first one who chops
static bool is_chopping(const unit_t *u) { return u->used && !u->dying && !u->hidden && u->order == ORDER_HARVEST && u->target < 0 && u->timer > 0; }

static bool is_taken(const unit_t *me, const int x, const int y) {
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *u = &state.game.unit[i];
		if (u != me && u->tx == x && u->ty == y && is_chopping(u)) return true;
	}
	return false;
}

// search the closest free tree around a tile which the worker can reach
static bool find_tree(const unit_t *u, const int range, int *x, int *y) {
	const int cx = *x, cy = *y;
	explore(u);
	for (int r = 1; r <= range; r++) for (int v = cy - r; v <= cy + r; v++) for (int w = cx - r; w <= cx + r; w += v == cy - r || v == cy + r ? 1 : 2 * r) {
		if (!is_tree(w, v) || is_taken(u, w, v)) continue;
		for (int d = 0; d < 8; d++) {
			const int nx = w + DIR_X[d], ny = v + DIR_Y[d];
			if (!on_map(nx, ny) || !reached[ny * state.game.width + nx] || (!is_free(nx, ny) && (nx != u->x || ny != u->y))) continue;
			*x = w; *y = v;
			return true;
		}
	}
	return false;
}

// sprite of the missile of a unit or 0 for hand to hand fighters
static int missile_sprite(const int type) {
	const int kind = info(type)->missile;
	return kind == MISSILE_NONE ? 0 : ids->arrow - MISSILE_ARROW + kind; // they have the same order in both versions
}

static bool is_splash(const int kind) { return kind == MISSILE_SHELL || kind == MISSILE_ROCK || kind == MISSILE_BOLT || kind == MISSILE_BALL; }

// a unit dies or a building collapses
static void kill(const int i, const int killer) {
	unit_t *t = &state.game.unit[i];
	count_loss(t, killer);
	t->hp = 0;
	sound_death(t);
	if (is_building(t->type)) {
		for (int k = 0; k < state.game.units; k++) { // the builder dies with his building site
			const unit_t *u = &state.game.unit[k];
			if (u->used && u->hidden && u->order == ORDER_BUILD && u->target == i) { count_loss(u, killer); remove_unit(k); }
		}
		remove_building(i);
	} else { occupy(i, false); t->dying = 1; t->timer = 0; t->target = -1; t->ox = t->oy = 0; set_anim(t, ANIM_DIE); }
}

static void set_order(unit_t *u, int order, int x, int y, int target);
static void gather(int i);

// computers send the closest flyer or submarine to look for a submerged attacker
static void search_attacker(const int i) {
	auto g = &state.game;
	int best = -1;
	for (int k = 0, near = INT32_MAX; k < g->units; k++) {
		const unit_t *u = &g->unit[k];
		if (k == i || !u->used || u->dying || u->hidden || u->owner != g->unit[i].owner || (u->order != ORDER_STOP && u->order != ORDER_PATROL) || !(unit_info(u)->flags & (FLAG_AIR | FLAG_SUBMERGED))) continue;
		const int d = unit_distance(u, g->unit[i].x, g->unit[i].y, 1);
		if (d < near) { near = d; best = k; }
	}
	if (best >= 0) set_order(&g->unit[best], ORDER_MOVE, g->unit[i].x, g->unit[i].y, -1);
}

// these do not start a fight with soldiers, they run away
static bool is_timid(const unit_t *u) { return unit_info(u)->flags & (FLAG_WORKER | FLAG_TANKER | FLAG_SAPPER | FLAG_CASTER); }

// idle soldiers around a unit or building which is attacked help it
static void call_help(const int i, const int source) {
	auto g = &state.game;
	const unit_t *t = &g->unit[i], *a = &g->unit[source];
	const bool human = is_human(t->owner);
	const int size = unit_info(t)->size, range = !human ? HELP_RANGE_COMPUTER : is_naval(t->type) ? HELP_RANGE_SHIP : HELP_RANGE;
	if (is_unseen(a, t->owner)) return;
	for (int k = 0; k < g->units; k++) {
		unit_t *u = &g->unit[k];
		if (k == i || !u->used || u->dying || u->hidden || u->invisible || u->owner != t->owner || (u->order != ORDER_STOP && u->order != ORDER_PATROL)) continue;
		if (u->x < t->x - range || u->x >= t->x + size + range || u->y < t->y - range || u->y >= t->y + size + range) continue;
		if (is_building(u->type) || is_timid(u) || !(unit_info(u)->flags & FLAG_FIGHTER) || !can_attack(u, a)) continue;
		if (!human && g->plan[k].plan == PLAN_ATTACK && unit_distance(u, t->x, t->y, size) > HELP_RANGE_PLAN) continue; // it has a goal
		set_order(u, ORDER_ATTACK, u->x, u->y, source); u->eager = true;
	}
}

// run some tiles away in the direction of the blow
static void flee(unit_t *u, const unit_t *from) {
	const int step = is_flyer(u->type) ? 8 : 4;
	int x = u->x + DIR_X[from->dir % 8] * step + sim_rand(8) - 2, y = u->y + DIR_Y[from->dir % 8] * step + sim_rand(8) - 2;
	x = SDL_clamp(x, 0, state.game.width - 1); y = SDL_clamp(y, 0, state.game.height - 1);
	if (on_grid(u->type)) { x &= ~1; y &= ~1; }
	set_order(u, ORDER_MOVE, x, y, -1);
}

// a unit has been hit by an enemy
static void react(const int i, const int source) {
	unit_t *t = &state.game.unit[i];
	const unit_t *a = &state.game.unit[source];
	const bool human = is_human(t->owner), idle = t->order == ORDER_STOP || t->order == ORDER_PATROL;
	if (!a->used || a->dying || a->hidden || !are_enemies(t, a)) return;
	if (human && is_building(a->type)) return; // it is up to the player to deal with towers
	call_help(i, source);
	if (is_building(t->type) || t->hidden || t->hp <= 0) return;
	const bool working = is_worker(t->type) && (t->order == ORDER_REPAIR || t->order == ORDER_HARVEST || t->order == ORDER_RETURN);
	if (is_worker(t->type) && is_worker(a->type)) { // among equals
		if (idle || working) set_order(t, ORDER_ATTACK, t->x, t->y, source);
	} else if (is_timid(t) || !can_attack(t, a)) {
		if (human ? idle || t->order == ORDER_REPAIR || (is_worker(t->type) && t->order == ORDER_HARVEST && t->target < 0) : t->order == ORDER_STOP) flee(t, a);
	} else if (idle) { set_order(t, ORDER_ATTACK, t->x, t->y, source); t->eager = true; }
}

// units of the humans who cheat cannot be hurt and kill with one hit
static bool is_godlike(const int owner) { return (state.game.cheats & CHEAT_GOD) && is_human(owner); }

// take hit points from a unit, a and source are the attacker as in damage()
static void hurt(const unit_t *a, const int source, const int i, int hit) {
	unit_t *t = &state.game.unit[i];
	if (t->armored) return; // nothing hurts it
	if (is_godlike(t->owner)) return;
	if (is_godlike(a->owner)) hit = t->hp;
	if (a->owner != t->owner) sound_help(a, t);
	if (a->owner != t->owner && (unit_info(a)->flags & FLAG_SUBMERGED) && !is_human(t->owner) && t->owner != NEUTRAL) search_attacker(i);
	t->hp -= hit;
	if (source >= 0) react(i, source);
	if (t->hp <= 0) kill(i, a->owner);
}

// a unit hits, source is its index or -1 if it is gone meanwhile
static void damage(const unit_t *a, const int source, const int i) {
	unit_t *t = &state.game.unit[i];
	if (is_inert(t->type)) return;
	const int hit = vary(might_of(a, unit_info(t)->armor + extra_armor(t)));
	if (!missile_sprite(a->type) && !is_godlike(t->owner)) sound_hit(a);
	hurt(a, source, i, hit);
}

static fixed_t scale(const fixed_t value, const fixed_t mul, const fixed_t div) { return (fixed_t)((int64_t)value * mul / div); }
static int pixel(const fixed_t value) { return value / FIXED; }

// the longer side of a way
static fixed_t longer(const fixed_t dx, const fixed_t dy) { return SDL_max(abs(dx), abs(dy)); }

// the length of a way
static fixed_t length_of(const fixed_t dx, const fixed_t dy) {
	uint64_t rest = (uint64_t)((int64_t)dx * dx + (int64_t)dy * dy), root = 0;
	for (uint64_t bit = 1ull << 62; bit; bit >>= 2) {
		if (rest >= root + bit) { rest -= root + bit; root = (root >> 1) + bit; }
		else root >>= 1;
	}
	return (fixed_t)root;
}

// middle of a unit on the map
static void unit_center(const unit_t *u, fixed_t *x, fixed_t *y) {
	const int half = unit_info(u)->size * TILE / 2;
	*x = (u->x * TILE + u->ox + half) * FIXED; *y = (u->y * TILE + u->oy + half) * FIXED;
}

static void hit_wall(const unit_t *a, int x, int y);
static void add_blast_at(int kind, int x, int y);
static bool breathe(int source, fixed_t px, fixed_t py, int power);
static void explode(const unit_t *from, int source, int excluded, fixed_t x, fixed_t y, int power, bool armored, bool air);

// A shell flies to a point near to its target and never turns. The way has a minimum: what is too close is not hit.
static void aim_shell(missile_t *m, const int kind, fixed_t x, fixed_t y) {
	x += (sim_rand(8) - 3) * FIXED; y += (sim_rand(8) - 3) * FIXED;
	const fixed_t dx = x - m->x, dy = y - m->y, far = longer(dx, dy);
	const bool siege = kind == MISSILE_ROCK || kind == MISSILE_BOLT;
	if (far > 0) { m->gx = scale(dx, FIXED, far); m->gy = scale(dy, FIXED, far); }
	else m->gy = FIXED;
	m->splash = (uint8_t)kind;
	m->left = m->way = SDL_max(far, (siege ? 3 : 2) * TILE * FIXED);
	if (!siege) add_blast_at(BLAST_SMOKE, pixel(m->x), pixel(m->y));
}

// send a missile to a unit or, without a target, to a tile, the result is its index or -1
static int shoot(const int source, const int target, const int tx, const int ty) {
	auto g = &state.game;
	const unit_t *a = &g->unit[source];
	const int kind = unit_info(a)->missile;
	fixed_t x = (tx * TILE + TILE / 2) * FIXED, y = (ty * TILE + TILE / 2) * FIXED;
	if (target >= 0) unit_center(&g->unit[target], &x, &y);
	sound_hit(a);
	if (kind == MISSILE_HAMMER || kind == MISSILE_BREATH) {
		const unit_t *t = target >= 0 ? &g->unit[target] : nullptr; // their armor counts for everybody around them
		if (breathe(source, x, y, vary(might_of(a, t ? unit_info(t)->armor + extra_armor(t) : 0)))) return -1;
	}
	for (int i = 0; i < MISSILES_MAX; i++) {
		missile_t *m = &g->missile[i];
		if (m->used) continue;
		*m = (missile_t){ .used = true, .from = *a, .source = source, .target = target, .wall = target < 0, .tx = (int16_t)tx, .ty = (int16_t)ty };
		if (target >= 0) { m->target_type = g->unit[target].type; m->target_owner = g->unit[target].owner; }
		unit_center(a, &m->x, &m->y);
		if (is_splash(kind)) aim_shell(m, kind, x, y);
		return i;
	}
	// too many of them in the air
	if (target >= 0) damage(a, source, target);
	else hit_wall(a, tx, ty);
	return -1;
}

// the point a missile flies to, false if there is nothing to hit anymore
static bool missile_goal(const missile_t *m, fixed_t *x, fixed_t *y) {
	if (m->wall) {
		*x = (m->tx * TILE + TILE / 2) * FIXED; *y = (m->ty * TILE + TILE / 2) * FIXED;
		return wall_at(m->tx, m->ty) != 0;
	}
	const unit_t *t = &state.game.unit[m->target];
	unit_center(t, x, y);
	return t->used && !t->dying && !t->hidden && t->type == m->target_type && t->owner == m->target_owner;
}

// the index of a unit if it is still the one which has been copied, otherwise -1
static int living(const int i, const unit_t *copy) {
	const unit_t *u = &state.game.unit[SDL_max(i, 0)];
	return i >= 0 && u->used && !u->dying && u->type == copy->type && u->owner == copy->owner ? i : -1;
}

// the shells do not follow their target, false when they hit the ground
static bool fly_shell(missile_t *m) {
	const int speed = m->splash == MISSILE_ROCK || m->splash == MISSILE_BOLT ? 8 : m->splash == MISSILE_BALL ? 16 : MISSILE_SPEED;
	m->x += m->gx * speed; m->y += m->gy * speed; m->left -= speed * FIXED;
	if (m->left >= 0) return true;
	const int x = pixel(m->x), y = pixel(m->y);
	const bool siege = m->splash == MISSILE_ROCK || m->splash == MISSILE_BOLT;
	// cannon balls only reach the air if they have been aimed at something there
	const bool air = m->splash == MISSILE_BALL && !m->wall && is_flyer(m->target_type);
	add_blast_at(siege ? BLAST_SIEGE : BLAST_BALL, x, y);
	if (is_heard(x / TILE, y / TILE)) play_sound(SFX_EXPLOSION);
	explode(&m->from, living(m->source, &m->from), m->source, m->x, m->y, might_of(&m->from, 0), true, air);
	return false;
}

// the noise of a missile which hits its target
static void sound_impact(const missile_t *m) {
	const int kind = unit_info(&m->from)->missile, x = pixel(m->x) / TILE, y = pixel(m->y) / TILE;
	const bool torpedo = kind == MISSILE_TORPEDO || kind == MISSILE_TORPEDO + 1;
	if (torpedo) add_blast_at(BLAST_BIG, pixel(m->x), pixel(m->y));
	if (!is_heard(x, y)) return;
	if (torpedo) play_sound(SFX_EXPLOSION);
	else if (kind == MISSILE_ARROW || kind == MISSILE_AXE) play_sound(SFX_ARROW_HIT);
	else if (kind == 0 || kind == 27) play_sound(SFX_FLAME_HIT);
}

// the other missiles follow their target and hurt it when they arrive
static void update_missiles(void) {
	auto g = &state.game;
	for (int i = 0; i < MISSILES_MAX; i++) {
		missile_t *m = &g->missile[i];
		if (!m->used) continue;
		if (m->splash) { m->age++; m->used = fly_shell(m); continue; }
		fixed_t x, y;
		if (!missile_goal(m, &x, &y)) { m->used = false; continue; }
		const fixed_t dx = x - m->x, dy = y - m->y, d = length_of(dx, dy);
		m->age++;
		if (d > MISSILE_SPEED * FIXED) { m->x += scale(dx, MISSILE_SPEED * FIXED, d); m->y += scale(dy, MISSILE_SPEED * FIXED, d); continue; }
		m->used = false;
		sound_impact(m);
		if (m->wall) { hit_wall(&m->from, m->tx, m->ty); continue; }
		if (m->power) hurt(&m->from, living(m->source, &m->from), m->target, m->power);
		else damage(&m->from, living(m->source, &m->from), m->target);
	}
}

static int approach(const int value, const int step) {
	return value > 0 ? value - SDL_min(value, step) : value + SDL_min(-value, step);
}

static void cast_spell(int i);
static void repair(int i);

// The dead of the armies lie around for a while and ships leave traces in the water. The scripts for humans, orcs and
// ships follow each other, this is why they do not match the animations of the units.
static bool leave_corpse(unit_t *u) {
	const int type = plain_type(u->type);
	if (u->dying > 1 || !(type < UNIT_BALLISTA || (type >= UNIT_KNIGHT && type <= UNIT_AXETHROWER) || is_naval(type))) return false;
	u->dying = 2;
	u->pc = script_start(UNIT_CORPSE, is_naval(type) ? 3 : 1 + (type & 1));
	return true;
}

// run the animation script of a unit until it waits for the next time
static void animate(const int i) {
	unit_t *u = &state.game.unit[i];
	if (u->sleep && --u->sleep) return;
	const blob_t b = res(ARC_MAIN, ids->scripts);
	for (int n = 0; n < 64; n++) {
		const int op = (int)rd8(b, u->pc), a = (int)rd8(b, (size_t)u->pc + 1), c = (int)rd8(b, (size_t)u->pc + 2);
		switch (op) {
			case 0x00: u->pc += 1; break;
			case 0x01: case 0x07: case 0x08: case 0x09: case 0x0c: // wait, haste and slow change most of the times
				u->pc += 2; u->sleep = (uint8_t)a;
				if (u->haste > 0 && op != 0x01 && op != 0x09) u->sleep = (uint8_t)SDL_max(a / 2, 1);
				if (u->haste < 0 && op != 0x01 && op != 0x08) u->sleep = (uint8_t)(a * 2);
				return;
			case 0x02: case 0x0e: u->pc += 3; break; // two operands which are not used
			case 0x03: // jump, dying ends with a jump to the empty script
				u->pc = (uint16_t)(a | c << 8);
				if (u->dying && u->pc == script_start(is_building(u->type) ? UNIT_FOOTMAN : u->type, ANIM_NOTHING) && !leave_corpse(u)) { remove_unit(i); return; }
				break;
			case 0x04: u->pc += 2; u->frame = (uint8_t)a; break;
			case 0x05: case 0x06: case 0x0d: // move, with a new frame too, ships have their own command
				u->pc += op == 0x06 ? 3 : 2;
				if (op == 0x06) u->frame = (uint8_t)c;
				if (!u->ox && !u->oy) break;
				{ // the steps of the scripts are meant for the grid of the unit
					const int pixels = on_grid(u->type) ? 2 * a : a;
					u->ox = (int16_t)approach(u->ox, pixels); u->oy = (int16_t)approach(u->oy, pixels);
				}
				if (!u->ox && !u->oy) return; // the next tile has been reached
				break;
			case 0x0b: // the moment of the hit
				u->pc += 1;
				u->invisible = 0;
				if (u->order == ORDER_CAST) cast_spell(i);
				else if (u->order == ORDER_REPAIR) repair(i);
				else if (u->order == ORDER_GROUND) shoot(i, -1, u->tx, u->ty);
				else if (u->order == ORDER_WALL) {
					if (missile_sprite(u->type)) shoot(i, -1, u->tx, u->ty);
					else { sound_hit(u); hit_wall(u, u->tx, u->ty); }
				} else if ((u->order == ORDER_ATTACK || u->order == ORDER_STAND) && u->target >= 0) {
					if (missile_sprite(u->type)) shoot(i, u->target, 0, 0);
					else damage(u, i, u->target);
				}
				break;
			case 0x0f: u->pc += 1; break; // a corpse belongs to nobody, but its clothes keep their color
			default: u->pc += 1; break; // sounds are not played yet
		}
	}
}

static void raise_wall(int x, int y, int side);

static void update_building(const int i) {
	unit_t *b = &state.game.unit[i];
	const info_t *type = unit_info(b);
	const int step = state.game.cheats & CHEAT_BUILD ? CHEAT_SPEED : 1; // for the computers as well
	if (b->built) {
		const int total = build_ticks(type), before = type->hp * b->timer / total;
		b->timer += step;
		const int now = type->hp * SDL_min(b->timer, total) / total;
		b->hp = SDL_min(b->hp + now - before, type->hp);
		if (b->timer < total) return;
		b->built = false; b->timer = 0;
		const unit_t site = *b;
		for (int k = 0; k < state.game.units; k++) {
			unit_t *u = &state.game.unit[k];
			if (!u->used || !u->hidden || u->order != ORDER_BUILD || u->target != i) continue;
			if (is_platform(b->type) && is_tanker(u->type)) { set_order(u, ORDER_HARVEST, b->x, b->y, -1); u->mine = (int16_t)i; } // it takes oil at once
			else { unhide(k, b); set_order(u, ORDER_STOP, 0, 0, -1); }
		}
		if (site.owner == state.game.player) sound_work_done();
		if (is_wall(site.type)) { remove_unit(i); raise_wall(site.x, site.y, site.type - UNIT_WALL + 1); }
	} else if (is_tower(b->type)) {
		if (b->sleep) { b->sleep--; return; }
		const int e = find_enemy(b, type->range, -1);
		if (e >= 0) { shoot(i, e, 0, 0); b->sleep = b->type >= UNIT_CANNON_TOWER ? CANNON_RELOAD : TOWER_RELOAD; }
	} else if (b->train && is_building(b->train - 1)) {
		if ((b->timer += step) < build_ticks(info(b->train - 1))) return;
		const info_t *next = info(b->train - 1);
		b->hp = SDL_max(1, b->hp + next->hp - type->hp);
		b->type = (uint8_t)(b->train - 1); b->train = 0; b->timer = 0;
		if (b->owner == state.game.player) sound_work_done();
	} else if (b->train && (b->timer += step) >= train_ticks(info(b->train - 1))) {
		int x, y;
		const bool full = is_full(b->owner);
		const int unit = !full && find_place(b, b->train - 1, EXIT_RANGE, &x, &y) ? add_unit(b->train - 1, b->owner, x, y) : -1;
		if (unit >= 0) sound_ready(&state.game.unit[unit]);
		else { // it is lost, but not what it costs
			pay(b->owner, info(b->train - 1), -1);
			if (b->owner == state.game.player) message(full ? localized(STR_MESSAGES, 65, "Cannot create any more units.") : localized(STR_MESSAGES, 64, "The exit of the building is blocked."));
		}
		b->train = 0; b->timer = 0;
	} else if (b->research && (b->timer += step) >= train_ticks(&RESEARCH[b->research - 1])) {
		finish_research(b->owner, b->research - 1);
		b->research = 0; b->timer = 0;
		if (b->owner == state.game.player) sound_work_done();
	}
}

// The megatiles with trees follow each other and so do those with rocks, these are the first ones of both.
static int first_mega(const int solid, const int mixed) {
	int low = INT32_MAX;
	for (int group = solid; group < mixed + 0xe0; group = group == solid ? mixed : group + 0x10) {
		for (int k = 0; k < 16; k++) { const int mega = tile_mega(group + k); if (mega) low = SDL_min(low, mega); }
	}
	return low;
}

// Remove a tree or a rock. A table has a row for each of their megatiles, with its new look for every position of a
// 3x3 area around the removed one (which is in the middle).
static void clear_scenery(const int tx, const int ty, const bool rock) {
	auto g = &state.game;
	const blob_t table = res(ARC_MAIN, g->tiles + (rock ? TILES_ROCKS : TILES_FOREST));
	const int first = rock ? g->rocks : g->forest, count = (int)rd16(table, 2) - 1;
	for (int p = 0; p < 9; p++) {
		const int x = tx + p % 3 - 1, y = ty + p / 3 - 1, at = y * g->width + x;
		if (!(rock ? is_rock(x, y) : is_tree(x, y))) continue;
		const int code = g->look[at] - first + 1;
		if (code < 1 || code > count || code == SCENERY_STUMP) continue;
		const int entry = (int)rd16(table, 4 + (size_t)(code * 10 + p + 1) * 2);
		if (!(entry & 0xfff)) continue;
		g->look[at] = (uint16_t)(first + (entry & 0xfff) - 1);
		if (entry & SCENERY_CLEARED) g->map[at] = TILE_GRASS;
	}
	g->map[ty * g->width + tx] = TILE_GRASS; // the removed one is always gone
}

// The look of a wall depends on its neighbours: a tile group for every combination (bits: north, east, south, west).
// Each group has the intact, the damaged and the destroyed wall, separated by empty entries.
static int wall_group(const int x, const int y) {
	static const uint8_t shapes[16] = { 0, 3, 1, 5, 0, 4, 2, 6, 7, 11, 9, 13, 8, 12, 10, 0 };
	const int side = wall_at(x, y);
	int mask = 0;
	for (int i = 0; i < 4; i++) {
		const int nx = x + (i == 1) - (i == 3), ny = y + (i == 2) - (i == 0);
		if (!on_map(nx, ny) || wall_at(nx, ny) == side) mask |= 1 << i;
	}
	if (mask == 0) return 0x08 + side; // a single block
	if (mask == 15) return 0x0a + side; // surrounded by walls
	return 0x70 + side * 0x10 + shapes[mask];
}

static int wall_mega(const int group, const int state_) {
	for (int k = 0, run = -1, before = 0; k < 16; k++) {
		const int mega = tile_mega(group * 16 + k);
		if (mega && !before && ++run == state_) return mega;
		before = mega;
	}
	return 0;
}

enum { WALL_CRACKS = 20 };

// a wall gets the shape which fits to its neighbours
static void shape_wall(const int x, const int y, const int side) {
	auto g = &state.game;
	if (!side || wall_at(x, y) != side) return;
	const int at = y * g->width + x, group = wall_group(x, y), look = wall_mega(group, g->wall_damage[at] >= WALL_CRACKS);
	g->map[at] = (uint16_t)(group * 16);
	if (look) g->look[at] = (uint16_t)look;
}
static void shape_neighbours(const int x, const int y, const int side) {
	for (int i = 0; i < 4; i++) shape_wall(x + (i == 1) - (i == 3), y + (i == 2) - (i == 0), side);
}

static void destroy_wall(const int x, const int y) {
	auto g = &state.game;
	const int at = y * g->width + x, rubble = wall_mega(g->map[at] >> 4, 2), side = wall_at(x, y);
	g->map[at] = TILE_GRASS;
	g->wall_damage[at] = 0;
	if (rubble) g->look[at] = (uint16_t)rubble;
	shape_neighbours(x, y, side);
}

// a worker has finished a new wall
static void raise_wall(const int x, const int y, const int side) {
	auto g = &state.game;
	const int at = y * g->width + x;
	g->map[at] = (uint16_t)((8 + side) * 16); // a single block
	g->wall_damage[at] = 0;
	shape_wall(x, y, side);
	shape_neighbours(x, y, side);
}

// Every hit adds a quarter of its damage to the cracks of a wall. It gets a damaged look when there are enough of them,
// then they are counted again until it falls. The armor and the hit points of walls in the unit data are not used.
static void crack_wall(const int x, const int y, const int hit) {
	auto g = &state.game;
	const int at = y * g->width + x;
	if (!wall_at(x, y)) return;
	const bool damaged = g->wall_damage[at] >= WALL_CRACKS;
	g->wall_damage[at] = (uint8_t)SDL_min(g->wall_damage[at] + SDL_max(hit / 4, 1), damaged ? 2 * WALL_CRACKS : WALL_CRACKS);
	if (g->wall_damage[at] >= 2 * WALL_CRACKS) {
		if (is_heard(x, y)) play_sound(SFX_COLLAPSE + SDL_rand(3));
		destroy_wall(x, y);
	} else if (g->wall_damage[at] >= WALL_CRACKS) {
		const int look = wall_mega(g->map[at] >> 4, 1);
		if (look) g->look[at] = (uint16_t)look;
	}
}

static void hit_wall(const unit_t *a, const int x, const int y) {
	const int hit = vary(might_of(a, 0));
	for (int i = is_godlike(a->owner) ? 8 : 1; i > 0; i--) crack_wall(x, y, i > 1 ? 255 : hit);
}

static void add_blast_at(const int kind, const int x, const int y) {
	for (int i = 0; i < MISSILES_MAX; i++) {
		if (state.game.blast[i].used) continue;
		state.game.blast[i] = (blast_t){ .used = true, .kind = (uint8_t)kind, .x = x, .y = y, .age = kind == BLAST_SMOKE ? -11 : 0 };
		return;
	}
}

static void add_blast(const unit_t *u) {
	fixed_t x, y;
	unit_center(u, &x, &y);
	add_blast_at(BLAST_BIG, pixel(x), pixel(y));
}

static int blast_ticks(const int kind) { return kind == BLAST_SIEGE ? 2 : BLAST_TICKS; } // for every picture
static int blast_frames(const int kind) { return kind == BLAST_BIG ? BLAST_FRAMES : kind == BLAST_SIEGE ? 6 : 4; }

static void update_blasts(void) {
	for (int i = 0; i < MISSILES_MAX; i++) {
		blast_t *b = &state.game.blast[i];
		if (b->used && ++b->age >= blast_frames(b->kind) * blast_ticks(b->kind)) b->used = false;
	}
}

// Sappers blow themselves up. This hits everything on the tiles around them, the own units too, and removes walls.
// Trees and rocks are gone two tiles far, but not diagonally.
static void demolish(const int i) {
	static const int8_t around[12][2] = { { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 }, { 0, 1 }, { 0, -1 }, { 1, 0 }, { -1, 0 }, { 2, 0 }, { -2, 0 }, { 0, 2 }, { 0, -2 } };
	auto g = &state.game;
	const unit_t from = g->unit[i];
	if (is_heard(from.x, from.y)) play_sound(SFX_EXPLOSION);
	int hits[8], count = 0;
	for (int k = 0; k < 12; k++) {
		const int x = from.x + around[k][0], y = from.y + around[k][1];
		if (!on_map(x, y)) continue;
		if (is_rock(x, y)) clear_scenery(x, y, true);
		if (is_tree(x, y)) clear_scenery(x, y, false);
		if (k >= 8) continue;
		if (wall_at(x, y)) destroy_wall(x, y);
		const int o = g->occupied[y * g->width + x] - 1;
		bool known = o < 0 || is_inert(g->unit[o].type); // big things are hit only once
		for (int n = 0; n < count; n++) known |= hits[n] == o;
		if (!known) hits[count++] = o;
	}
	add_blast(&from);
	count_loss(&from, -1);
	remove_unit(i);
	for (int n = 0; n < count; n++) {
		const unit_t *t = &g->unit[hits[n]];
		add_blast(t);
		for (int k = 0; k < 2 && t->used && !t->dying; k++) hurt(&from, -1, hits[n], BLAST_DAMAGE);
	}
}

//==[[ Spells ]]========================================================================================================

// All numbers have been read from WAR2.EXE. The type of the caster, the button, the mana (for every point, wave or
// corpse if the spell takes as much as it can get), the range in tiles (0 is the whole map) and the sound.
typedef struct spell_t {
	uint8_t caster, slot, icon, cost, range, sound;
	uint16_t label;
	bool aimed; // it needs a unit, all others go to a place
} spell_t;

static const spell_t SPELL[SPELLS] = {
	[SPELL_VISION] = { 12, 6, 106, 70, 0, 7, 310, false },
	[SPELL_HEALING] = { 12, 7, 107, 6, 6, 6, 311, true }, // for each hit point
	[SPELL_EXORCISM] = { 12, 8, 110, 4, 10, 3, 313, false }, // for each hit point
	[SPELL_FIREBALL] = { 10, 3, 101, 100, 10, 0, 297, false },
	[SPELL_SLOW] = { 10, 4, 94, 50, 10, 12, 299, true },
	[SPELL_FLAME_SHIELD] = { 10, 5, 100, 80, 6, 4, 298, true },
	[SPELL_INVISIBILITY] = { 10, 6, 95, 200, 6, 9, 300, true },
	[SPELL_POLYMORPH] = { 10, 7, 115, 200, 10, 11, 301, true },
	[SPELL_BLIZZARD] = { 10, 8, 105, 25, 12, 8, 302, false }, // for each wave
	[SPELL_EYE] = { 13, 6, 111, 70, 0, 10, 314, false },
	[SPELL_BLOODLUST] = { 13, 7, 112, 50, 6, 0, 315, true },
	[SPELL_RUNES] = { 13, 8, 97, 200, 10, 14, 308, false },
	[SPELL_DEATH_COIL] = { 11, 3, 103, 100, 10, 2, 305, false },
	[SPELL_HASTE] = { 11, 4, 96, 50, 6, 5, 306, true },
	[SPELL_RAISE_DEAD] = { 11, 5, 114, 50, 6, 13, 317, false }, // for each corpse
	[SPELL_WHIRLWIND] = { 11, 6, 104, 100, 12, 16, 309, false },
	[SPELL_UNHOLY_ARMOR] = { 11, 7, 98, 100, 6, 15, 307, true },
	[SPELL_DECAY] = { 11, 8, 108, 25, 12, 1, 304, false }, // for each wave
};

enum {
	INVISIBLE_TICKS = 2000, ARMOR_TICKS = 500, BLOODLUST_TICKS = 1000, HASTE_TICKS = 1000, SHIELD_TICKS = 500,
	HEAL_MAX = 40, COIL_DAMAGE = 50, FIREBALL_DAMAGE = 40, FLAME_DAMAGE = 4, WAVE_DAMAGE = 10, WHIRL_DAMAGE = 4,
	WAVE_PARTS = 5, WAVE_HITS = 10, VISION_RADIUS = 9, VISION_TICKS = 100, CAST_PAUSE = 30,
	REPAIR_POINTS = 4, REPAIR_STROKES = 2, // two strokes of the hammer cost one gold and one lumber
};

// The numbers are those of the missiles of the original and give the sprite: 324 is the first one in the full version.
enum { EFFECT_HAMMER = MISSILE_HAMMER, EFFECT_FIREBALL = MISSILE_BREATH, EFFECT_SHOT = 3, EFFECT_FLAME = 4, EFFECT_SHARD = 5, EFFECT_CLOUD = 6, EFFECT_EXORCISM = 8, EFFECT_HEAL = 9, EFFECT_RUNE = 11,
	EFFECT_WHIRLWIND = 12, EFFECT_MAGIC = 22, EFFECT_SHATTER = 32, EFFECT_SIGHT };

// the way of the flames around a unit
enum { FLAMES = 5, FLAME_STEPS = 51 };
static const int8_t FLAME_X[FLAME_STEPS] = { 1, 4, 7, 10, 13, 16, 19, 22, 25, 28, 30, 31, 32, 32, 32, 31, 30, 28, 25, 22, 19, 16, 13, 10, 7, 4, 1,
	-2, -5, -8, -11, -14, -17, -20, -23, -25, -27, -28, -28, -28, -27, -26, -24, -22, -19, -16, -13, -10, -7, -4, -1 };
static const int8_t FLAME_Y[FLAME_STEPS] = { -34, -34, -34, -33, -32, -31, -30, -28, -26, -23, -20, -17, -14, -11, -8, -5, -2, 1, 4, 6, 8, 9, 10, 11, 12, 12, 12,
	12, 11, 11, 10, 8, 7, 5, 2, -1, -4, -7, -10, -13, -16, -19, -22, -25, -27, -29, -31, -32, -33, -34, -34 };

static effect_t *add_effect(const int kind, const fixed_t x, const fixed_t y) {
	for (int i = 0; i < EFFECTS_MAX; i++) {
		effect_t *e = &state.game.effect[i];
		if (e->used) continue;
		*e = (effect_t){ .used = true, .kind = (uint8_t)kind, .x = x, .y = y, .target = -1, .source = -1 };
		return e;
	}
	return nullptr;
}

static void add_effect_on(const int kind, const unit_t *u) {
	fixed_t x, y;
	unit_center(u, &x, &y);
	add_effect(kind, x, y);
}

static void spell_sound(const int spell, const int x, const int y) {
	if (is_heard(x, y)) play_sound(SFX_SPELLS + SPELL[spell].sound);
}

// Magic and shells hurt all units near to a point but the one which sent them, those of its owner too. Further away it is
// only a quarter of the damage, and armor only helps against shells. The original compares the longer side of the distance.
static void explode(const unit_t *from, const int source, const int excluded, const fixed_t x, const fixed_t y, const int power, const bool armored, const bool air) {
	auto g = &state.game;
	const int tx = pixel(x) / TILE, ty = pixel(y) / TILE;
	crack_wall(tx, ty, power);
	for (int d = 0; d < 8; d += 2) crack_wall(tx + DIR_X[d], ty + DIR_Y[d], SDL_max(power / 4, 1));
	const int count = g->units;
	for (int i = 0; i < count; i++) {
		const unit_t *t = &g->unit[i];
		if (!t->used || t->dying || t->hidden || is_inert(t->type) || i == excluded || (is_flyer(t->type) && !air)) continue;
		fixed_t cx, cy;
		unit_center(t, &cx, &cy);
		const fixed_t dx = cx - x, dy = cy - y, side = longer(dx, dy);
		const int64_t far = (int64_t)side * side;
		if (far >= 0x700ll * FIXED * FIXED) continue;
		const int hit = (far >= 0x200ll * FIXED * FIXED ? power / 4 : power) - (armored ? unit_info(t)->armor + extra_armor(t) : 0);
		if (hit <= 0) continue;
		hurt(from, are_enemies(from, t) ? source : -1, i, vary(hit));
	}
}

static void burn(const effect_t *e, const int excluded, const int power) {
	explode(&e->from, living(e->source, &e->from), excluded, e->x, e->y, power, false, true);
}

// the hammer of a gryphon rider and the breath of a dragon fly like a fireball, but not as far
static bool breathe(const int source, const fixed_t px, const fixed_t py, const int power) {
	const unit_t *u = &state.game.unit[source];
	fixed_t x, y;
	unit_center(u, &x, &y);
	effect_t *e = add_effect(unit_info(u)->missile, x, y);
	if (!e) return false;
	e->left = longer(px - x, py - y);
	if (e->left > 0) { e->gx = scale(px - x, FIXED, e->left); e->gy = scale(py - y, FIXED, e->left); }
	else e->gy = FIXED;
	e->source = source; e->from = *u; e->power = power;
	return true;
}

// a new part of a blizzard falls down
static void drop_shard(effect_t *e) {
	e->age = -10;
	e->x = e->gx + (11 * (sim_rand(3) - 1) - 110) * FIXED; e->y = e->gy + (11 * (sim_rand(3) - 1) - 170) * FIXED;
	e->left = longer(e->gx - e->x, e->gy - e->y);
}

// move towards the goal, the longer side of the way gets the full speed
static bool fly(effect_t *e, const int speed) {
	const fixed_t dx = e->gx - e->x, dy = e->gy - e->y, far = longer(dx, dy);
	if (far <= speed * FIXED) { e->x = e->gx; e->y = e->gy; return true; }
	e->x += scale(dx, speed * FIXED, far); e->y += scale(dy, speed * FIXED, far);
	return false;
}

static void update_effect(effect_t *e) {
	auto g = &state.game;
	e->age++;
	switch (e->kind) {
		case EFFECT_MAGIC: case EFFECT_HEAL: case EFFECT_EXORCISM: if (e->age > 6 * 4) e->used = false; break;
		case EFFECT_RUNE: if (e->age > 20) e->used = false; break;
		case EFFECT_SHATTER: if (e->age > 4) e->used = false; break;
		case EFFECT_SIGHT: if (e->age > VISION_TICKS) e->used = false; break;
		case EFFECT_HAMMER: case EFFECT_FIREBALL: { // it slows down at the goal, explodes and flies on for four more explosions
			const int speed = e->left < 50 * FIXED ? MISSILE_SPEED / 2 : MISSILE_SPEED;
			e->x += e->gx * speed; e->y += e->gy * speed; e->left -= speed * FIXED;
			if (e->left >= 50 * FIXED) break;
			if (++e->count % 8 == 0) {
				if (is_heard(pixel(e->x) / TILE, pixel(e->y) / TILE)) play_sound(SFX_EXPLOSION);
				add_blast_at(BLAST_BIG, pixel(e->x), pixel(e->y));
				burn(e, living(e->source, &e->from), e->power ? e->power : FIREBALL_DAMAGE);
			}
			if (e->count >= (e->power ? BREATH_STEPS : FIREBALL_DAMAGE)) e->used = false;
			break;
		}
		case EFFECT_SHOT: { // the flame shield on its way to the unit
			const unit_t *t = &g->unit[e->target];
			if (!t->used || t->dying) { e->used = false; break; }
			unit_center(t, &e->gx, &e->gy);
			if (!fly(e, MISSILE_SPEED)) break;
			e->used = false;
			for (int k = 0, target = e->target; k < FLAMES; k++) { // the first one takes the place of this effect
				effect_t *f = add_effect(EFFECT_FLAME, 0, 0);
				if (!f) break;
				f->target = f->source = target; f->from = *t;
				f->age = k * 10; f->count = 512 + 3 * k; // the age is the position on the way
			}
			break;
		}
		case EFFECT_FLAME: { // the flames burn everybody but the unit in the middle
			if (living(e->target, &e->from) < 0 || --e->count <= 0) { e->used = false; break; }
			const unit_t *t = &g->unit[e->target];
			if (t->hidden) break;
			unit_center(t, &e->x, &e->y);
			e->x += FLAME_X[e->age % FLAME_STEPS] * FIXED; e->y += FLAME_Y[e->age % FLAME_STEPS] * FIXED;
			if (e->count % 16 == 1) burn(e, e->target, FLAME_DAMAGE);
			break;
		}
		case EFFECT_SHARD:
			if (e->age <= 0 || !fly(e, MISSILE_SPEED)) break;
			add_effect(EFFECT_SHATTER, e->x, e->y);
			burn(e, living(e->source, &e->from), WAVE_DAMAGE);
			if (e->count-- > 0) drop_shard(e);
			else e->used = false;
			break;
		case EFFECT_CLOUD:
			if (e->age % 24 != 15) break;
			if (e->count-- > 0) burn(e, living(e->source, &e->from), WAVE_DAMAGE);
			else e->used = false;
			break;
		case EFFECT_WHIRLWIND: { // it strolls around
			if (e->age % 3) break;
			if (e->count & 1) burn(e, living(e->source, &e->from), WHIRL_DAMAGE);
			if (--e->count <= 0) { e->used = false; break; }
			if (!fly(e, 1)) break;
			const int jitter_x = (sim_rand(128) - 64) * FIXED, jitter_y = (sim_rand(128) - 64) * FIXED; // the clamp evaluates its value several times
			e->gx = SDL_clamp(e->x + jitter_x, 0, (g->width * TILE - 1) * FIXED);
			e->gy = SDL_clamp(e->y + jitter_y, 0, (g->height * TILE - 1) * FIXED);
			break;
		}
	}
}

static void update_effects(void) {
	for (int i = 0; i < EFFECTS_MAX; i++) if (state.game.effect[i].used) update_effect(&state.game.effect[i]);
}

// a rune needs a free tile
static bool place_rune(const int x, const int y) {
	auto g = &state.game;
	if (!on_map(x, y) || g->occupied[y * g->width + x]) return false;
	int place = -1;
	for (int i = 0; i < RUNES_MAX; i++) {
		if (!g->rune[i].left) { if (place < 0) place = i; }
		else if (g->rune[i].x == x && g->rune[i].y == y) return false;
	}
	if (place < 0) return false;
	g->rune[place] = (trap_t){ (int16_t)x, (int16_t)y, RUNE_TICKS };
	add_effect(EFFECT_RUNE, (x * TILE + TILE / 2) * FIXED, (y * TILE + TILE / 2) * FIXED);
	return true;
}

static void update_runes(void) {
	auto g = &state.game;
	for (int i = 0; i < RUNES_MAX; i++) {
		trap_t *r = &g->rune[i];
		if (!r->left) continue;
		const int x = r->x * TILE + TILE / 2, y = r->y * TILE + TILE / 2, o = g->occupied[r->y * g->width + r->x] - 1;
		if (--r->left % RUNE_FLASH == 1) add_effect(EFFECT_RUNE, x * FIXED, y * FIXED);
		if (o < 0) continue;
		unit_t *u = &g->unit[o];
		r->left = 0;
		if (is_heard(r->x, r->y)) play_sound(SFX_EXPLOSION);
		add_blast_at(BLAST_BIG, x, y);
		if (u->armored || is_inert(u->type) || is_godlike(u->owner)) continue;
		if (u->hp <= RUNE_DAMAGE) kill(o, -1);
		else u->hp -= RUNE_DAMAGE;
	}
}

// Everything which changes with the time: mana, the duration of the spells and the life of skeletons and eyes. The
// result is false if the unit has died.
static bool update_magic(const int i) {
	unit_t *u = &state.game.unit[i];
	const info_t *type = unit_info(u);
	if (is_sapper(u->type) && (u->invisible || u->armored)) { kill(i, -1); return false; } // they do not survive this magic
	int16_t *const timers[] = { &u->invisible, &u->armored, &u->bloodlust, &u->haste, &u->shield };
	for (int k = 0; k < (int)SDL_arraysize(timers); k++) *timers[k] = (int16_t)approach(*timers[k], 1);
	const bool magic = type->flags & FLAG_MAGIC;
	if (magic ? u->mana == MANA_MAX : !type->decay) return true;
	if (u->pulse && --u->pulse) return true;
	u->pulse = (uint8_t)(magic ? MANA_TICKS : type->decay);
	if (magic) u->mana++;
	else if (u->mana) u->mana--;
	else if (u->hp < 5 || !(u->hp -= 5)) { kill(i, -1); return false; }
	return true;
}

// can the spell be cast on this unit
static bool can_enchant(const int spell, const int owner, const int target) {
	if (target < 0 || target >= state.game.units) return false;
	const unit_t *t = &state.game.unit[target];
	if (!t->used || t->dying || t->hidden || is_building(t->type) || is_inert(t->type) || is_unseen(t, owner)) return false;
	if (spell == SPELL_HEALING || spell == SPELL_POLYMORPH || spell == SPELL_BLOODLUST) return unit_info(t)->flags & FLAG_ORGANIC;
	return spell != SPELL_FLAME_SHIELD || !is_flyer(t->type);
}

// a caster gets the order for a spell, false if he cannot do it
static bool order_cast(const int i, const int spell, const int x, const int y, const int target) {
	unit_t *u = &state.game.unit[i];
	const spell_t *s = &SPELL[spell];
	if (!s->cost || s->caster != caster_of(u->type) || !knows_spell(u, spell)) return false;
	if ((state.game.cheats & CHEAT_MAGIC) && is_human(u->owner)) u->mana = MANA_MAX;
	if (u->mana < s->cost || (s->aimed && !can_enchant(spell, u->owner, target))) return false;
	set_order(u, ORDER_CAST, x, y, s->aimed ? target : -1);
	u->spell = (uint8_t)spell;
	return true;
}

// go to the target and start with the magic, the animation tells when it works
static void follow_cast(const int i) {
	unit_t *u = &state.game.unit[i];
	const spell_t *s = &SPELL[u->spell];
	if (u->mana < s->cost || (s->aimed && !can_enchant(u->spell, u->owner, u->target))) { set_order(u, ORDER_STOP, 0, 0, -1); return; }
	const unit_t *t = s->aimed ? &state.game.unit[u->target] : nullptr;
	const int x = t ? t->x : u->tx, y = t ? t->y : u->ty, size = t ? unit_info(t)->size : 1;
	if (s->range && unit_distance(u, x, y, size) > s->range) {
		if (!walk(i, x, y, size, s->range) && ++u->wait > 8) { set_order(u, ORDER_STOP, 0, 0, -1); u->pause = CAST_PAUSE; }
		return;
	}
	face(u, x, y);
	u->working = true;
}

// The victims are the units of others around the place, the healthy ones first. All of them together lose 50 hit points
// and the death knight gets them.
static void cast_coil(const int i, const int x, const int y) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	bool hit[UNITS_MAX] = {};
	for (int rest = COIL_DAMAGE; rest > 0;) {
		int best = -1;
		for (int k = 0; k < g->units; k++) {
			const unit_t *t = &g->unit[k];
			if (hit[k] || !t->used || t->dying || t->hidden || t->owner == u->owner || !(unit_info(t)->flags & FLAG_ORGANIC)) continue;
			if (unit_distance(t, x, y, 1) <= 2 && (best < 0 || t->hp > g->unit[best].hp)) best = k;
		}
		if (best < 0) break;
		const int power = SDL_min(rest, g->unit[best].hp);
		hit[best] = true;
		rest -= power;
		u->hp = SDL_min(u->hp + power, unit_info(u)->hp);
		const int m = shoot(i, best, 0, 0);
		if (m >= 0) g->missile[m].power = power;
	}
}

// all corpses near to a place stand up again as long as there is mana
static void raise_dead(const int i, const int tx, const int ty) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	for (int k = 0, count = g->units; k < count && u->mana >= SPELL[SPELL_RAISE_DEAD].cost; k++) {
		const unit_t c = g->unit[k];
		const int dx = c.x - tx, dy = c.y - ty;
		if (!c.used || c.dying != 2 || is_naval(c.type) || is_building(c.type) || dx * dx + dy * dy > 36) continue;
		int x = c.x, y = c.y;
		if (!can_stand(UNIT_SKELETON, x, y) && !find_exit(&c, UNIT_SKELETON, &x, &y)) continue; // somebody stands there
		remove_unit(k);
		const int s = add_unit(UNIT_SKELETON, u->owner, x, y);
		if (s < 0) return;
		add_effect_on(EFFECT_MAGIC, &g->unit[s]);
		spell_sound(SPELL_RAISE_DEAD, x, y);
		u->mana = (uint8_t)(u->mana - SPELL[SPELL_RAISE_DEAD].cost);
	}
}

// holy vision looks at seven places
static void cast_vision(const unit_t *u, const int x, const int y) {
	const fixed_t px = (x * TILE + TILE / 2) * FIXED, py = (y * TILE + TILE / 2) * FIXED;
	static const int8_t spots[][2] = { { 0, 0 }, { 0, -8 }, { 0, 8 }, { -6, -4 }, { 6, -4 }, { -6, 4 }, { 6, 4 } };
	for (int k = 0; k < (int)SDL_arraysize(spots); k++) {
		if (!on_map(x + spots[k][0], y + spots[k][1])) continue;
		effect_t *e = add_effect(EFFECT_SIGHT, px + spots[k][0] * TILE * FIXED, py + spots[k][1] * TILE * FIXED);
		if (e) e->from = *u;
		add_effect(EFFECT_MAGIC, px + spots[k][0] * TILE * FIXED, py + spots[k][1] * TILE * FIXED);
	}
}

// the undead lose hit points as long as there is mana, the closest ones first
static void cast_exorcism(const int i, const int x, const int y) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	const int cost = SPELL[SPELL_EXORCISM].cost;
	for (int r = 0; r <= 3; r++) for (int k = 0; k < g->units; k++) {
		const unit_t *e = &g->unit[k];
		if (!e->used || e->dying || e->hidden || k == i || !(unit_info(e)->flags & FLAG_UNDEAD) || unit_distance(e, x, y, 1) != r) continue;
		const int points = SDL_min(u->mana / cost, e->hp);
		if (points <= 0) continue;
		add_effect_on(EFFECT_EXORCISM, e);
		spell_sound(SPELL_EXORCISM, e->x, e->y);
		u->mana = (uint8_t)(u->mana - points * cost);
		hurt(u, are_enemies(u, e) ? i : -1, k, points);
	}
}

static bool cast_fireball(const int i, const int x, const int y) {
	const unit_t *u = &state.game.unit[i];
	const fixed_t px = (x * TILE + TILE / 2) * FIXED, py = (y * TILE + TILE / 2) * FIXED;
	fixed_t fx, fy;
	unit_center(u, &fx, &fy);
	effect_t *e = add_effect(EFFECT_FIREBALL, fx, fy);
	if (!e) return false;
	e->left = longer(px - fx, py - fy);
	if (e->left > 0) { e->gx = scale(px - fx, FIXED, e->left); e->gy = scale(py - fy, FIXED, e->left); }
	e->source = i; e->from = *u;
	return true;
}

static bool cast_flame_shield(const unit_t *u, const int target) {
	unit_t *t = &state.game.unit[target];
	if (t->shield) return false;
	fixed_t fx, fy;
	unit_center(u, &fx, &fy);
	effect_t *e = add_effect(EFFECT_SHOT, fx, fy);
	if (!e) return false;
	e->target = target; e->from = *t;
	t->shield = SHIELD_TICKS;
	return true;
}

// there is no corpse, but an animal
static void cast_polymorph(const int owner, const int target) {
	const unit_t *t = &state.game.unit[target];
	const int tx = t->x, ty = t->y;
	add_effect_on(EFFECT_MAGIC, t);
	count_loss(t, owner);
	remove_unit(target);
	if (can_stand(UNIT_CRITTER, tx, ty)) add_unit(UNIT_CRITTER, NEUTRAL, tx, ty);
}

// a new wave of a blizzard or of death and decay
static void cast_wave(const int i, const int spell, const int x, const int y) {
	const unit_t *u = &state.game.unit[i];
	const fixed_t px = (x * TILE + TILE / 2) * FIXED, py = (y * TILE + TILE / 2) * FIXED;
	for (int k = 0; k < WAVE_PARTS; k++) {
		const fixed_t ex = px + TILE * (sim_rand(5) - 2) * FIXED, ey = py + TILE * (sim_rand(5) - 2) * FIXED;
		effect_t *e = add_effect(spell == SPELL_BLIZZARD ? EFFECT_SHARD : EFFECT_CLOUD, ex, ey);
		if (!e) break;
		e->count = WAVE_HITS; e->gx = ex; e->gy = ey; e->source = i; e->from = *u;
		if (spell == SPELL_BLIZZARD) drop_shard(e);
	}
}

static bool cast_whirlwind(const int i, const int x, const int y) {
	const unit_t *u = &state.game.unit[i];
	const fixed_t px = (x * TILE + TILE / 2) * FIXED, py = (y * TILE + TILE / 2) * FIXED;
	const fixed_t ex = px + (sim_rand(128) - 64) * FIXED, ey = py + (sim_rand(128) - 64) * FIXED; // compilers may order arguments as they like
	effect_t *e = add_effect(EFFECT_WHIRLWIND, ex, ey);
	if (!e) return false;
	e->gx = px; e->gy = py; e->count = 800; e->source = i; e->from = *u;
	return true;
}

// the result is the number of runes which found a free place
static int cast_runes(const int x, const int y) {
	static const int8_t spots[5][2] = { { 0, 0 }, { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
	int placed = 0;
	for (int k = 0; k < 5; k++) placed += place_rune(x + spots[k][0], y + spots[k][1]);
	return placed;
}

// the moment in which the spell works
static void cast_spell(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	const int spell = u->spell, x = u->tx, y = u->ty, target = u->target;
	const spell_t *s = &SPELL[spell];
	const bool waves = spell == SPELL_BLIZZARD || spell == SPELL_DECAY; // they go on without end
	if (!waves) set_order(u, ORDER_STOP, 0, 0, -1);
	if (u->mana < s->cost || (s->aimed && !can_enchant(spell, u->owner, target))) return;
	unit_t *t = s->aimed ? &g->unit[target] : nullptr;
	int cost = s->cost;
	bool sound = true, sparks = false;
	switch (spell) {
		case SPELL_VISION: cast_vision(u, x, y); break;
		case SPELL_HEALING: {
			const int points = SDL_min(SDL_min(u->mana / cost, HEAL_MAX), unit_info(t)->hp - t->hp);
			if (points <= 0) return;
			t->hp += points;
			cost *= points;
			add_effect_on(EFFECT_HEAL, t);
			break;
		}
		case SPELL_EXORCISM: cast_exorcism(i, x, y); return;
		case SPELL_FIREBALL: if (!cast_fireball(i, x, y)) return; break;
		case SPELL_FLAME_SHIELD: if (!cast_flame_shield(u, target)) return; break;
		case SPELL_SLOW: if (t->haste < 0) return; t->haste = (int16_t)(t->haste > 0 ? 0 : -HASTE_TICKS); sparks = true; break;
		case SPELL_HASTE: if (t->haste > 0) return; t->haste = (int16_t)(t->haste < 0 ? 0 : HASTE_TICKS); sparks = true; break;
		case SPELL_INVISIBILITY: t->invisible = INVISIBLE_TICKS; sparks = true; break;
		case SPELL_BLOODLUST: t->bloodlust = BLOODLUST_TICKS; sparks = true; break;
		case SPELL_UNHOLY_ARMOR: t->armored = ARMOR_TICKS; if (t->hp > 1) t->hp -= t->hp / 2; sparks = true; break;
		case SPELL_POLYMORPH: cast_polymorph(u->owner, target); break;
		case SPELL_BLIZZARD: case SPELL_DECAY: cast_wave(i, spell, x, y); break;
		case SPELL_EYE: {
			int ex, ey;
			if (!find_exit(u, UNIT_EYE, &ex, &ey) || add_unit(UNIT_EYE, u->owner, ex, ey) < 0) return;
			break;
		}
		case SPELL_DEATH_COIL: cast_coil(i, x, y); sound = false; if (is_heard(u->x, u->y)) play_sound(SFX_SPELLS + s->sound); break;
		case SPELL_RAISE_DEAD: raise_dead(i, x, y); return;
		case SPELL_WHIRLWIND: if (!cast_whirlwind(i, x, y)) return; break;
		case SPELL_RUNES: { // the mana for those which do not fit is not lost
			const int placed = cast_runes(x, y);
			cost = cost * placed / 5;
			if (!placed) u->pause = CAST_PAUSE;
			break;
		}
	}
	if (sparks) add_effect_on(EFFECT_MAGIC, t);
	if (sound) spell_sound(spell, s->range ? x : u->x, s->range ? y : u->y);
	u->mana = (uint8_t)SDL_max(u->mana - cost, 0);
}


//==[[ Orders of the Units ]]===========================================================================================

static void update_harvest(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	if (u->target >= 0) { // gold mine
		unit_t *m = &g->unit[u->target];
		if (!m->used) { set_order(u, ORDER_STOP, 0, 0, -1); return; }
		if (unit_distance(u, m->x, m->y, 3) > reach(u)) { if (!walk(i, m->x, m->y, 3, reach(u))) u->wait++; return; }
		u->mine = u->target;
		hide(i);
		u->timer = 0;
		return;
	}
	if (is_tanker(u->type)) { set_order(u, ORDER_STOP, 0, 0, -1); return; } // its platform is gone
	if (!is_tree(u->tx, u->ty) || (!u->timer && unit_distance(u, u->tx, u->ty, 1) <= 1 && is_taken(u, u->tx, u->ty))) {
		int x = u->tx, y = u->ty;
		if (!find_tree(u, TREE_RANGE, &x, &y)) { set_order(u, ORDER_STOP, 0, 0, -1); return; }
		u->tx = (int16_t)x; u->ty = (int16_t)y; u->timer = 0;
	}
	if (unit_distance(u, u->tx, u->ty, 1) > 1) {
		if (!walk(i, u->tx, u->ty, 1, 1) && ++u->wait > 3) {
			int x = u->x, y = u->y;
			if (find_tree(u, TREE_RANGE, &x, &y)) { u->tx = (int16_t)x; u->ty = (int16_t)y; u->wait = 0; }
		}
		return;
	}
	face(u, u->tx, u->ty);
	u->working = true;
	const bool hatchet = (state.game.cheats & CHEAT_HATCHET) && is_human(u->owner);
	if (u->timer % 25 == 0 && is_heard(u->x, u->y)) play_sound(SFX_CHOP + SDL_rand(4)); // a stroke of the axe
	if (++u->timer < (hatchet ? CHEAT_CHOP_TICKS : CHOP_TICKS)) return;
	clear_scenery(u->tx, u->ty, false);
	u->carry = CARRY_LUMBER;
	u->order = ORDER_RETURN; u->timer = 0;
}

// a finished building of either race, the type is the one of the humans
static bool has_building(const int owner, const int type) {
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *u = &state.game.unit[i];
		if (u->used && !u->built && u->owner == owner && (u->type & ~1) == type) return true; // of both sides
	}
	return false;
}

// a castle or keep improves the gold of a delivery, a lumber mill the wood
static int delivery(const int owner, const int goods) {
	if (goods == CARRY_OIL) return has_building(owner, UNIT_REFINERY) ? 125 : 100;
	if (goods == CARRY_GOLD) return has_building(owner, UNIT_CASTLE) ? 120 : has_building(owner, UNIT_KEEP) ? 110 : 100;
	return has_building(owner, UNIT_MILL) ? 125 : 100;
}

static void update_return(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	const int b = find_depot(u, u->carry);
	if (b < 0) { set_order(u, ORDER_STOP, 0, 0, -1); return; }
	const unit_t *depot = &g->unit[b];
	const int size = unit_info(depot)->size;
	if (unit_distance(u, depot->x, depot->y, size) > reach(u)) { walk(i, depot->x, depot->y, size, reach(u)); return; }
	const int kind = u->carry == CARRY_GOLD || u->carry == CARRY_OIL ? u->carry : CARRY_LUMBER, amount = delivery(u->owner, kind);
	*(kind == CARRY_GOLD ? &g->gold[u->owner] : kind == CARRY_OIL ? &g->oil[u->owner] : &g->lumber[u->owner]) += amount;
	g->stat[u->owner][kind == CARRY_GOLD ? STAT_GOLD : kind == CARRY_OIL ? STAT_OIL : STAT_LUMBER] += amount;
	u->carry = 0;
	hide(i);
	u->order = ORDER_DEPOT; u->target = (int16_t)b; u->timer = 0; u->wait = 0;
}

// Attack an enemy who comes close, invisible units do not give themselves away. Mages who wait only dare to attack those
// who are not dangerous, sappers and the like stay where they are.
static bool watch(unit_t *u) {
	const info_t *type = unit_info(u);
	const int e = u->invisible ? -1 : find_enemy(u, is_human(u->owner) ? type->react_human : type->react_computer, -1);
	if (e < 0) return false;
	if (u->order == ORDER_STOP && is_timid(u) && (!(type->flags & FLAG_CASTER) || (!is_timid(&state.game.unit[e]) && (unit_info(&state.game.unit[e])->flags & FLAG_FIGHTER)))) return false;
	set_order(u, ORDER_ATTACK, u->x, u->y, e); u->eager = true;
	return true;
}

// workers repair damaged buildings and transports
static bool can_repair(const unit_t *u, const int target) {
	if (target < 0 || !is_worker(u->type)) return false;
	const unit_t *t = &state.game.unit[target];
	if (!t->used || t->dying || t->hidden || t->owner == NEUTRAL || are_enemies(u, t) || is_inert(t->type)) return false;
	return (is_building(t->type) || is_transport(t->type)) && t->hp < unit_info(t)->hp;
}

// a stroke of the hammer
static void repair(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	if (!can_repair(u, u->target)) return;
	unit_t *t = &g->unit[u->target];
	if (g->lumber[u->owner] < 1 || g->gold[u->owner] < 1) {
		if (u->owner == g->player) message(g->lumber[u->owner] < 1 ? localized(STR_MESSAGES, 70, "Need more lumber to repair.") : localized(STR_MESSAGES, 71, "Need more gold to repair."));
		set_order(u, ORDER_STOP, 0, 0, -1);
		return;
	}
	sound_hit(u);
	t->hp = SDL_min(t->hp + REPAIR_POINTS, unit_info(t)->hp);
	if (++t->strokes < REPAIR_STROKES) return;
	t->strokes = 0;
	g->lumber[u->owner]--; g->gold[u->owner]--;
}

static void halt(unit_t *u) { set_order(u, ORDER_STOP, 0, 0, -1); }

// back and forth, this ends with the first enemy like in the original
static void follow_patrol(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	if (watch(u)) return;
	if (u->wait && (g->tick + i) % 8) return; // somebody is in the way
	if (unit_distance(u, u->tx, u->ty, 1) && (walk(i, u->tx, u->ty, 1, 0) || ++u->wait <= 8)) return;
	const int16_t x = u->tx, y = u->ty;
	set_order(u, ORDER_PATROL, u->from_x, u->from_y, -1);
	u->from_x = x; u->from_y = y;
}

// only fight what comes into the range of the weapon
static void stand_ground(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	const unit_t *t = u->target >= 0 ? &g->unit[u->target] : nullptr;
	if (t && (!t->used || t->dying || t->hidden || is_unseen(t, u->owner) || !can_attack(u, t) || unit_distance(u, t->x, t->y, unit_info(t)->size) > range_of(u))) t = nullptr;
	if (!t) {
		u->target = -1;
		if ((g->tick + i) % 8 || u->invisible) return;
		u->target = (int16_t)find_enemy(u, range_of(u), -1);
		if (u->target < 0) return;
		t = &g->unit[u->target];
	}
	face(u, t->x + unit_info(t)->size / 2, t->y + unit_info(t)->size / 2);
	u->working = true;
}

static void follow_repair(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	if (!can_repair(u, u->target)) { halt(u); return; }
	const unit_t *t = &g->unit[u->target];
	const int size = unit_info(t)->size;
	if (unit_distance(u, t->x, t->y, size) > 1) {
		if (!walk(i, t->x, t->y, size, 1) && ++u->wait > 8) { halt(u); u->pause = CAST_PAUSE; }
		return;
	}
	face(u, t->x + size / 2, t->y + size / 2);
	u->working = true; // the script tells when the hammer hits
}

static void follow_attack(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	if (u->target < 0 || !g->unit[u->target].used || g->unit[u->target].dying || g->unit[u->target].hidden || is_unseen(&g->unit[u->target], u->owner)) { halt(u); return; }
	if ((u->eager || !is_human(u->owner)) && (g->tick + i) % 8 == 0) { // the orders of the player are obeyed
		const info_t *type = unit_info(u);
		u->target = (int16_t)find_enemy(u, is_human(u->owner) ? type->react_human : type->react_computer, u->target);
	}
	const unit_t *t = &g->unit[u->target];
	const int size = unit_info(t)->size;
	if (!can_attack(u, t)) { set_order(u, ORDER_MOVE, t->x, t->y, -1); return; }
	if (unit_distance(u, t->x, t->y, size) > range_of(u)) { walk(i, t->x, t->y, size, range_of(u)); return; }
	if ((u->eager || !is_human(u->owner)) && is_risky(u, t)) { halt(u); return; } // friends have come too close
	face(u, t->x + size / 2, t->y + size / 2);
	u->working = true; // the script tells when the target is hit
}

// the ground or a wall is hit until there is another order
static void attack_place(const int i) {
	unit_t *u = &state.game.unit[i];
	if (u->order == ORDER_WALL && !wall_at(u->tx, u->ty)) { halt(u); return; }
	if (unit_distance(u, u->tx, u->ty, 1) > range_of(u)) {
		if (!walk(i, u->tx, u->ty, 1, range_of(u)) && ++u->wait > 8) halt(u);
		return;
	}
	face(u, u->tx, u->ty);
	u->working = true;
}

// walk to a unit, next to an obstacle or onto a free tile
static void follow_demolish(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	const unit_t *t = u->target >= 0 ? &g->unit[u->target] : nullptr;
	if (t ? t->dying || t->hidden : u->tx < 0) { halt(u); return; } // the target is gone
	const int x = t ? t->x : u->tx, y = t ? t->y : u->ty, size = t ? unit_info(t)->size : 1;
	const int range = t || is_tree(x, y) || is_rock(x, y) || wall_at(x, y) ? 1 : 0;
	if (unit_distance(u, x, y, size) <= range) demolish(i);
	else if (!walk(i, x, y, size, range) && ++u->wait > 8) halt(u);
}

static void follow_board(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	if (u->target < 0 || !g->unit[u->target].used || g->unit[u->target].dying) { halt(u); return; }
	const int transport = u->target;
	const unit_t *t = &g->unit[transport];
	const int hull = unit_info(t)->size;
	if (unit_distance(u, t->x, t->y, hull) > SHORE_REACH) walk(i, t->x, t->y, hull, SHORE_REACH); // wait at the coast if it is away
	else if (cargo(transport) < CARGO_MAX) { hide(i); set_order(u, ORDER_ABOARD, 0, 0, transport); }
	else halt(u);
}

// walk to the place of a new building and start it
static void follow_build(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	const int size = info(u->build)->size;
	if (unit_distance(u, u->tx, u->ty, size) > reach(u)) {
		if (!is_human(u->owner) && ++u->timer > BUILDER_STEPS) { halt(u); return; }
		if (!walk(i, u->tx, u->ty, size, 0) && ++u->wait > 8) { if (u->owner == g->player) message(phrase(PHRASE_NO_WAY)); halt(u); }
		return;
	}
	const int problem = check_site(u->build, u->tx, u->ty, i);
	if (problem) { if (u->owner == g->player) { voice_over(SFX_PLACE_ERROR); tell_site(problem); } halt(u); return; }
	if (!can_pay(u->owner, info(u->build))) { halt(u); return; }
	if (is_full(u->owner)) { if (u->owner == g->player) message(localized(STR_MESSAGES, 66, "Cannot create that unit.")); halt(u); return; }
	pay(u->owner, info(u->build), 1);
	hide(i);
	int oil = 0;
	const int patch = is_platform(u->build) ? patch_at(u->tx, u->ty) : -1;
	if (patch >= 0) { oil = g->unit[patch].value; remove_unit(patch); }
	const int b = add_unit(u->build, u->owner, u->tx, u->ty);
	if (b < 0) { unhide(i, u); halt(u); return; }
	g->unit[b].value = oil;
	g->unit[b].built = true; g->unit[b].hp = 1;
	if (u->owner == g->player) play_sound(SFX_CONSTRUCTION);
	u->target = (int16_t)b;
}

// follow the current order of a unit
// Units which move to a unit of their own side follow it until it does something else than to walk or to wait.
static void follow_unit(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	const unit_t *t = &g->unit[u->target];
	if (!t->used || t->dying || t->hidden || t->owner != u->owner) { halt(u); return; }
	const bool leads = t->order == ORDER_STOP || t->order == ORDER_MOVE || t->order == ORDER_PATROL;
	const int size = unit_info(t)->size;
	if (unit_distance(u, t->x, t->y, size) <= 1) {
		u->timer = 1; // it has been reached
		if (!leads) halt(u);
		else if (!is_worker(u->type) && (g->tick + i) % 8 == 0) watch(u);
	} else if (u->timer && !leads) halt(u);
	else if (!walk(i, t->x, t->y, size, 1) && !leads && ++u->wait > 8) halt(u);
}

static void follow_move(const int i) {
	unit_t *u = &state.game.unit[i];
	if (u->target >= 0) follow_unit(i);
	else if (!unit_distance(u, u->tx, u->ty, 1) || (!walk(i, u->tx, u->ty, 1, 0) && ++u->wait > 8)) {
		halt(u);
		if (is_transport(u->type) && is_docked(u) && is_heard(u->x, u->y)) play_sound(SFX_DOCK);
	}
}

static void update_order(const int i) {
	unit_t *u = &state.game.unit[i];
	switch (u->order) {
		case ORDER_STOP: if (!is_worker(u->type) && (state.game.tick + i) % 8 == 0) watch(u); break;
		case ORDER_MOVE: follow_move(i); break;
		case ORDER_PATROL: follow_patrol(i); break;
		case ORDER_STAND: stand_ground(i); break;
		case ORDER_REPAIR: follow_repair(i); break;
		case ORDER_ATTACK: follow_attack(i); break;
		case ORDER_GROUND: case ORDER_WALL: attack_place(i); break;
		case ORDER_DEMOLISH: follow_demolish(i); break;
		case ORDER_BOARD: follow_board(i); break;
		case ORDER_CAST: follow_cast(i); break;
		case ORDER_HARVEST: update_harvest(i); break;
		case ORDER_RETURN: update_return(i); break;
		case ORDER_BUILD: follow_build(i); break;
	}
}

// Units on land who have nothing to do turn a bit from time to time, more often to the right than to the left. They get
// the chance for it every fifth tick, whenever their idle animation starts again.
static void look_around(const int i) {
	unit_t *u = &state.game.unit[i];
	if (u->ox || u->oy || (u->order != ORDER_STOP && (u->order != ORDER_STAND || u->target >= 0))) return;
	if (is_siege(u->type) || is_naval(u->type) || is_flyer(u->type) || (state.game.tick + i) % 5) return;
	const int turn = sim_rand(256);
	if (turn < 4) u->dir = (uint8_t)((u->dir + (turn ? 1 : 7)) % 8);
}

static void update_unit(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	if (is_inert(u->type)) return;
	if (u->dying) {
		if (++u->timer > TICK_RATE * 60) remove_unit(i);
		else animate(i);
		return;
	}
	if (is_building(u->type)) { update_building(i); return; }
	if (u->hidden) {
		if (u->order == ORDER_DEPOT) { // the goods are unloaded, then back to work
			if (++u->timer < INSIDE_TICKS) return;
			unhide(i, u->target >= 0 ? &g->unit[u->target] : u);
			u->order = ORDER_HARVEST; u->target = u->mine; u->timer = 0;
			if (is_worker(u->type) && g->computer[u->owner].active) gather(i); // the computers decide again what they need
			return;
		}
		if (u->order != ORDER_HARVEST) return; // builders wait for their building
		if (++u->timer < INSIDE_TICKS) return;
		unit_t *m = u->mine >= 0 ? &g->unit[u->mine] : nullptr;
		if (!m) { unhide(i, u); set_order(u, ORDER_STOP, 0, 0, -1); return; }
		unhide(i, m);
		u->carry = is_tanker(u->type) ? CARRY_OIL : CARRY_GOLD; u->order = ORDER_RETURN; u->timer = 0;
		m->value -= 100;
		if (m->value <= 0) {
			const char *text = phrase(is_platform(m->type) ? PHRASE_OIL_EMPTY : PHRASE_MINE_EMPTY);
			if (u->owner == g->player) message(text); // the others keep it to themselves
			remove_building(u->mine); // it collapses
		}
		return;
	}
	look_around(i);
	if (u->type == UNIT_CRITTER && u->order == ORDER_STOP && !u->ox && !u->oy && !sim_rand(CRITTER_REST)) { // they stroll around
		const int d = sim_rand(8), x = u->x + DIR_X[d], y = u->y + DIR_Y[d];
		if (on_map(x, y) && is_open(false, x, y)) walk(i, x, y, 1, 0);
	}
	if (u->type == UNIT_BERSERKER && u->hp < unit_info(u)->hp && g->tick % TICK_RATE == 0 && has_upgrade(u->owner, UP_REGENERATION)) u->hp++;
	if (!update_magic(i)) return;
	u->working = false;
	if (!u->ox && !u->oy) update_order(i); // new orders are only followed on a tile
	if (!u->used || u->hidden || u->dying) return;
	set_anim(u, u->working && !u->ox && !u->oy ? ANIM_ATTACK : u->ox || u->oy || is_flyer(u->type) ? ANIM_MOVE : ANIM_STILL);
	animate(i);
}


//==[[ Computer Routines ]]=============================================================================================

// The scripts of the computer players are stored in the resource ids->ai. It starts with an offset for every AI type of
// a map. At this offset follow the offsets of the build list and of the list with the pace of the buildings and the script.
// The script knows four commands: 0 var value (set a variable), 1 offset (jump), 2 ticks (wait) and 3 condition
// (wait until it is true). It has been decoded from the original executable.

static void load_computer(const int owner, const int type, const int side) {
	const blob_t b = res(ARC_MAIN, ids->ai);
	const size_t entry = type < AI_TYPES ? rd16(b, (size_t)type * 2) : 0; // maps of the expansion have more types
	state.game.computer[owner] = (computer_t){ .active = entry != 0, .side = (uint8_t)side, .pc = (uint16_t)(entry + 4), .builds = (uint16_t)rd16(b, entry) };
	state.game.pace[owner] = entry ? (uint16_t)rd16(b, entry + 2) : 0;
}

// count the units of a type, with the ones in training
static int count_units(const int owner, const int type) {
	int n = 0;
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *u = &state.game.unit[i];
		if (u->used && u->owner == owner && !u->dying) n += (u->type == type) + (u->train == type + 1);
	}
	return n;
}

// what the units of the computer are good for
enum { FORCE_NONE, FORCE_LAND, FORCE_SEA, FORCE_AIR };
static int force_of(const int type) {
	if (is_building(type) || type == UNIT_EYE || is_worker(type) || is_tanker(type) || is_transport(type) || type == UNIT_MACHINE || type == UNIT_MACHINE + 1) return FORCE_NONE;
	return is_naval(type) ? FORCE_SEA : is_flyer(type) ? FORCE_AIR : FORCE_LAND;
}

static int count_force(const int owner, const int force) {
	int n = 0;
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *u = &state.game.unit[i];
		n += u->used && u->owner == owner && !u->dying && force_of(u->type) == force;
	}
	return n;
}

static bool condition(const int owner, const int which) {
	const computer_t *c = &state.game.computer[owner];
	const int side = c->side;
	switch (which) {
		case 0: return count_units(owner, UNIT_SHIPYARD + side) > 0; // shipyard
		case 1: return count_units(owner, UNIT_KEEP + side) > 0; // keep or stronghold
		case 2: return count_units(owner, UNIT_CASTLE + side) > 0; // castle or fortress
		case 3: return count_units(owner, UNIT_PEASANT + side) >= c->var[AI_WORKERS];
		case 4: return count_force(owner, FORCE_LAND) >= c->var[AI_SOLDIERS] * c->var[AI_SOLDIERS_ON];
		case 5: return count_force(owner, FORCE_SEA) >= c->var[AI_SHIPS] * c->var[AI_SHIPS_ON];
		case 6: return count_force(owner, FORCE_AIR) >= c->var[AI_FLYERS] * c->var[AI_FLYERS_ON];
		case 7: return count_units(state.game.player, UNIT_PEASANT) + count_units(state.game.player, UNIT_PEON) > 0;
		default: return false;
	}
}

static void run_script(const int owner) {
	computer_t *c = &state.game.computer[owner];
	if (c->wait) { c->wait--; return; }
	const blob_t b = res(ARC_MAIN, ids->ai);
	for (int n = 0; n < 256 && !c->wait; n++) {
		switch (rd8(b, c->pc)) {
			case 0: {
				const size_t var = rd8(b, (size_t)c->pc + 1);
				if (var < AI_VARS) c->var[var] = (uint8_t)rd8(b, (size_t)c->pc + 2);
				c->pc += 3;
				break;
			}
			case 1: c->pc = (uint16_t)rd16(b, (size_t)c->pc + 1); break;
			case 2: c->wait = rd32(b, (size_t)c->pc + 1); c->pc += 5; break;
			case 3:
				if (!condition(owner, (int)rd8(b, (size_t)c->pc + 1))) return;
				c->pc += 2;
				break;
			default: c->active = false; return;
		}
	}
}

// The tiles which a worker or tanker can reach. Buildings and units which stand around are in the way, the others will move on.
static bool is_passable(const bool naval, const int x, const int y) {
	if (!(naval ? is_water(x, y) : is_ground(x, y))) return false;
	const int o = state.game.occupied[y * state.game.width + x];
	return !o || (!is_building(state.game.unit[o - 1].type) && state.game.unit[o - 1].order != ORDER_STOP);
}

static void explore(const unit_t *u) {
	static uint16_t queue[MAP_MAX * MAP_MAX];
	const bool naval = is_naval(u->type);
	const int w = state.game.width, stride = naval ? 2 : 1;
	memset(reached, 0, sizeof(reached));
	int head = 0, tail = 0;
	queue[tail++] = (uint16_t)(u->y * w + u->x);
	reached[u->y * w + u->x] = true;
	while (head < tail) {
		const int c = queue[head++];
		for (int d = 0; d < 8; d++) {
			const int x = c % w + DIR_X[d] * stride, y = c / w + DIR_Y[d] * stride;
			if (!on_map(x, y) || reached[y * w + x] || !is_passable(naval, x, y)) continue;
			if (naval && (!is_passable(true, x + 1, y) || !is_passable(true, x, y + 1) || !is_passable(true, x + 1, y + 1))) continue;
			reached[y * w + x] = true;
			queue[tail++] = (uint16_t)(y * w + x);
		}
	}
}

// a place for the computer: the worker has to get there and there must be a way around the building
static bool good_site(const int type, const int x, const int y, const int worker) {
	if (!can_build(type, x, y, worker)) return false;
	const int size = info(type)->size, w = state.game.width;
	bool access = false;
	for (int v = y - 1; v <= y + size; v++) for (int u = x - 1; u <= x + size; u++) {
		if (!on_map(u, v)) continue;
		access |= reached[v * w + u];
		const int o = state.game.occupied[v * w + u];
		if (o && (is_building(state.game.unit[o - 1].type))) return false;
	}
	return access;
}

static int find_hall(int owner, const unit_t *u);

// Send a worker to a free place for a building. The computers place their buildings on a grid around the hall, so there
// are always ways between them. A new hall is built close to a gold mine which has none and a shipyard at the next coast.
// Without a place the result is false.
static bool build_somewhere(const int worker, const int type) {
	auto g = &state.game;
	unit_t *u = &g->unit[worker];
	int cx = u->x, cy = u->y;
	explore(u);
	if (is_hall(type)) {
		for (int i = 0, best = INT32_MAX; i < g->units; i++) {
			const unit_t *m = &g->unit[i];
			if (!m->used || m->type != UNIT_MINE) continue;
			bool taken = false;
			for (int k = 0; k < g->units; k++) taken |= g->unit[k].used && is_hall(g->unit[k].type) && unit_distance(&g->unit[k], m->x, m->y, 3) < 12;
			const int d = unit_distance(u, m->x, m->y, 3);
			if (!taken && d < best) { best = d; cx = m->x; cy = m->y; }
		}
	}
	else {
		const int hall = find_hall(u->owner, u);
		if (hall >= 0) { cx = g->unit[hall].x; cy = g->unit[hall].y; }
	}
	const int step = type == UNIT_FARM || type == UNIT_FARM + 1 ? FARM_STEP : is_hall(type) || is_shore(type) ? 1 : HOUSE_STEP;
	for (int r = step; r < SDL_max(g->width, g->height); r += step) for (int y = cy - r; y <= cy + r; y += step) for (int x = cx - r; x <= cx + r; x += step) {
		if (SDL_max(abs(x - cx), abs(y - cy)) != r || !good_site(type, x, y, worker)) continue;
		u->build = (uint8_t)type;
		set_order(u, ORDER_BUILD, x, y, -1);
		return true;
	}
	return false;
}

// buildings which have become stronger still count for the list
static int count_houses(const int owner, const int type, const int side) {
	int n = count_units(owner, type + side);
	if (type == UNIT_HALL) n += count_units(owner, UNIT_KEEP + side) + count_units(owner, UNIT_CASTLE + side);
	if (type == UNIT_TOWER) n += count_units(owner, UNIT_GUARD_TOWER + side) + count_units(owner, UNIT_CANNON_TOWER + side);
	return n;
}

// Entries of the build list from 128 on are research. The numbers have been derived from the order of the lists, where
// they follow the building which is needed. The spells of the mage tower (147 to 151) are assigned in the order of its buttons.
static int listed_research(const int entry) {
	switch (entry) { // index of RESEARCHES
		case 128: case 129: return 3; // arrows
		case 130: return 4;
		case 131: return 7; // marksmanship
		case 132: return 6; // longbow
		case 133: return 5; // scouting
		case 134: case 135: return 0; // swords
		case 136: case 137: return 1; // shields
		case 138: case 139: return 2; // catapults
		case 140: case 141: return 8; // ship cannons
		case 142: case 143: return 9; // ship armor
		case 144: return 10; // paladins
		case 147: return 14; // flame shield
		case 148: return 13; // slow
		default: return entry >= 145 && entry <= 151 ? entry - 145 + 11 : -1; // the other spells
	}
}

// An idle building of a computer counts until it trains or researches something. The list has the numbers for the types from
// the farm to the castle. With 0xffff the building does nothing at all.
static bool is_rested(const int owner, const unit_t *b) {
	if (b->type >= UNIT_MINE) return true;
	if (!state.game.pace[owner]) return true; // an old save
	const blob_t list = res(ARC_MAIN, ids->ai);
	const uint32_t pace = rd16(list, (size_t)state.game.pace[owner] + (size_t)(b->type - UNIT_FARM) * 2);
	return pace != 0xffff && b->wait >= (int)pace * AI_PACE;
}

// the oil costs cannot be paid without tankers
static bool can_save(const int owner, const info_t *what) {
	return state.game.oil[owner] >= what->oil || count_units(owner, UNIT_TANKER + state.game.computer[owner].side) > 0;
}

// does a computer want units of a type but has not got a single one
static bool is_missing(const int owner, const int var, int type) {
	const computer_t *c = &state.game.computer[owner];
	type += c->side;
	const int better = promoted(owner, type);
	return c->var[var] && !count_units(owner, type) && (better == type || !count_units(owner, better));
}

// The soldiers are more important than research, gryphons and machines: some houses wait for the first one of a kind.
static bool holds_back(const int owner, const int house) {
	const bool soldiers = is_missing(owner, AI_KNIGHTS, UNIT_KNIGHT) && is_missing(owner, AI_FOOTMEN, UNIT_FOOTMAN);
	switch (house) {
		case UNIT_MILL: return is_missing(owner, AI_ARCHERS, UNIT_ARCHER);
		case UNIT_FOUNDRY: return is_missing(owner, AI_DESTROYERS, UNIT_DESTROYER);
		case UNIT_CHURCH: return is_missing(owner, AI_KNIGHTS, UNIT_KNIGHT);
		case UNIT_SMITH: return soldiers;
		case UNIT_MAGE_TOWER: case UNIT_AVIARY: case UNIT_INVENTOR: return soldiers && has_building(owner, UNIT_BARRACKS);
		default: return false;
	}
}

// follow an entry of the build list which is not a building, false if it is worth to wait for the resources
static bool advance(const int owner, const int entry, const int step) {
	auto g = &state.game;
	const int side = g->computer[owner].side;
	if (entry == 152 || entry == 153) { // keep and castle
		const int to = entry == 152 ? UNIT_KEEP : UNIT_CASTLE;
		if (has_building(owner, UNIT_CASTLE) || has_building(owner, to) || count_units(owner, to + side)) return true;
		if (!has_needed(owner, to)) return true;
		for (int i = 0; i < g->units; i++) {
			const unit_t *b = &g->unit[i];
			if (!b->used || b->owner != owner || b->built || b->train || b->type != (to == UNIT_KEEP ? UNIT_HALL : UNIT_KEEP) + side || !can_save(owner, info(to + side)) || !is_rested(owner, b)) continue;
			if (!can_pay(owner, info(to + side))) return false;
			upgrade_building(i, to + side);
			return true;
		}
		return true;
	}
	const int which = listed_research(entry);
	if (which < 0) return true;
	const research_t *r = &RESEARCHES[which];
	if (has_upgrade(owner, r->id[side] + step)) return true;
	const int id = next_upgrade(owner, r);
	if (id < 0 || !can_save(owner, &RESEARCH[id]) || holds_back(owner, r->house)) return true;
	if (r->house == UNIT_MAGE_TOWER && is_missing(owner, AI_MAGES, UNIT_MAGE)) return true;
	for (int i = 0; i < g->units; i++) {
		const unit_t *b = &g->unit[i];
		if (!b->used || b->owner != owner || b->built || b->train || b->research || (b->type & ~1) != r->house || !is_rested(owner, b)) continue;
		if (!can_pay(owner, &RESEARCH[id])) return false;
		start_research(i, id);
		return true;
	}
	return true;
}

// has a player enough for something and for all buildings whose builders are still on their way
static bool can_spare(const int owner, const info_t *what) {
	auto g = &state.game;
	int gold = what->gold, lumber = what->lumber, oil = what->oil;
	for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i];
		if (!u->used || u->dying || u->hidden || u->owner != owner || u->order != ORDER_BUILD) continue;
		const info_t *type = info(u->build);
		gold += type->gold; lumber += type->lumber; oil += type->oil;
	}
	return g->gold[owner] >= gold && g->lumber[owner] >= lumber && g->oil[owner] >= oil;
}

// the next missing entry of the build list, several workers can build at the same time but each something else
static void build_next(const int owner) {
	auto g = &state.game;
	const computer_t *c = &g->computer[owner];
	const blob_t b = res(ARC_MAIN, ids->ai);
	int worker = -1;
	uint8_t pending[UNIT_TYPES] = {}; // building sites and builders on their way to one
	for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i];
		if (!u->used || u->owner != owner || u->dying) continue;
		if (u->built) pending[u->type]++;
		if (!is_worker(u->type) || u->hidden) continue;
		if (u->order == ORDER_BUILD) pending[u->build]++;
		else if (u->order != ORDER_REPAIR && !u->carry) worker = i;
	}
	// farms are not part of the list, they are built before the food runs out
	const int farm = UNIT_FARM + c->side;
	if (worker >= 0 && count_houses(owner, UNIT_HALL, c->side) && pending[farm] * 4 + food_supply(owner) <= food_used(owner) + FARM_RESERVE) {
		if (can_spare(owner, info(farm)) && build_somewhere(worker, farm)) return;
		if (food_used(owner) >= food_supply(owner) && !pending[farm]) return; // save the resources
	}
	uint8_t wanted[256] = {};
	for (int k = 0; k < c->var[AI_BUILDS]; k++) {
		const int entry = (int)rd8(b, (size_t)c->builds + (size_t)k);
		if (entry == 0xff) return;
		if (entry >= 128) {
			const bool second = entry <= 143 && (entry & 1) && (entry < 130 || entry > 133);
			if (!advance(owner, entry, second)) return;
			continue;
		}
		const int type = (entry & ~1) + c->side; // the list is the same for both sides
		const info_t *what = info(type);
		if (++wanted[entry] <= count_houses(owner, entry & ~1, c->side) || !what || !is_building(type) || is_inert(type) || pending[type] || !can_save(owner, what) || !has_needed(owner, type)) continue;
		if (worker < 0 || !can_spare(owner, what)) return; // save the resources
		if (build_somewhere(worker, type)) return;
	}
}

// does a worker of a computer care for lumber
static bool is_lumberjack(const unit_t *u) {
	if (u->carry) return u->carry == CARRY_LUMBER;
	return u->mine < 0 && (u->order == ORDER_HARVEST || u->order == ORDER_RETURN || u->order == ORDER_DEPOT);
}

// the number of workers who should chop wood, small towns take care of the gold first
static int wanted_lumberjacks(const int owner, const int workers) {
	const int gold = state.game.gold[owner], lumber = state.game.lumber[owner];
	if ((gold < 500 && workers < 5) || lumber >= 2000 || (gold < 1000 && lumber >= 500)) return 0;
	return lumber < 500 && gold >= 1000 ? (workers * 3 + 3) / 4 : workers / 2;
}

static int land_at(int x, int y);
static int sea_at(int x, int y);

// is one of the grid cells around a building part of this sea
static bool touches_sea(const unit_t *b, const int sea) {
	for (int y = b->y - 2; y < b->y + 5; y++) for (int x = b->x - 2; x < b->x + 5; x++) if (sea_at(x, y) == sea) return true;
	return false;
}

// the gold mine with the shortest way to the hall, the one of the worker counts half
static bool gather_gold(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	const int hall = find_depot(u, CARRY_GOLD);
	if (hall < 0) return false;
	int best = -1;
	for (int k = 0, near = INT32_MAX; k < g->units; k++) {
		const unit_t *m = &g->unit[k];
		if (!m->used || m->type != UNIT_MINE || m->value <= 0 || land_at(m->x, m->y) != land_at(u->x, u->y)) continue;
		const int d = square_distance(m->x, m->y, 3, g->unit[hall].x, g->unit[hall].y, unit_info(&g->unit[hall])->size) + unit_distance(u, m->x, m->y, 3) / 2;
		if (d < near) { near = d; best = k; }
	}
	if (best < 0) return false;
	set_order(u, ORDER_HARVEST, g->unit[best].x, g->unit[best].y, best);
	u->mine = (int16_t)best;
	return true;
}

static bool gather_lumber(const int i) {
	unit_t *u = &state.game.unit[i];
	int x = u->x, y = u->y;
	if (!find_tree(u, state.game.width * 3 / 4, &x, &y)) return false;
	set_order(u, ORDER_HARVEST, x, y, -1);
	u->mine = -1;
	return true;
}

// a worker of a computer without a job gets what is needed most
static void gather(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	if (u->carry) { u->order = ORDER_RETURN; u->target = -1; u->timer = 0; return; }
	int workers = 0, jacks = 0;
	for (int k = 0; k < g->units; k++) {
		const unit_t *w = &g->unit[k];
		if (!w->used || w->dying || w->owner != u->owner || !is_worker(w->type)) continue;
		workers++;
		jacks += k != i && is_lumberjack(w);
	}
	if (jacks < wanted_lumberjacks(u->owner, workers) && gather_lumber(i)) return;
	if (!gather_gold(i) && !gather_lumber(i)) set_order(u, ORDER_STOP, 0, 0, -1);
}

// How a building of a computer chooses what to train: the first step which fits counts, even if the player has to wait
// for the resources. chance is a mask for a random number, with it a step is only taken from time to time.
enum { TRAIN_MORE, TRAIN_FIRST }; // up to the wanted number or only if there is none yet
static const struct { uint8_t house, var, type, mode, chance; } TRAINING[] = {
	{ UNIT_BARRACKS, AI_FOOTMEN, UNIT_FOOTMAN, TRAIN_FIRST, 0 }, { UNIT_BARRACKS, AI_KNIGHTS, UNIT_KNIGHT, TRAIN_FIRST, 0 }, { UNIT_BARRACKS, AI_ARCHERS, UNIT_ARCHER, TRAIN_FIRST, 0 },
	{ UNIT_BARRACKS, AI_ARCHERS, UNIT_ARCHER, TRAIN_MORE, 3 }, { UNIT_BARRACKS, AI_CATAPULTS, UNIT_BALLISTA, TRAIN_MORE, 7 }, { UNIT_BARRACKS, AI_KNIGHTS, UNIT_KNIGHT, TRAIN_MORE, 0 },
	{ UNIT_BARRACKS, AI_FOOTMEN, UNIT_FOOTMAN, TRAIN_MORE, 0 }, { UNIT_BARRACKS, AI_CATAPULTS, UNIT_BALLISTA, TRAIN_FIRST, 0 }, { UNIT_BARRACKS, AI_ARCHERS, UNIT_ARCHER, TRAIN_MORE, 0 },
	{ UNIT_BARRACKS, AI_CATAPULTS, UNIT_BALLISTA, TRAIN_MORE, 0 },
	{ UNIT_SHIPYARD, AI_TANKERS, UNIT_TANKER, TRAIN_FIRST, 0 }, { UNIT_SHIPYARD, AI_DESTROYERS, UNIT_DESTROYER, TRAIN_FIRST, 0 }, { UNIT_SHIPYARD, AI_TRANSPORTS, UNIT_TRANSPORT, TRAIN_FIRST, 0 },
	{ UNIT_SHIPYARD, AI_DESTROYERS, UNIT_DESTROYER, TRAIN_MORE, 3 }, { UNIT_SHIPYARD, AI_BATTLESHIPS, UNIT_BATTLESHIP, TRAIN_MORE, 7 }, { UNIT_SHIPYARD, AI_SUBMARINES, UNIT_SUBMARINE, TRAIN_MORE, 7 },
	{ UNIT_SHIPYARD, AI_TRANSPORTS, UNIT_TRANSPORT, TRAIN_MORE, 7 }, { UNIT_SHIPYARD, AI_TANKERS, UNIT_TANKER, TRAIN_MORE, 0 }, { UNIT_SHIPYARD, AI_DESTROYERS, UNIT_DESTROYER, TRAIN_MORE, 0 },
	{ UNIT_SHIPYARD, AI_BATTLESHIPS, UNIT_BATTLESHIP, TRAIN_MORE, 0 }, { UNIT_SHIPYARD, AI_TRANSPORTS, UNIT_TRANSPORT, TRAIN_MORE, 0 }, { UNIT_SHIPYARD, AI_SUBMARINES, UNIT_SUBMARINE, TRAIN_MORE, 0 },
	{ UNIT_MAGE_TOWER, AI_MAGES, UNIT_MAGE, TRAIN_MORE, 0 }, { UNIT_INVENTOR, AI_MACHINES, UNIT_MACHINE, TRAIN_MORE, 0 }, { UNIT_AVIARY, AI_GRYPHONS, UNIT_GRYPHON, TRAIN_MORE, 0 },
};

static void train_wanted(const int owner, const int house) {
	const computer_t *c = &state.game.computer[owner];
	if (holds_back(owner, state.game.unit[house].type & ~1)) return;
	for (int k = 0; k < (int)SDL_arraysize(TRAINING); k++) {
		const auto t = &TRAINING[k];
		if (t->house != (state.game.unit[house].type & ~1) || !c->var[t->var]) continue;
		const int type = t->type + c->side, better = promoted(owner, type);
		const int n = count_units(owner, type) + (better != type ? count_units(owner, better) : 0);
		if (n >= (t->mode == TRAIN_FIRST ? 1 : c->var[t->var])) continue;
		if (t->chance && sim_rand(t->chance + 1) != 1) continue;
		if (!has_needed(owner, type) || !can_save(owner, info(better))) continue;
		train_unit(house, type);
		return;
	}
}

// An idle tanker takes oil from the own platform with the shortest way to its harbor, the way of the tanker counts half.
// If there is no oil left it builds a new one on the patch which is the closest to the harbor.
static void drill(const int owner, const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	const int type = UNIT_PLATFORM + g->computer[owner].side, sea = sea_at(u->x, u->y);
	int harbor = -1, platform = -1, patch = -1;
	for (int k = 0, near = INT32_MAX; k < g->units; k++) {
		const unit_t *b = &g->unit[k];
		if (!b->used || b->dying || b->built || b->owner != owner || !(is_shipyard(b->type) || is_refinery(b->type)) || !touches_sea(b, sea)) continue;
		const int d = unit_distance(u, b->x, b->y, 3);
		if (d < near) { near = d; harbor = k; }
	}
	if (harbor < 0) return;
	const unit_t *h = &g->unit[harbor];
	bool building = false;
	explore(u);
	for (int k = 0, near = INT32_MAX, close = INT32_MAX; k < g->units; k++) {
		const unit_t *e = &g->unit[k];
		if (!e->used || e->dying) continue;
		building |= e->owner == owner && is_tanker(e->type) && e->order == ORDER_BUILD;
		const int way = square_distance(h->x, h->y, 3, e->x, e->y, 3), d = way + unit_distance(u, e->x, e->y, 3) / 2;
		if (e->type == type && e->owner == owner && !e->built && e->value > 0 && d < near && touches_sea(e, sea)) { near = d; platform = k; }
		if (e->type != UNIT_PATCH || way >= close) continue;
		bool access = false; // from the grid cells around it
		for (int y = e->y - 3; y < e->y + 5; y++) for (int x = e->x - 3; x < e->x + 5; x++) access |= on_map(x, y) && reached[y * g->width + x] && square_distance(x, y, 2, e->x, e->y, 3) <= 2;
		if (access) { close = way; patch = k; }
	}
	if (platform >= 0) {
		u->mine = (int16_t)platform;
		set_order(u, ORDER_HARVEST, g->unit[platform].x, g->unit[platform].y, platform);
	} else if (patch >= 0 && !building && can_pay(owner, info(type))) {
		u->build = (uint8_t)type;
		set_order(u, ORDER_BUILD, g->unit[patch].x, g->unit[patch].y, -1);
	}
}

// waiting ships leave the surroundings of a shipyard, or the next ship cannot leave it
static void clear_harbor(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	int yard = -1;
	for (int k = 0; k < g->units && yard < 0; k++) {
		const unit_t *b = &g->unit[k];
		if (b->used && b->owner == u->owner && is_shipyard(b->type) && unit_distance(u, b->x, b->y, 3) < HARBOR) yard = k;
	}
	if (yard < 0) return;
	explore(u);
	int tx = -1, ty = -1;
	for (int y = 0, best = INT32_MAX; y < g->height; y += 2) for (int x = 0; x < g->width; x += 2) {
		if (!reached[y * g->width + x] || square_distance(x, y, 2, g->unit[yard].x, g->unit[yard].y, 3) < HARBOR) continue;
		const int d = SDL_max(abs(x - u->x), abs(y - u->y));
		if (d < best) { best = d; tx = x; ty = y; }
	}
	if (tx >= 0) set_order(u, ORDER_MOVE, tx, ty, -1);
}

// ---- The plans of the units. The rules are those of WAR2.EXE: new soldiers guard the side of the base which faces the
// enemy. An attack of the script sends some waves with a number of units. Who arrives fights as long as there is an enemy
// and strolls around afterwards.

// The number of the land or sea which a tile belongs to. Trees and walls do not divide the land, ships need cells of 2x2 tiles.
static uint16_t land_id[MAP_MAX * MAP_MAX], sea_id[MAP_MAX * MAP_MAX];
static bool is_sea(const int x, const int y) { return is_water(x, y) && is_water(x + 1, y) && is_water(x, y + 1) && is_water(x + 1, y + 1); }
static bool is_land(const int x, const int y) { return on_map(x, y) && !is_water(x, y); }

static void label_map(void) {
	static uint16_t queue[MAP_MAX * MAP_MAX];
	const int w = state.game.width, h = state.game.height;
	for (int sea = 0; sea < 2; sea++) {
		uint16_t *id = sea ? sea_id : land_id, count = 0;
		const int stride = sea + 1;
		memset(id, 0, sizeof(land_id));
		for (int y = 0; y < h; y += stride) for (int x = 0; x < w; x += stride) {
			if (id[y * w + x] || !(sea ? is_sea(x, y) : is_land(x, y))) continue;
			int head = 0, tail = 0;
			id[y * w + x] = ++count;
			queue[tail++] = (uint16_t)(y * w + x);
			while (head < tail) {
				const int c = queue[head++];
				for (int d = 0; d < 8; d += 2) {
					const int u = c % w + DIR_X[d] * stride, v = c / w + DIR_Y[d] * stride;
					if (!on_map(u, v) || id[v * w + u] || !(sea ? is_sea(u, v) : is_land(u, v))) continue;
					id[v * w + u] = count;
					queue[tail++] = (uint16_t)(v * w + u);
				}
			}
		}
	}
}

static int land_at(const int x, const int y) { return on_map(x, y) ? land_id[y * state.game.width + x] : 0; }
static int sea_at(const int x, const int y) { return on_map(x, y) ? sea_id[(y & ~1) * state.game.width + (x & ~1)] : 0; }

// The map is divided into regions of 8x8 tiles. The strongest player owns a region, but workers and buildings count as weakness.
enum { REGION = 8, REGIONS = MAP_MAX / REGION, REGION_LAND = 0, REGION_SEA, REGION_MIXED };
static struct { int owner, kind, force[PLAYERS][2]; } region[REGIONS][REGIONS];

static int strength(const unit_t *u, const int sea) {
	if (is_worker(u->type) || is_tanker(u->type)) return -2;
	if (is_transport(u->type)) return -5;
	if (is_building(u->type)) return -1;
	const info_t *type = unit_info(u);
	return type->targets & (sea ? 2 : 1) ? (type->basic / 2 + type->pierce) * u->hp / SDL_max(info(UNIT_FOOTMAN)->hp, 1) : 0;
}

static void weigh_regions(void) {
	auto g = &state.game;
	memset(region, 0, sizeof(region));
	for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i];
		if (!u->used || u->hidden || u->dying || u->owner >= NEUTRAL) continue;
		for (int sea = 0; sea < 2; sea++) region[u->y / REGION][u->x / REGION].force[u->owner][sea] += strength(u, sea);
	}
	for (int v = 0; v < g->height / REGION; v++) for (int u = 0; u < g->width / REGION; u++) {
		auto a = &region[v][u];
		int wet = 0, dry = 0;
		for (int k = 0; k < REGION * REGION; k++) {
			const int x = u * REGION + k % REGION, y = v * REGION + k / REGION;
			wet += is_water(x, y); dry += is_ground(x, y);
		}
		a->kind = dry > wet ? REGION_LAND : wet > dry ? REGION_SEA : REGION_MIXED;
		a->owner = -1;
		for (int k = 0, best = -100; k < NET_PLAYERS && a->kind != REGION_MIXED; k++) {
			const int force = a->force[k][a->kind];
			if (force && force > best) { best = force; a->owner = k; }
		}
	}
}

static bool is_foe(const int owner, const unit_t *u) { const unit_t me = { .owner = (uint8_t)owner }; return are_enemies(&me, u); }

// the closest hall, soldiers need one on the same land
static int find_hall(const int owner, const unit_t *u) {
	const auto g = &state.game;
	int best = -1;
	for (int i = 0, near = INT32_MAX; i < g->units; i++) {
		const unit_t *b = &g->unit[i];
		if (!b->used || b->owner != owner || !is_hall(b->type)) continue;
		if (!is_naval(u->type) && !is_flyer(u->type) && land_at(b->x, b->y) != land_at(u->x, u->y)) continue;
		const int d = unit_distance(b, u->x, u->y, 1);
		if (d < near) { near = d; best = i; }
	}
	return best;
}

// the closest enemy which the unit can fight, soldiers stay on their land
static int find_prey(const unit_t *u) {
	const auto g = &state.game;
	int best = -1;
	for (int i = 0, near = INT32_MAX; i < g->units; i++) {
		const unit_t *e = &g->unit[i];
		if (!e->used || e->hidden || e->dying || is_inert(e->type) || is_wall(e->type) || !are_enemies(u, e) || is_unseen(e, u->owner) || !can_attack(u, e)) continue;
		if (!is_naval(u->type) && !is_flyer(u->type) && (is_naval(e->type) || is_platform(e->type) || (!is_flyer(e->type) && land_at(e->x, e->y) != land_at(u->x, u->y)))) continue;
		const int d = unit_distance(u, e->x, e->y, unit_info(e)->size);
		if (d < near) { near = d; best = i; }
	}
	return best;
}

// the closest cell of a sea
static bool find_sea(const int sea, int *x, int *y) {
	const auto g = &state.game;
	int best = 64, bx = 0, by = 0;
	for (int v = 0; v < g->height; v += 2) for (int u = 0; u < g->width; u += 2) {
		if (sea_id[v * g->width + u] != sea) continue;
		const int d = SDL_max(abs(u - *x), abs(v - *y));
		if (d < best) { best = d; bx = u; by = v; }
	}
	if (best == 64) return false;
	*x = bx; *y = by;
	return true;
}

// Give a unit a goal. Ships need water close to it, soldiers may have to wait for a transport.
static bool set_plan(const int i, const int plan, int x, int y) {
	const unit_t *u = &state.game.unit[i];
	if (is_naval(u->type) && sea_at(x, y) != sea_at(u->x, u->y) && !find_sea(sea_at(u->x, u->y), &x, &y)) return false;
	state.game.plan[i] = (plan_t){ .plan = (uint8_t)plan, .nearest = 255, .x = (int16_t)x, .y = (int16_t)y };
	return true;
}

// a soldier stands at the edge of the base in the direction of the closest enemy
static void find_post(const int i, int *px, int *py) {
	const auto g = &state.game;
	const unit_t *u = &g->unit[i];
	*px = u->x; *py = u->y;
	const int hall = find_hall(u->owner, u);
	int foe = -1, left = g->width, top = g->height, right = 0, bottom = 0;
	for (int k = 0, near = INT32_MAX; k < g->units; k++) {
		const unit_t *e = &g->unit[k];
		if (!e->used || e->dying) continue;
		if (e->owner == u->owner && is_building(e->type) && !is_platform(e->type) && !is_shore(e->type) && !is_wall(e->type)) {
			left = SDL_min(left, e->x - 5); right = SDL_max(right, e->x + 8);
			top = SDL_min(top, e->y - 5); bottom = SDL_max(bottom, e->y + 8);
		}
		if (e->hidden || !are_enemies(u, e)) continue;
		const int d = unit_distance(u, e->x, e->y, unit_info(e)->size);
		if (d < near) { near = d; foe = k; }
	}
	if (hall < 0 || foe < 0) return;
	const unit_t *h = &g->unit[hall], *e = &g->unit[foe];
	const int dx = e->x - h->x, dy = e->y - h->y, length = SDL_max(SDL_max(abs(dx), abs(dy)), 1);
	int x = h->x, y = h->y;
	for (int k = 1; k <= length && x >= left && x <= right && y >= top && y <= bottom; k++) { x = h->x + dx * k / length; y = h->y + dy * k / length; }
	for (int r = 0; r < 24; r++) for (int v = y - r; v <= y + r; v++) for (int c = x - r; c <= x + r; c++) {
		if (SDL_max(abs(c - x), abs(v - y)) != r || land_at(c, v) != land_at(u->x, u->y) || !can_stand(u->type, on_grid(u->type) ? c & ~1 : c, on_grid(u->type) ? v & ~1 : v)) continue;
		*px = c; *py = v;
		return;
	}
}

// what a unit does until it is sent to an attack
static void first_plan(const int i) {
	const unit_t *u = &state.game.unit[i];
	int x = u->x, y = u->y, plan = PLAN_GUARD;
	if (is_naval(u->type)) plan = PLAN_PATROL;
	else if (is_flyer(u->type)) plan = PLAN_WANDER;
	else if (state.game.tick > TICK_RATE) find_post(i, &x, &y); // the garrison of the map stays where it is
	set_plan(i, plan, x, y);
}

// go to a goal and fight on the way
static void advance_to(const int i, const int x, const int y) {
	unit_t *u = &state.game.unit[i];
	if (u->order == ORDER_PATROL && u->tx == x && u->ty == y) return;
	set_order(u, ORDER_PATROL, x, y, -1);
	u->from_x = (int16_t)x; u->from_y = (int16_t)y;
}

// are the enemies of this region much stronger than the own units
static bool is_outnumbered(const unit_t *u) {
	const auto a = &region[u->y / REGION][u->x / REGION];
	const int sea = is_naval(u->type);
	if (a->owner < 0 || !is_foe(u->owner, &(unit_t){ .owner = (uint8_t)a->owner })) return false;
	return a->force[u->owner][sea] * 10 < a->force[a->owner][sea] * 4;
}

// some seconds without a step towards the goal
static bool is_stuck(plan_t *p, const int distance, const int seconds) {
	if (distance < p->nearest) { p->nearest = (uint8_t)SDL_min(distance, 255); p->tries = 0; return false; }
	if (p->tries < 255) p->tries++;
	return p->tries > seconds;
}

static void stroll(const int i) {
	auto g = &state.game;
	const unit_t *u = &g->unit[i];
	plan_t *p = &g->plan[i];
	if (u->order != ORDER_STOP && (u->order != ORDER_PATROL || (unit_distance(u, u->tx, u->ty, 1) > 2 && !is_stuck(p, unit_distance(u, u->tx, u->ty, 1), 10)))) return;
	for (int k = 0; k < 8; k++) {
		const int x = clampi(u->x + sim_rand(g->width / 2) - g->width / 4, 0, g->width - 1), y = clampi(u->y + sim_rand(g->height / 2) - g->height / 4, 0, g->height - 1);
		if (!is_flyer(u->type) && (is_naval(u->type) ? sea_at(x, y) != sea_at(u->x, u->y) : land_at(x, y) != land_at(u->x, u->y) || !is_ground(x, y))) continue;
		p->nearest = 255; p->tries = 0;
		advance_to(i, x, y);
		return;
	}
}

// ships watch the way to the closest platform or patch
static void cruise(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	if (u->order != ORDER_STOP) return;
	clear_harbor(i);
	if (u->order != ORDER_STOP) return;
	int best = -1;
	for (int patch = 0; patch < 2 && best < 0; patch++) for (int k = 0, near = INT32_MAX; k < g->units; k++) {
		const unit_t *e = &g->unit[k];
		if (!e->used || e->built || (patch ? e->type != UNIT_PATCH : e->owner != u->owner || !is_platform(e->type))) continue;
		const int d = unit_distance(u, e->x, e->y, 3);
		if (d < near && sea_at(e->x, e->y) == sea_at(u->x, u->y)) { near = d; best = k; }
	}
	if (best < 0) return;
	set_order(u, ORDER_PATROL, g->unit[best].x, g->unit[best].y, -1);
	u->from_x = u->x; u->from_y = u->y;
}

static void follow_plan(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	plan_t *p = &g->plan[i];
	if (!p->plan) first_plan(i);
	const int distance = unit_distance(u, p->x, p->y, 1);
	const bool close = distance < unit_info(u)->range / 2 + 4, idle = u->order == ORDER_STOP || u->order == ORDER_MOVE || u->order == ORDER_PATROL;
	switch (p->plan) {
		case PLAN_GUARD:
			if (close) { p->tries = 0; break; }
			if (u->order != ORDER_STOP && !(u->order == ORDER_ATTACK && is_outnumbered(u))) break;
			if (++p->tries > 10) { p->x = u->x; p->y = u->y; p->tries = 0; break; } // there is no way
			set_order(u, ORDER_MOVE, p->x, p->y, -1);
			break;
		case PLAN_ATTACK: case PLAN_ESCORT:
			p->lost = !is_naval(u->type) && !is_flyer(u->type) && land_at(p->x, p->y) != land_at(u->x, u->y);
			if (p->lost) { // a transport has to take it
				if (p->boat && idle) set_order(u, ORDER_BOARD, u->x, u->y, p->boat - 1);
				break;
			}
			p->boat = 0;
			if (u->order == ORDER_ATTACK && u->target >= 0) { // trees or walls may protect the target
				const unit_t *t = &g->unit[u->target];
				const int left = unit_distance(u, t->x, t->y, unit_info(t)->size);
				if (left <= range_of(u)) p->tries = 0;
				else if (is_stuck(p, left, 30)) { p->plan = PLAN_WANDER; p->nearest = 255; halt(u); }
				break;
			}
			if (!idle) break;
			if (u->order != ORDER_PATROL && p->tries <= 20) p->nearest = 255; // back from a fight
			if (!close && !is_stuck(p, distance, 20)) { advance_to(i, p->x, p->y); break; }
			if (p->plan == PLAN_ESCORT) break;
			{
				const int prey = find_prey(u);
				p->nearest = 255; p->tries = 0;
				if (prey >= 0) set_order(u, ORDER_ATTACK, u->x, u->y, prey);
				else p->plan = PLAN_WANDER;
			}
			break;
		case PLAN_WANDER: stroll(i); break;
		case PLAN_PATROL: cruise(i); break;
	}
}

// ---- Transports take soldiers whose goal is on other land.

// the ground which can be reached on foot from the surroundings of a tile
static void flood_ground(const int x, const int y, const int radius) {
	static uint16_t queue[MAP_MAX * MAP_MAX];
	const int w = state.game.width;
	int head = 0, tail = 0;
	memset(reached, 0, sizeof(reached));
	for (int v = y - radius; v <= y + radius; v++) for (int u = x - radius; u <= x + radius; u++) {
		if (is_ground(u, v)) { reached[v * w + u] = true; queue[tail++] = (uint16_t)(v * w + u); }
	}
	while (head < tail) {
		const int c = queue[head++];
		for (int d = 0; d < 8; d++) {
			const int u = c % w + DIR_X[d], v = c / w + DIR_Y[d];
			if (!is_ground(u, v) || reached[v * w + u]) continue;
			reached[v * w + u] = true;
			queue[tail++] = (uint16_t)(v * w + u);
		}
	}
}

// A place at the coast for a transport, next to the ground which has been flooded and close to a tile.
static bool find_shore(const unit_t *boat, const int x, const int y, const int spread, int *px, int *py) {
	const auto g = &state.game;
	const int sea = sea_at(boat->x, boat->y);
	int best = INT32_MAX;
	for (int v = 0; v < g->height; v += 2) for (int u = 0; u < g->width; u += 2) {
		if (sea_id[v * g->width + u] != sea) continue;
		int ground = 0;
		for (int b = v - SHORE_REACH; b < v + 2 + SHORE_REACH; b++) for (int a = u - SHORE_REACH; a < u + 2 + SHORE_REACH; a++) ground += on_map(a, b) && reached[b * g->width + a];
		if (ground < CARGO_MAX) continue;
		const int d = SDL_max(abs(u - x), abs(v - y)) * 2 + SDL_max(abs(u - boat->x), abs(v - boat->y)) / 2 + (spread ? sim_rand(spread) : 0);
		if (d < best) { best = d; *px = u; *py = v; }
	}
	return best < INT32_MAX;
}

// some fighting ships and flyers go with a transport
static void call_escort(const int boat, const int x, const int y) {
	auto g = &state.game;
	const int owner = g->unit[boat].owner;
	for (int n = 0; n < g->computer[owner].var[AI_SHIPS]; n++) {
		int best = -1;
		for (int i = 0, near = INT32_MAX; i < g->units; i++) {
			const unit_t *u = &g->unit[i];
			const int force = u->used && !u->dying && !u->hidden && u->owner == owner ? force_of(u->type) : FORCE_NONE;
			if ((force != FORCE_SEA && force != FORCE_AIR) || g->plan[i].plan == PLAN_ESCORT || g->plan[i].plan == PLAN_ATTACK) continue;
			const int d = unit_distance(u, g->unit[boat].x, g->unit[boat].y, 2);
			if (d < near && (force == FORCE_AIR || sea_at(u->x, u->y) == sea_at(x, y))) { near = d; best = i; }
		}
		if (best < 0 || !set_plan(best, PLAN_ESCORT, x, y)) return;
	}
}

// look for a landing at the goal of the passengers
static bool set_sail(const int boat) {
	auto g = &state.game;
	unit_t *t = &g->unit[boat];
	plan_t *p = &g->plan[boat];
	for (int i = 0; i < g->units; i++) {
		if (!is_aboard(i, boat)) continue;
		const plan_t *goal = &g->plan[i];
		int x, y;
		flood_ground(goal->x, goal->y, 4);
		if (!find_shore(t, goal->x, goal->y, 12, &x, &y)) { // the goal is behind trees or walls, any place on its land will do
			for (int k = 0; k < g->width * g->height; k++) reached[k] = land_id[k] == land_at(goal->x, goal->y) && is_ground(k % g->width, k / g->width);
			if (!find_shore(t, goal->x, goal->y, 12, &x, &y)) return false;
		}
		p->x = (int16_t)x; p->y = (int16_t)y; p->tries = 0; p->nearest = 255;
		set_order(t, ORDER_MOVE, x, y, -1);
		return true;
	}
	return false;
}

// find soldiers who wait on the same land for the same trip
static bool call_passengers(const int boat) {
	auto g = &state.game;
	const unit_t *t = &g->unit[boat];
	plan_t *p = &g->plan[boat];
	int first = -1, n = 0;
	for (int i = 0; i < g->units && n < CARGO_MAX; i++) {
		const unit_t *u = &g->unit[i];
		plan_t *q = &g->plan[i];
		if (!u->used || u->dying || u->hidden || u->owner != t->owner || q->plan != PLAN_ATTACK || !q->lost || q->boat) continue;
		if (first < 0) {
			int x, y;
			flood_ground(u->x, u->y, 0);
			if (!find_shore(t, u->x, u->y, 0, &x, &y)) continue;
			p->x = (int16_t)x; p->y = (int16_t)y; p->tries = 0;
			first = i;
		} else if (!reached[u->y * g->width + u->x] || land_at(q->x, q->y) != land_at(g->plan[first].x, g->plan[first].y)) continue;
		q->boat = (int16_t)(boat + 1);
		n++;
	}
	return n;
}

static void ferry(const int i) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	plan_t *p = &g->plan[i];
	if (!p->plan) p->plan = PLAN_FERRY;
	const int aboard = cargo(i), distance = unit_distance(u, p->x, p->y, 2);
	if (p->sailing) {
		if (!aboard) { p->sailing = false; p->tries = 0; return; }
		if (distance > (u->order == ORDER_STOP ? 2 : 0)) {
			if (is_stuck(p, distance, 15) && !set_sail(i)) p->sailing = false;
			else if (u->order == ORDER_STOP) set_order(u, ORDER_MOVE, p->x, p->y, -1);
			return;
		}
		unload(i);
		for (int k = 0; k < g->units; k++) if (g->unit[k].used && g->plan[k].boat == i + 1 && !is_aboard(k, i)) { g->plan[k].boat = 0; g->plan[k].tries = 0; g->plan[k].nearest = 255; }
		if (cargo(i) && ++p->tries > 5) set_sail(i); // there is no room
		return;
	}
	int waiting = 0;
	for (int k = 0; k < g->units; k++) waiting += g->unit[k].used && !g->unit[k].dying && g->plan[k].boat == i + 1 && !is_aboard(k, i);
	if (waiting && aboard < CARGO_MAX && ++p->tries < 60) {
		if (distance && u->order == ORDER_STOP) set_order(u, ORDER_MOVE, p->x, p->y, -1);
		return;
	}
	for (int k = 0; k < g->units; k++) { // who did not make it waits for the next one
		if (!g->unit[k].used || g->plan[k].boat != i + 1 || is_aboard(k, i)) continue;
		g->plan[k].boat = 0;
		if (g->unit[k].order == ORDER_BOARD) halt(&g->unit[k]);
	}
	if (aboard) {
		p->sailing = set_sail(i);
		if (p->sailing) call_escort(i, p->x, p->y);
		else unload(i);
	} else if (!call_passengers(i) && u->order == ORDER_STOP) clear_harbor(i);
}

// ---- Attacks

// the human player with the most units
static int choose_victim(const int owner) {
	const auto g = &state.game;
	int best = -1;
	for (int i = 0, most = 0; i < NET_PLAYERS; i++) {
		if ((!is_human(i) && !state.demo.active) || !is_foe(owner, &(unit_t){ .owner = (uint8_t)i })) continue;
		int n = 0;
		for (int k = 0; k < g->units; k++) {
			const unit_t *u = &g->unit[k];
			if (u->used && !u->dying && u->owner == i && !is_wall(u->type)) n += is_building(u->type) ? 1 : UNITS_MAX;
		}
		if (n > most) { most = n; best = i; }
	}
	return best;
}

// Soldiers attack the region of the victim which is the farthest from its hall, ships the oil and flyers the hall.
static bool find_goal(const int victim, const int force, int *x, int *y) {
	const auto g = &state.game;
	int base = -1, goal = -1, far = 0;
	for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i];
		if (!u->used || u->dying || u->hidden || u->owner != victim || is_wall(u->type)) continue;
		if (base < 0 || (is_hall(u->type) && !is_hall(g->unit[base].type)) || (is_building(g->unit[base].type) && !is_hall(g->unit[base].type) && !is_building(u->type))) base = i;
	}
	if (base < 0) return false;
	const unit_t *b = &g->unit[base];
	*x = b->x; *y = b->y;
	if (force == FORCE_LAND) {
		int cx = b->x, cy = b->y;
		for (int v = 0; v < g->height / REGION; v++) for (int u = 0; u < g->width / REGION; u++) {
			if (region[v][u].owner != victim || region[v][u].kind != REGION_LAND) continue;
			const int px = u * REGION + REGION / 2, py = v * REGION + REGION / 2, d = unit_distance(b, px, py, 1);
			if (d > far) { far = d; cx = px; cy = py; }
		}
		for (int i = 0, near = INT32_MAX; i < g->units; i++) {
			const unit_t *u = &g->unit[i];
			if (!u->used || u->dying || u->hidden || u->owner != victim || is_naval(u->type) || is_flyer(u->type) || is_platform(u->type) || is_wall(u->type)) continue;
			const int d = unit_distance(u, cx, cy, 1);
			if (d < near) { near = d; goal = i; }
		}
	} else {
		int rank = 0; // platforms, shipyards and ships or halls and everything else
		for (int i = 0; i < g->units; i++) {
			const unit_t *u = &g->unit[i];
			if (!u->used || u->dying || u->hidden || u->owner != victim || is_wall(u->type)) continue;
			const int value = force == FORCE_AIR ? 1 + is_hall(u->type) : is_platform(u->type) ? 3 : is_shipyard(u->type) ? 2 : is_naval(u->type);
			const int d = unit_distance(u, b->x, b->y, 1);
			if (value > rank || (value && value == rank && d > far)) { rank = value; far = d; goal = i; }
		}
	}
	if (goal < 0) return false;
	*x = g->unit[goal].x; *y = g->unit[goal].y;
	return true;
}

// The script tells the size and the number of the waves. The last stand sends everybody.
static void send_waves(const int owner, const bool last) {
	static const struct { uint8_t attack, size, waves; } plans[] = {
		[FORCE_LAND] = { AI_ATTACK, AI_SOLDIERS, AI_SOLDIERS_ON }, [FORCE_SEA] = { AI_ATTACK_SEA, AI_SHIPS, AI_SHIPS_ON }, [FORCE_AIR] = { AI_ATTACK_AIR, AI_FLYERS, AI_FLYERS_ON },
	};
	auto g = &state.game;
	uint8_t *var = g->computer[owner].var;
	for (int force = FORCE_LAND; force <= FORCE_AIR; force++) {
		if (!var[plans[force].attack] && !last) continue;
		const int waves = last ? 1 : var[plans[force].waves], size = last ? UNITS_MAX : var[plans[force].size];
		var[plans[force].attack] = 0;
		for (int w = 0; w < waves; w++) {
			int x, y;
			const int victim = choose_victim(owner);
			if (victim < 0 || !find_goal(victim, force, &x, &y)) break;
			for (int i = 0, n = 0; i < g->units && n < size; i++) {
				const unit_t *u = &g->unit[i];
				if (!u->used || u->dying || u->hidden || u->owner != owner || force_of(u->type) != force || g->plan[i].plan == PLAN_ATTACK) continue;
				n += set_plan(i, PLAN_ATTACK, x, y);
			}
		}
	}
	int x, y;
	const int victim = last ? choose_victim(owner) : -1;
	if (victim < 0 || !find_goal(victim, FORCE_LAND, &x, &y)) return;
	for (int i = 0; i < g->units; i++) {
		unit_t *u = &g->unit[i];
		if (u->used && !u->dying && !u->hidden && u->owner == owner && is_worker(u->type) && land_at(u->x, u->y) == land_at(x, y)) set_order(u, ORDER_MOVE, x, y, -1);
	}
}

// is there a unit within some tiles of a target which is on the side of a player
static bool has_friend_near(const int owner, const unit_t *t, const int range) {
	const auto g = &state.game;
	const unit_t me = { .owner = (uint8_t)owner };
	for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i];
		if (!u->used || u->dying || u->hidden || u == t || is_inert(u->type) || u->owner == NEUTRAL || are_enemies(&me, u)) continue;
		if (unit_distance(u, t->x, t->y, unit_info(t)->size) <= range) return true;
	}
	return false;
}

// Would the computer cast this spell on this unit? The rules are those of WAR2.EXE.
static bool is_worth(const unit_t *u, const int spell, const int i) {
	const auto g = &state.game;
	const unit_t *t = &g->unit[i];
	if (!t->used || t->hidden || is_inert(t->type) || is_unseen(t, u->owner)) return false;
	if (spell == SPELL_RAISE_DEAD) return t->dying == 2 && !is_naval(t->type) && !is_building(t->type);
	if (t->dying || t->owner == NEUTRAL) return false;
	const uint32_t flags = unit_info(t)->flags;
	const bool foe = are_enemies(u, t), fights = t->order == ORDER_ATTACK, house = is_building(t->type);
	if (!foe && t->owner != u->owner && is_human(t->owner)) return false;
	switch (spell) {
		case SPELL_VISION: return foe;
		case SPELL_HEALING: return !foe && (flags & FLAG_ORGANIC) && t->hp < unit_info(t)->hp;
		case SPELL_EXORCISM: return foe && (flags & FLAG_UNDEAD);
		case SPELL_POLYMORPH: return foe && (flags & FLAG_FIGHTER) && (flags & FLAG_ORGANIC);
		case SPELL_FIREBALL: return foe && (!has_friend_near(u->owner, t, 3) || u->hp * 2 < unit_info(u)->hp);
		case SPELL_INVISIBILITY: return !foe && !house && !is_sapper(t->type) && u->order == ORDER_ATTACK && ((flags & FLAG_MAGIC) || unit_info(t)->range != 1);
		case SPELL_BLIZZARD: case SPELL_DECAY: return foe && house && !has_friend_near(u->owner, t, 3);
		case SPELL_FLAME_SHIELD:
			if (t->shield || house || is_flyer(t->type) || has_friend_near(u->owner, t, 2)) return false;
			return foe ? has_friend_near(t->owner, t, 1) : fights && unit_info(t)->range == 1;
		case SPELL_SLOW: return foe && !house && t->haste >= 0 && t->order != ORDER_STOP;
		case SPELL_BLOODLUST: return !foe && (flags & FLAG_ORGANIC) && !t->bloodlust && fights;
		case SPELL_RUNES: return foe && (flags & FLAG_WORKER);
		case SPELL_DEATH_COIL: return foe && (flags & FLAG_ORGANIC);
		case SPELL_HASTE: return !foe && !house && !t->haste && fights;
		case SPELL_UNHOLY_ARMOR: return !foe && !house && !is_sapper(t->type) && !t->armored && fights && t->hp * 2 <= unit_info(t)->hp;
		case SPELL_WHIRLWIND: return foe && !has_friend_near(u->owner, t, 4);
		default: return false;
	}
}

// A magician of the computer looks for something to do. The spells are tried in the order of the original. Without mana
// he goes back to his tower.
static bool conjure(const int i) {
	enum { NEAR, NEXT, ANYWHERE, SELF }; // the first one which is found close by, the closest one, some of ten or no target
	static const struct { uint8_t caster, spell, search, mana; } plan[] = {
		{ 10, SPELL_POLYMORPH, NEAR, 0 }, { 10, SPELL_FIREBALL, NEAR, 0 }, { 10, SPELL_INVISIBILITY, NEAR, 0 }, { 10, SPELL_BLIZZARD, NEXT, 75 },
		{ 10, SPELL_FLAME_SHIELD, NEAR, 0 }, { 10, SPELL_SLOW, NEAR, 0 },
		{ 11, SPELL_RAISE_DEAD, NEAR, 0 }, { 11, SPELL_UNHOLY_ARMOR, NEAR, 0 }, { 11, SPELL_DECAY, NEXT, 75 }, { 11, SPELL_DEATH_COIL, NEAR, 0 },
		{ 11, SPELL_WHIRLWIND, NEXT, 0 }, { 11, SPELL_HASTE, NEAR, 0 },
		{ 12, SPELL_HEALING, NEAR, 0 }, { 12, SPELL_EXORCISM, NEAR, 0 }, { 12, SPELL_VISION, ANYWHERE, MANA_MAX },
		{ 13, SPELL_BLOODLUST, NEAR, 0 }, { 13, SPELL_RUNES, ANYWHERE, 0 }, { 13, SPELL_EYE, SELF, MANA_MAX },
	};
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	if (u->order == ORDER_CAST) return true;
	if (u->invisible) return false; // a spell would end it
	if (u->pause) { u->pause--; return false; }
	for (int p = 0; p < (int)SDL_arraysize(plan); p++) {
		const int spell = plan[p].spell;
		if (plan[p].caster != caster_of(u->type) || !knows_spell(u, spell) || u->mana < SDL_max(plan[p].mana, SPELL[spell].cost)) continue;
		if (plan[p].search == SELF) return order_cast(i, spell, u->x, u->y, -1);
		int found = -1, near = 15;
		if (plan[p].search == ANYWHERE) {
			for (int k = 0; k < 10 && found < 0; k++) { const int t = sim_rand(g->units); if (is_worth(u, spell, t)) found = t; }
		} else for (int t = 0; t < g->units && (found < 0 || plan[p].search == NEXT); t++) {
			if (!g->unit[t].used) continue;
			const int d = unit_distance(u, g->unit[t].x, g->unit[t].y, unit_info(&g->unit[t])->size);
			if (d > near || !is_worth(u, spell, t)) continue;
			bool taken = false; // another one does it already
			for (int k = 0; k < g->units; k++) taken |= g->unit[k].used && g->unit[k].owner == u->owner && g->unit[k].order == ORDER_CAST && g->unit[k].spell == spell && SPELL[spell].aimed && g->unit[k].target == t;
			if (taken) continue;
			near = d - 1; found = t;
			if (plan[p].search == NEAR) break;
		}
		if (found >= 0 && order_cast(i, spell, g->unit[found].x, g->unit[found].y, found)) return true;
	}
	if ((u->type != UNIT_MAGE && u->type != UNIT_DEATH_KNIGHT) || u->mana >= 50 || u->order == ORDER_ATTACK) return false;
	for (int k = 0; k < g->units; k++) {
		const unit_t *b = &g->unit[k];
		if (!b->used || b->built || b->owner != u->owner || (b->type & ~1) != UNIT_MAGE_TOWER) continue;
		int x, y;
		if (unit_distance(u, b->x, b->y, unit_info(b)->size) > 5 && find_exit(b, u->type, &x, &y)) set_order(u, ORDER_MOVE, x, y, -1);
		return true;
	}
	return false;
}

// Is a soldier of the enemies close to a building? The original looks at the tiles from 3 before to 5 behind its corner.
static bool is_besieged(const unit_t *b) {
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *e = &state.game.unit[i];
		if (!e->used || e->dying || e->hidden || !are_enemies(b, e) || !(unit_info(e)->flags & FLAG_FIGHTER)) continue;
		if (e->x >= b->x - 3 && e->x <= b->x + 5 && e->y >= b->y - 3 && e->y <= b->y + 5) return true;
	}
	return false;
}

// Up to half of the workers of a computer repair buildings which have lost more than a quarter of their hit points. If
// it is poor, only its halls are repaired.
static void send_repair(const int owner) {
	auto g = &state.game;
	int workers = 0, busy = 0;
	for (int i = 0; i < g->units; i++) {
		unit_t *u = &g->unit[i];
		if (!u->used || u->dying || u->owner != owner || !is_worker(u->type)) continue;
		workers++; busy += u->order == ORDER_REPAIR;
		if (u->pause) u->pause--;
	}
	if (!workers || busy > (workers - 1) / 2) return;
	const bool poor = g->gold[owner] < 200 && g->lumber[owner] < 100;
	int target = -1, best = 0;
	for (int i = 0; i < g->units; i++) {
		const unit_t *b = &g->unit[i];
		if (!b->used || b->dying || b->built || b->owner != owner || !is_building(b->type) || is_platform(b->type) || (poor && !is_hall(b->type))) continue;
		const info_t *type = unit_info(b);
		if (b->hp >= type->hp * 3 / 4 || type->annoy <= best || is_besieged(b)) continue;
		best = type->annoy; target = i;
	}
	if (target < 0) return;
	const unit_t *b = &g->unit[target];
	int worker = -1, range = INT32_MAX;
	for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i];
		if (!u->used || u->dying || u->hidden || u->owner != owner || !is_worker(u->type) || u->carry || u->pause || (u->order != ORDER_STOP && u->order != ORDER_HARVEST)) continue;
		const int d = unit_distance(u, b->x, b->y, unit_info(b)->size);
		if (d < range) { range = d; worker = i; }
	}
	if (worker >= 0) set_order(&g->unit[worker], ORDER_REPAIR, b->x, b->y, target);
}

// do what the variables of the script ask for
static void follow_variables(const int owner) {
	auto g = &state.game;
	computer_t *c = &g->computer[owner];
	const int side = c->side;
	int hall = -1, houses = 0;
	for (int i = 0; i < g->units; i++) {
		unit_t *b = &g->unit[i];
		if (!b->used || b->dying || b->owner != owner || !is_building(b->type) || is_wall(b->type)) continue;
		if (is_hall(b->type)) hall = i;
		houses += !is_platform(b->type);
		b->wait = b->train || b->research || b->built ? 0 : SDL_min(b->wait + TICK_RATE, 0xffff * AI_PACE);
	}
	send_waves(owner, houses < g->houses[owner] && houses < 3);
	g->houses[owner] = (uint8_t)SDL_min(houses, 255);
	for (int i = 0; i < g->units; i++) {
		unit_t *u = &g->unit[i];
		if (!u->used || u->owner != owner || u->dying || u->hidden) continue;
		if (is_building(u->type)) {
			if (!is_rested(owner, u)) continue;
			if (is_hall(u->type) && count_units(owner, UNIT_PEASANT + side) < c->var[AI_WORKERS]) train_unit(i, UNIT_PEASANT + side);
			else if ((u->type & ~1) == UNIT_TOWER && has_needed(owner, UNIT_GUARD_TOWER) && g->gold[owner] > 2 * info(UNIT_GUARD_TOWER + side)->gold) upgrade_building(i, UNIT_GUARD_TOWER + side); // to a guard tower
			else train_wanted(owner, i);
		} else if ((unit_info(u)->flags & FLAG_MAGIC) && conjure(i)) continue;
		else if (is_worker(u->type)) { if (u->order == ORDER_STOP && hall >= 0) gather(i); }
		else if (is_tanker(u->type)) { if (u->order == ORDER_STOP) drill(owner, i); }
		else if (is_transport(u->type)) ferry(i);
		else follow_plan(i);
	}
	send_repair(owner);
	build_next(owner);
}

static void update_computer(void) {
	bool active = false;
	for (int i = 0; i < PLAYERS; i++) active |= state.game.computer[i].active;
	if (active && state.game.tick % TICK_RATE == 0) { label_map(); weigh_regions(); }
	for (int i = 0; i < PLAYERS; i++) {
		if (!state.game.computer[i].active) continue;
		run_script(i);
		if (state.game.tick % TICK_RATE == 0) follow_variables(i);
	}
}

// calculate which tiles can be seen and which have been explored
static void update_sight(void) {
	auto g = &state.game;
	if (g->cheats & CHEAT_SIGHT) { // the whole map
		memset(g->visible, 1, sizeof(g->visible));
		memset(g->explored, 1, sizeof(g->explored));
		if (state.net.active) memset(g->seen, g->people, sizeof(g->seen));
		return;
	}
	memset(g->visible, 0, sizeof(g->visible));
	for (int i = 0; i < EFFECTS_MAX; i++) { // holy vision
		const effect_t *e = &g->effect[i];
		if (!e->used || e->kind != EFFECT_SIGHT) continue;
		const int r = VISION_RADIUS, cx = pixel(e->x) / TILE, cy = pixel(e->y) / TILE;
		for (int y = SDL_max(cy - r, 0); y <= cy + r && y < g->height; y++) for (int x = SDL_max(cx - r, 0); x <= cx + r && x < g->width; x++) {
			if ((x - cx) * (x - cx) + (y - cy) * (y - cy) > (r + 1) * (r + 1)) continue;
			if (is_human(e->from.owner)) g->seen[y * g->width + x] |= (uint8_t)(1 << (e->from.owner & 7));
			if (e->from.owner == g->player) g->visible[y * g->width + x] = g->explored[y * g->width + x] = 1;
		}
	}
	if (state.net.active) { // the simulation asks what each player has explored
		for (int i = 0; i < g->units; i++) {
			const unit_t *u = &g->unit[i];
			if (!u->used || u->dying || !is_human(u->owner)) continue;
			const int size = unit_info(u)->size, r = u->built ? 1 : sight_of(u);
			const int cx = u->x + size / 2, cy = u->y + size / 2;
			for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) {
				const int x = cx + dx, y = cy + dy;
				if (on_map(x, y) && dx * dx + dy * dy <= (r + 1) * (r + 1)) g->seen[y * g->width + x] |= (uint8_t)(1 << u->owner);
			}
		}
	}
	for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i];
		if (!u->used || u->owner != g->player || u->dying) continue;
		// the sight of the original starts at one tile in the middle of the unit and is a slightly angular circle
		const int size = unit_info(u)->size, r = u->built ? 1 : sight_of(u);
		const int cx = u->x + size / 2, cy = u->y + size / 2;
		for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) {
			const int x = cx + dx, y = cy + dy;
			if (on_map(x, y) && dx * dx + dy * dy <= (r + 1) * (r + 1)) g->visible[y * g->width + x] = g->explored[y * g->width + x] = 1;
		}
	}
	if (state.net.watching) { memset(g->visible, 1, sizeof(g->visible)); memset(g->explored, 1, sizeof(g->explored)); }
	// without the fog everything which has been explored stays visible
	if (state.net.active ? !state.net.rules.fog : !state.settings.fog) for (int i = 0; i < g->width * g->height; i++) g->visible[i] |= g->explored[i];
}


//==[[ Mission Goals ]]=================================================================================================

// The original has a table with one of these goals for every mission.
enum { GOAL_TOWN, GOAL_OIL, GOAL_REFINERIES, GOAL_UPRISING, GOAL_TRAITORS, GOAL_LIBERATE, GOAL_FLEET, GOAL_LOTHAR, GOAL_PORTAL, GOAL_RUNESTONE, GOAL_ISLAND,
	GOAL_DESTROY, GOAL_CIRCLE, GOAL_HERO };
static const uint8_t MISSION_GOALS[] = { // humans and orcs in turns
	GOAL_TOWN, GOAL_TOWN, GOAL_CIRCLE, GOAL_HERO, GOAL_OIL, GOAL_OIL, GOAL_DESTROY, GOAL_DESTROY, GOAL_DESTROY, GOAL_DESTROY,
	GOAL_DESTROY, GOAL_HERO, GOAL_REFINERIES, GOAL_DESTROY, GOAL_UPRISING, GOAL_RUNESTONE, GOAL_HERO, GOAL_ISLAND, GOAL_TRAITORS, GOAL_DESTROY,
	GOAL_LIBERATE, GOAL_DESTROY, GOAL_FLEET, GOAL_DESTROY, GOAL_LOTHAR, GOAL_DESTROY, GOAL_PORTAL, GOAL_DESTROY };
enum { REBELS = 4 }; // this player owns the peasants of the uprising and the traitors

static bool is_hero(const int type) { return type >= 49 && type <= 53; }

// what has to be known about the goal before the units of a mission are placed
static void prepare_goal(const int mission) {
	auto g = &state.game;
	g->goal = mission >= 0 && mission < (int)SDL_arraysize(MISSION_GOALS) ? MISSION_GOALS[mission] : GOAL_DESTROY;
	g->needed = g->goal == GOAL_TRAITORS ? 4 : g->goal == GOAL_CIRCLE || g->goal == GOAL_HERO;
	if (g->goal == GOAL_UPRISING) { g->rebel[REBELS] = true; g->rescue[REBELS] = g->ally[REBELS] = false; }
	if (g->goal == GOAL_LOTHAR) for (int i = 0; i < 16; i++) if (g->ally[i]) g->rescue[i] = false; // nobody can save him
}

static void take_over(unit_t *u) {
	auto g = &state.game;
	u->owner = (uint8_t)g->player;
	g->freed++;
}

// units which wait for help join the player when one of the own units is next to them, a town hall brings all the others along
static void rescue_units(void) {
	auto g = &state.game;
	for (int i = 0; i < g->units; i++) {
		unit_t *r = &g->unit[i];
		if (!r->used || r->dying || !g->rescue[r->owner & 15]) continue;
		for (int k = 0; k < g->units; k++) {
			const unit_t *u = &g->unit[k];
			if (!u->used || u->dying || u->hidden || u->owner != g->player || is_building(u->type)) continue;
			if (unit_distance(u, r->x, r->y, unit_info(r)->size) > reach(r)) continue;
			const int owner = r->owner;
			play_sound(SFX_CAPTURE + g->race);
			take_over(r);
			for (int n = 0; is_hall(r->type) && n < g->units; n++) if (g->unit[n].used && !g->unit[n].dying && g->unit[n].owner == owner) take_over(&g->unit[n]);
			break;
		}
	}
}

// count the units which reach the circle of power, each one only once
static void watch_circle(void) {
	auto g = &state.game;
	for (int c = 0; c < g->units; c++) {
		if (!g->unit[c].used || g->unit[c].type != UNIT_CIRCLE) continue;
		for (int i = 0; i < g->units; i++) {
			unit_t *u = &g->unit[i];
			if (!u->used || u->dying || u->hidden || !u->escort || u->owner != g->player) continue;
			if (unit_distance(u, g->unit[c].x, g->unit[c].y, unit_info(&g->unit[c])->size)) continue;
			u->escort = false;
			g->arrived++; g->heroes += is_hero(u->type);
			play_sound(SFX_RESCUE + g->race);
		}
	}
}

// has a building been placed on the same piece of land as the circle of power, the map has a number for each one
static bool on_island(const unit_t *b) {
	auto g = &state.game;
	const blob_t regions = pud_chunk(res(ARC_MAIN, ids->map + state.mission * 2 + g->race), "REGM");
	int circle = -1;
	for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type == UNIT_CIRCLE) circle = g->unit[i].y * g->width + g->unit[i].x;
	if (circle < 0 || regions.size < (size_t)(g->width * g->height) * 2) return false;
	const uint32_t land = rd16(regions, (size_t)circle * 2);
	const int size = unit_info(b)->size;
	for (int y = b->y; y < b->y + size; y++) for (int x = b->x; x < b->x + size; x++) if (rd16(regions, (size_t)(y * g->width + x) * 2) == land) return true;
	return false;
}

static int pair(const int *count, const int type) { return count[type] + count[type + 1]; } // of both races

// 1 for a victory, -1 for a defeat and 0 as long as the mission goes on
static int judge_mission(void) {
	auto g = &state.game;
	static int count[16][128]; // finished units and buildings
	int moving[16] = {}, harmless[16] = {}, buildings[16] = {}, wanted = 0, heroes = 0;
	bool busy = false, port = false, fortress = false;
	memset(count, 0, sizeof(count));
	for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i];
		if (!u->used || u->dying) continue;
		const int o = u->owner & 15, t = u->type & 127;
		if (is_building(t)) buildings[o]++; else moving[o]++;
		harmless[o] += is_tanker(t) || is_transport(t) || t == 40 || t == 41;
		if (u->escort) { wanted++; heroes += is_hero(t); }
		if (o == g->player && (u->built || u->train || u->research)) busy = true;
		if (u->built) continue;
		count[o][t]++;
		if (g->goal == GOAL_ISLAND && o == g->player) {
			if (is_shipyard(t) && on_island(u)) port = true;
			if ((t == 90 || t == 91) && on_island(u)) fortress = true;
		}
	}
	const int me = g->player;
	const int *own = count[me];
	const int trainers = pair(own, 60) + pair(own, UNIT_SHIPYARD) + pair(own, 74) + pair(own, 88) + pair(own, 90);
	if (!moving[me] && !busy && (!trainers || g->gold[me] < 400)) return g->army ? -1 : 0; // nobody is left and nobody can come
	bool destroyed = moving[me] > 0;
	int others[128] = {}, stones = 0; // what the other players have
	for (int p = 0; p < NET_PLAYERS; p++) {
		stones += count[p][UNIT_RUNESTONE];
		if (p == me) continue;
		if (buildings[p] || moving[p] > harmless[p]) destroyed = false;
		for (int t = 0; t < 128; t++) others[t] += count[p][t];
	}
	switch (g->goal) {
		case GOAL_TOWN: return pair(own, 58) >= 4 && pair(own, 60) && (pair(own, 76) || ids->full);
		case GOAL_OIL: return pair(own, UNIT_PLATFORM) >= 4;
		case GOAL_REFINERIES: return !pair(others, UNIT_REFINERY);
		case GOAL_UPRISING: return destroyed && pair(own, 90);
		case GOAL_LIBERATE: if (g->freed) g->goal = GOAL_DESTROY; return 0;
		case GOAL_FLEET: return !pair(others, UNIT_TRANSPORT) && !pair(others, UNIT_PLATFORM) && !pair(others, UNIT_SHIPYARD);
		case GOAL_PORTAL: return !count[NEUTRAL][UNIT_PORTAL];
		case GOAL_RUNESTONE: return !stones ? -1 : own[UNIT_RUNESTONE] && !pair(others, 90);
		case GOAL_ISLAND: return port && fortress;
		case GOAL_CIRCLE: case GOAL_HERO: case GOAL_TRAITORS: {
			const bool hero = g->goal == GOAL_HERO;
			if (g->arrived >= g->needed && (!hero || g->heroes)) return 1;
			return g->arrived + wanted < g->needed || (hero && !g->heroes && !heroes) ? -1 : 0;
		}
		default: return destroyed;
	}
}

static void open_stats(bool won);

// one bit for each player of a match who still has units
static int find_alive(void) {
	const auto g = &state.game;
	int alive = 0;
	for (int i = 0; i < g->units; i++) if (g->unit[i].used && !g->unit[i].dying && g->unit[i].owner < NET_PLAYERS) alive |= 1 << g->unit[i].owner;
	return alive;
}

// The winners of a match: the last player, or all who are left if they are human, allied with each other and want to share it
static int find_winners(const int alive) {
	const auto g = &state.game;
	if (!(alive & (alive - 1))) return alive;
	for (int k = 0; k < NET_PLAYERS; k++) {
		if ((alive >> k & 1) && (!((g->people & g->shared) >> k & 1) || ((g->allied[k] | 1 << k) & alive) != alive)) return 0;
	}
	return alive;
}

static void judge_match(void) {
	auto g = &state.game;
	const int alive = find_alive(), bit = 1 << g->player;
	for (int k = 0; k < NET_PLAYERS; k++) {
		if (!((g->people & ~g->gone & ~g->fallen & ~alive) >> k & 1)) continue;
		g->fallen |= (uint8_t)(1 << k);
		if (k != g->player) tell_player(k, 60, "Player %s has been eliminated.");
	}
	if (state.net.watching && !state.net.peers) { open_stats(false); return; }
	if (g->over || (g->cheats & CHEAT_NEVER)) return;
	if (!(alive & bit)) g->dialog = DIALOG_DEFEAT;
	else if ((find_winners(alive) & bit) && (g->roster & (g->roster - 1))) g->dialog = DIALOG_VICTORY; // a match with a single player never ends
	g->over = g->dialog == DIALOG_DEFEAT || g->dialog == DIALOG_VICTORY;
}

static void check_goal(void) {
	auto g = &state.game;
	if (state.net.active) { judge_match(); return; }
	rescue_units();
	watch_circle();
	if (g->cheats & CHEAT_NEVER) return; // neither victory nor defeat
	const int result = judge_mission();
	if (result) g->dialog = result > 0 ? DIALOG_VICTORY : DIALOG_DEFEAT;
}


//==[[ Setting Routines ]]==============================================================================================

static const settings_t SETTINGS_DEFAULT = { .music = 8, .sound = 8, .speed = 6, .mouse_scroll = 10, .key_scroll = 10,
	.speech = 1, .feedback = 1, .building = 1, .war1_mouse = 0, .fog = 1, .terrain = 1, .tips = 1, .tip = 0 };

// the middle of the volume sliders is a bit quieter than the files are
static void apply_settings(void) {
	const float music = (float)state.settings.music / 8, sound = (float)state.settings.sound / 8;
	if (state.audio.music_stream) SDL_SetAudioStreamGain(state.audio.music_stream, music);
	if (state.audio.stream) SDL_SetAudioStreamGain(state.audio.stream, sound);
	for (int i = 0; i < VOICES; i++) if (state.audio.voices[i]) SDL_SetAudioStreamGain(state.audio.voices[i], sound);
	if (state.game.width) update_sight(); // the fog of war may have been switched
}

static void load_settings(void) {
	state.settings = SETTINGS_DEFAULT;
	if (!state.core.pref[0]) return;
	char path[1100];
	SDL_snprintf(path, sizeof(path), "%ssettings.dat", state.core.pref);
	size_t size;
	uint8_t *data = SDL_LoadFile(path, &size);
	if (data && size >= offsetof(settings_t, intro) && size <= sizeof(settings_t)) { // older files are shorter
		memcpy(&state.settings, data, size);
		for (uint8_t *v = &state.settings.music; v <= &state.settings.key_scroll; v++) *v = SDL_min(*v, SLIDER_MAX);
		if (state.settings.tip > 55) state.settings.tip = 0;
	}
	SDL_free(data);
}

static void save_settings(void) {
	apply_settings();
	if (!state.core.pref[0]) return;
	char path[1100];
	SDL_snprintf(path, sizeof(path), "%ssettings.dat", state.core.pref);
	SDL_SaveFile(path, &state.settings, sizeof(state.settings)); // a failure only loses the preferences
}


//==[[ Screen Routines ]]===============================================================================================

// silence the voice, which also plays the sound of an act and the narrator
static void hush(void) {
	if (state.audio.voices[0]) SDL_ClearAudioStream(state.audio.voices[0]);
}

static void set_screen(const int screen) {
	if ((state.ui.screen == SCREEN_BRIEFING || state.ui.screen == SCREEN_ENDING) && state.ui.screen != screen) hush(); // the narrator stops
	state.ui.screen = screen;
	if (state.video.window) { // text is only typed into the name and the address
		if (screen == SCREEN_NAME || screen == SCREEN_ADDRESS) SDL_StartTextInput(state.video.window);
		else SDL_StopTextInput(state.video.window);
	}
	state.ui.count = state.ui.controls = 0;
	state.ui.pressed = state.ui.held = -1;
	state.ui.ticks = 0;
	state.ui.fade = 0;
}

static void add_button(const int x, const int y, const int w, const int h, const char *text, const int action, const bool enabled) {
	if (state.ui.count >= BUTTONS_MAX || !*text) return;
	state.ui.button[state.ui.count++] = (button_t){ .x = x, .y = y, .w = w, .h = h, .text = text + 1, .key = SDL_tolower((uint8_t)text[0]), .action = action, .enabled = enabled };
}

static bool is_shareware(void) {
	return state.data[ARC_REZ].count > REZ_LAYOUT_SHAREWARE && state.data[ARC_STR].count > STR_SHAREWARE && res(ARC_REZ, REZ_LAYOUT_SHAREWARE).data;
}

// add a button with the position of a layout, the first record of it is the screen itself
static void add_layout_button(const int layout, const int record, const char *text, const int action, const bool enabled) {
	const blob_t b = res(ARC_REZ, layout);
	const size_t p = (size_t)record * 72;
	add_button(rds16(b, p + 4), rds16(b, p + 6), rds16(b, p + 12), rds16(b, p + 14), text, action, enabled);
}

static void open_menu(const int screen) {
	set_screen(screen);
	if (screen == SCREEN_SINGLE && ids->full) { // the full version has own scenarios too
		add_layout_button(ids->layout_main, 1, phrase(PHRASE_NEW_CAMPAIGN), ACT_CAMPAIGN, true);
		add_layout_button(ids->layout_main, 2, phrase(PHRASE_LOAD), ACT_LOAD, true);
		add_layout_button(ids->layout_main, 3, phrase(PHRASE_CUSTOM), ACT_CUSTOM, true);
		add_layout_button(ids->layout_main, 4, game_text(STR_CAMPAIGN, 3), ACT_BACK, true);
		return;
	}
	if (screen == SCREEN_SINGLE) {
		add_layout_button(ids->layout_campaign, 1, phrase(PHRASE_NEW_CAMPAIGN), ACT_CAMPAIGN, true);
		add_layout_button(ids->layout_campaign, 2, phrase(PHRASE_LOAD), ACT_NONE, true);
		add_layout_button(ids->layout_campaign, 3, game_text(STR_CAMPAIGN, 3), ACT_BACK, true);
		return;
	}
	if (screen == SCREEN_CAMPAIGN) { // the full version starts with the orcs
		const int first = ids->full;
		add_layout_button(ids->layout_campaign, 1, game_text(STR_CAMPAIGN, first ? 1 : 2), first ? ACT_ORC : ACT_HUMAN, true);
		add_layout_button(ids->layout_campaign, 2, game_text(STR_CAMPAIGN, first ? 2 : 1), first ? ACT_HUMAN : ACT_ORC, true);
		add_layout_button(ids->layout_campaign, 3, game_text(STR_CAMPAIGN, 3), ACT_BACK, true);
		return;
	}
	// the shareware version has two more buttons
	const bool shareware = is_shareware();
	const int layout = shareware ? REZ_LAYOUT_SHAREWARE : ids->layout_main, table = shareware ? STR_SHAREWARE : STR_MAIN, first = shareware ? 3 : 1;
	for (int i = 1; i < first; i++) add_layout_button(layout, i, game_text(table, i), ACT_NONE, true);
	add_layout_button(layout, first, game_text(table, first), ACT_SINGLE, true);
	add_layout_button(layout, first + 1, game_text(table, first + 1), ids->full ? ACT_MULTIPLAYER : ACT_NONE, true);
	add_layout_button(layout, first + 2, game_text(table, first + 2), ACT_REPLAY, true);
	add_layout_button(layout, first + 3, game_text(table, first + 3), ids->full ? ACT_CREDITS : ACT_NONE, true);
	add_layout_button(layout, first + 4, game_text(table, first + 4), ACT_EXIT, true);
}

static void open_title(void) { set_screen(SCREEN_TITLE); }

static void start_demo(void);

static void end_demo(void) {
	stop_video();
	state.demo.active = false;
	state.demo.idle = 0;
	open_menu(SCREEN_MENU);
}

// The entry of a video in MUDDAT.CUD. Some are stored twice, the second one has more data for faster drives and looks better.
static blob_t video_file(const int video) {
	static const uint8_t ENTRY[VIDEO_COUNT] = { [VIDEO_INTRO] = 6, [VIDEO_ACT] = 11, 0, 14, 12, 10, 2, [VIDEO_ENDING] = 4, 9 };
	const int archive = video == VIDEO_LOGO ? ARC_MAIN : ARC_MUD, id = video == VIDEO_LOGO ? ids->logo : ENTRY[video];
	return id < state.data[archive].count ? res(archive, id) : (blob_t){};
}

static void open_briefing(int race);
static void open_last_words(void);
static void play_video(int video);

// what follows a video, also if it has been skipped or is missing
static void end_video(const int video) {
	stop_video();
	if (state.demo.active) start_demo();
	else if (video >= VIDEO_ENDING) open_last_words();
	else if (video >= VIDEO_ACT) open_briefing(state.game.race);
	else if (state.ui.replay) open_menu(SCREEN_MENU);
	else if (video == VIDEO_LOGO && !state.settings.intro) play_video(VIDEO_INTRO);
	else open_title();
}

static void play_video(const int video) {
	if (!open_smk(video_file(video))) { end_video(video); return; }
	set_screen(SCREEN_VIDEO);
	state.ui.video = video;
	if (video == VIDEO_INTRO && !state.settings.intro) { state.settings.intro = 1; save_settings(); }
}

// the button of the main menu
static void replay_intro(void) {
	state.ui.replay = true;
	play_video(video_file(VIDEO_INTRO).size ? VIDEO_INTRO : VIDEO_LOGO);
}

// decode all frames of the video which are due
static void update_smk(void) {
	if (state.ui.screen != SCREEN_VIDEO || state.core.paused) return;
	const uint64_t now = SDL_GetTicksNS();
	while (now >= state.smk.next) {
		if (!next_frame()) { end_video(state.ui.video); return; }
		state.smk.next += state.smk.frame_time;
	}
}

// terrain, resources and unit data of a map
static void load_terrain(const blob_t f, const int id) {
	const blob_t dim = pud_chunk(f, "DIM "), tiles = pud_chunk(f, "MTXM");
	auto g = &state.game;
	memset(g, 0, sizeof(*g));
	state.sound.help = 0; // it belongs to the ticks of the last game
	memset(g->allowed, 0xff, sizeof(g->allowed));
	memset(g->upgrades_allowed, 0xff, sizeof(g->upgrades_allowed));
	memset(g->spells_allowed, 0xff, sizeof(g->spells_allowed));
	for (int i = 0; i < PLAYERS; i++) g->spells[i] = SPELLS_KNOWN;
	g->width = (int)rd16(dim, 0); g->height = (int)rd16(dim, 2);
	if (g->width < 1 || g->height < 1 || g->width > MAP_MAX || g->height > MAP_MAX || tiles.size < (size_t)(g->width * g->height) * 2) fail("The map %d is damaged", id);
	for (int i = 0; i < g->width * g->height; i++) g->map[i] = (uint16_t)rd16(tiles, (size_t)i * 2);

	// the tileset of the map, the shareware version has only the winter one
	static const int tilesets[] = { 2, 18, 10, 2 };
	const int era = (state.net.active || state.net.custom) && state.net.rules.era ? state.net.rules.era - 1 : (int)rd16(pud_chunk(f, "ERA "), 0);
	g->tiles = era < 4 ? tilesets[era] : 18;
	g->era = era < 3 ? era : 0;
	if (!res(ARC_MAIN, g->tiles).data) g->tiles = 18;
	for (int i = 0; i < g->width * g->height; i++) g->look[i] = (uint16_t)tile_mega(g->map[i]);
	g->forest = first_mega(0x70, 0x700); g->rocks = first_mega(0x80, 0x400);

	const blob_t gold = pud_chunk(f, "SGLD"), lumber = pud_chunk(f, "SLBR"), oil = pud_chunk(f, "SOIL");
	for (int i = 0; i < PLAYERS; i++) {
		g->gold[i] = (int)rd16(gold, (size_t)i * 2); g->lumber[i] = (int)rd16(lumber, (size_t)i * 2); g->oil[i] = (int)rd16(oil, (size_t)i * 2);
	}
}

// What the missions of the campaign allow to build and train, one bit for each kind as in the ALOW section of a map.
// The maps of the campaign do not have it, the values are those of a table in WAR2.EXE of the full version.
static const uint32_t CAMPAIGN_ALLOWED[28] = {
	0x04030003, 0x04030003, 0x04070013, 0x04070013, 0x440700d3, 0x440700d3, 0x466701d3, 0x466701d3,
	0x6ee709d7, 0x6ee709d7, 0x6eef09df, 0x00000000, 0x6eef0bdf, 0x6eef09df, 0x7fef2bdf, 0x6eef0bdf,
	0x00000000, 0x7fef2bdf, 0x7fef2bdf, 0x7fef6bdf, 0x7fff6bff, 0x7fff6bff, 0x7fff6fff, 0x7fff6fff,
	0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff,
};

// the same for the upgrades
static const uint32_t CAMPAIGN_UPGRADES[28] = {
	0x00000, 0x00000, 0x00001, 0x00001, 0x00003, 0x00003, 0x00143, 0x00143, 0x01157, 0x01157, 0xf317f, 0x00000, 0xf33ff, 0xf317f,
	0xf33ff, 0xf33ff, 0x00000, 0xf33ff, 0xf33ff, 0xf33ff, 0xf33ff, 0xf33ff, 0xf33ff, 0xf33ff, 0xf33ff, 0xf33ff, 0xf33ff, 0xf33ff,
};
static const uint32_t CAMPAIGN_SPELLS[28] = { // with the paladins and ogre-mages
	[14] = 0x100003, [16] = 0x100003, [17] = 0x100c00, [18] = 0x10000b, [19] = 0x140c00, [20] = 0x10005b, [21] = 0x152c00,
	[22] = 0x1000db, [23] = 0x15ac00, [24] = 0x1003db, [25] = 0x1fac00, [26] = 0x1003db, [27] = 0x1fac00,
};

// load a map of the campaign, the race selects the human player and the look of the screen
// the start position of a player, the last one counts
static void find_start(const blob_t units, const int owner, int *x, int *y) {
	for (size_t p = 0; p + 8 <= units.size; p += 8) {
		const int type = (int)rd8(units, p + 4);
		if ((type != UNIT_START && type != UNIT_START + 1) || (int)rd8(units, p + 5) != owner) continue;
		*x = (int)rd16(units, p); *y = (int)rd16(units, p + 2);
	}
}

static void look_at(const int x, const int y) { move_camera(x * TILE + TILE / 2 - VIEW_W / 2, y * TILE + TILE / 2 - VIEW_H / 2); }

static void start_map(const int id, const int race) {
	const blob_t f = res(ARC_MAIN, id);
	const blob_t units = pud_chunk(f, "UNIT"), owners = pud_chunk(f, "OWNR");
	const blob_t types = pud_chunk(f, "AIPL"), sides = pud_chunk(f, "SIDE");
	auto g = &state.game;
	load_terrain(f, id);
	g->seed = SDL_GetTicksNS();
	const int mission = id - ids->map;
	for (int i = PLAYERS - 1; i >= 0; i--) if (rd8(owners, (size_t)i) == 5) g->player = i;
	for (int i = 0; i < PLAYERS && i < 16; i++) {
		g->ally[i] = rd8(owners, (size_t)i) == 7;
		g->rescue[i] = g->ally[i] || rd8(owners, (size_t)i) == 6;
	}
	prepare_goal(mission);
	if (mission >= 0 && mission < (int)SDL_arraysize(CAMPAIGN_ALLOWED)) {
		g->allowed[g->player] = CAMPAIGN_ALLOWED[mission];
		g->upgrades_allowed[g->player] = CAMPAIGN_UPGRADES[mission];
		g->spells_allowed[g->player] = CAMPAIGN_SPELLS[mission];
	}
	g->race = race;
	g->score = state.score;
	g->roster = 1 << g->player;
	load_unit_data(pud_chunk(f, "UDTA"));
	load_upgrade_data(pud_chunk(f, "UGRD"));
	for (int i = 0; i < PLAYERS; i++) {
		g->nation[i] = i == g->player ? (uint8_t)race : rd8(sides, (size_t)i) & 1;
		if (i < NET_PLAYERS && rd8(owners, (size_t)i) == 4) g->roster |= 1 << i;
	}
	for (int i = 0; i < PLAYERS; i++) if (rd8(owners, (size_t)i) == 4) load_computer(i, (int)rd8(types, (size_t)i), (int)rd8(sides, (size_t)i) & 1);

	for (size_t p = 0; p + 8 <= units.size; p += 8) {
		const int x = (int)rd16(units, p), y = (int)rd16(units, p + 2), owner = (int)rd8(units, p + 5) & 15;
		int type = (int)rd8(units, p + 4);
		if (!on_map(x, y)) continue;
		if (type == UNIT_PEASANT && owner == REBELS && (g->goal == GOAL_UPRISING || g->goal == GOAL_TRAITORS)) type = 16; // they have weapons
		const int i = add_unit(type, owner, x, y);
		if (i >= 0 && (type == UNIT_MINE || type == UNIT_PATCH || is_platform(type))) g->unit[i].value = (int)rd16(units, p + 6) * 2500;
		if (i >= 0) g->unit[i].escort = g->rescue[owner];
	}
	// the view starts at the start position of the map, without one at the hall or else at the first unit
	int first = -1, x = -1, y = -1;
	for (int i = 0; i < g->units; i++) {
		if (!g->unit[i].used || g->unit[i].owner != g->player) continue;
		g->army = true;
		if (first < 0 || (is_hall(g->unit[i].type) && !is_hall(g->unit[first].type))) first = i;
	}
	if (first >= 0) { x = g->unit[first].x; y = g->unit[first].y; }
	find_start(units, g->player, &x, &y);
	if (x >= 0) look_at(x, y);
	reset_marks();
	update_sight();
}

// The four maps of the demo and the intro take turns until somebody presses a key or a button
static void start_demo(void) {
	if (!ids->full || !pud_chunk(res(ARC_MAIN, DEMO_MAP), "DIM ").size) { end_demo(); return; }
	const int step = state.demo.next++ % (2 * DEMO_MAPS);
	state.demo.active = true;
	state.demo.idle = 0;
	if (step & 1) { play_video(VIDEO_INTRO); return; }
	const blob_t f = res(ARC_MAIN, DEMO_MAP + step / 2), units = pud_chunk(f, "UNIT");
	start_map(DEMO_MAP + step / 2, 0);
	auto g = &state.game;
	int side = -1; // the first computer gives the frame of the screen and the place on the map
	for (int i = 0; i < NET_PLAYERS && side < 0; i++) if (g->computer[i].active) side = i;
	if (side >= 0) g->race = g->nation[side];
	int x = -1, y = -1;
	find_start(units, side, &x, &y);
	if (x >= 0) look_at(x, y);
	g->cheats = CHEAT_SIGHT;
	update_sight();
	set_screen(SCREEN_GAME);
}

static void read_aloud(int from, int to);

// The narrator reads the briefing. SNDDAT.WAR has the recordings of the human missions followed by those of the orcs,
// long texts are split into two of them. They are assigned by their length, the first one has been compared with a
// video and samples of both campaigns have been checked by ear.
static void narrate(const int briefing) {
	static const uint8_t first[] = { 4, 6, 8, 10, 12, 14, 15, 17, 19, 20, 21, 23, 24, 26, // humans
		27, 28, 29, 31, 32, 33, 34, 36, 37, 38, 39, 41, 43, 45, 46 }; // orcs
	const int k = (briefing & 1) * 14 + briefing / 2;
	if (briefing >= 0 && briefing < 28) read_aloud(first[k], first[k + 1]);
}

static void read_aloud(const int from, const int to) {
	SDL_AudioStream *stream = state.audio.voices[0];
	if (!stream || state.sound.mute || to > state.data[ARC_SPEECH].count) return;
	for (int id = from; id < to; id++) {
		const blob_t b = res(ARC_SPEECH, id);
		SDL_AudioSpec spec;
		uint8_t *data;
		uint32_t length;
		if (b.size < 44 || memcmp(b.data, "RIFF", 4) || !SDL_LoadWAV_IO(SDL_IOFromConstMem(b.data, b.size), true, &spec, &data, &length)) return;
		if (id == from) SDL_SetAudioStreamFormat(stream, &spec, nullptr); // all parts have the same format
		SDL_PutAudioStreamData(stream, data, (int)length);
		SDL_free(data);
	}
	SDL_FlushAudioStream(stream);
}

static void open_briefing(const int race) {
	state.game.race = race;
	hush(); // the sound of an act ends here
	set_screen(SCREEN_BRIEFING);
	narrate(state.mission * 2 + race);
	add_button(456, 448, 106, 28, phrase(PHRASE_CONTINUE), ACT_PLAY, true);
}

// the maps of both races follow each other in the order of the campaign
static int mission_map(const int race) { return ids->map + state.mission * 2 + race; }

static void open_dialog(int dialog);

static void play_mission(const int race) {
	start_map(mission_map(race), race);
	set_screen(SCREEN_GAME);
	if (ids->full && state.settings.tips) open_dialog(DIALOG_TIPS);
}

// the campaigns have four acts, the first screen of each one shows a map
static int act_of(const int mission) { return mission < 4 ? 0 : mission < 7 ? 1 : mission < 11 ? 2 : 3; }

// the second, third and fourth act start with a video
static void end_act(void) {
	const int race = state.game.race, act = act_of(state.mission), video = VIDEO_ACT + (act - 1) * 2 + race;
	hush();
	if (!act || state.ui.last_video == video + 1) { open_briefing(race); return; }
	state.ui.last_video = video + 1;
	play_video(video);
}

static void open_mission(const int race) {
	state.game.race = race;
	if (!state.mission) state.score = 0;
	if (state.secrets & SECRET_SKIP) { hush(); play_mission(race); return; }
	if (ids->full && (!state.mission || act_of(state.mission) != act_of(state.mission - 1))) {
		const int act = act_of(state.mission) * 2 + race + 1;
		if (state.ui.last_act == act) { end_act(); return; } // after a defeat
		state.ui.last_act = act;
		set_screen(SCREEN_ACT);
		play_wave(0, ARC_MAIN, SFX_ACT + race);
	} else open_briefing(race);
}

static void draw_act(void) {
	const int race = state.game.race, act = act_of(state.mission), t = state.ui.ticks;
	const int image = REZ_ACT + act * 2 + race;
	set_palette(res(ARC_REZ, REZ_ACT_PAL + race));
	// the title is white on black at first, then the map appears and the title gets dark
	const int light = t < ACT_FADE_IN ? t * 256 / ACT_FADE_IN : t < ACT_FADE_OUT ? 256 : SDL_max(0, (ACT_END - t) * 256 / (ACT_END - ACT_FADE_OUT));
	const int dark = SDL_min(t, ACT_FADE_IN) * 256 / ACT_FADE_IN, text = t < ACT_FADE_OUT ? 256 : light;
	const blob_t b = res(ARC_REZ, image);
	bool used[256] = {};
	for (size_t i = 4; i < b.size; i++) used[b.data[i]] = true;
	for (int i = 255, n = 0; i > 0 && n < 2; i--) if (!used[i]) state.act_colors[n++] = i;
	for (int i = 0; i < 256; i++) {
		uint32_t c = 0;
		for (int k = 24; k >= 8; k -= 8) c |= (((state.video.palette[i] >> k) & 255) * (uint32_t)light / 256) << k;
		state.video.palette[i] = c | 255;
	}
	static const int white[3] = { 252, 252, 252 }, blue[3] = { 40, 20, 92 };
	uint32_t color = 0;
	for (int k = 0; k < 3; k++) color = color << 8 | (uint32_t)((white[k] + (blue[k] - white[k]) * dark / 256) * text / 256);
	state.video.palette[state.act_colors[0]] = color << 8 | 255;
	state.video.palette[state.act_colors[1]] = 255;
	draw_image(ARC_REZ, image, 0, 0);

	// "Erster Akt" and the name below it, which has one or two lines
	const char *number = game_text(STR_ACTS, race * 8 + act * 2), *name = game_text(STR_ACTS, race * 8 + act * 2 + 1);
	const int large = ids->font - 2, medium = ids->font - 1;
	draw_text(medium, 320 - text_width(medium, number) / 2, 160, number, TEXT_ACT);
	char lines[2][64] = {};
	const char *next = SDL_strchr(name, '\n');
	SDL_strlcpy(lines[0], name, next ? SDL_min((size_t)(next - name) + 1, sizeof(lines[0])) : sizeof(lines[0]));
	if (next) SDL_strlcpy(lines[1], next + 1, sizeof(lines[1]));
	const int x = 320 - SDL_max(text_width(large, lines[0]), text_width(large, lines[1])) / 2;
	for (int i = 0; i < 2; i++) draw_text(large, x, 219 + i * 56, lines[i], TEXT_ACT);
}

static void open_dialog(int dialog);
static void ask(int question);

static void open_saves(bool save);
static void open_multiplayer(void);
static void open_custom(void);
static void start_custom(void);
static void net_close(void);

static void close_stats(void);
static void open_ending(void);
static void net_begin_match(void);
static void ask_lobby(void);
static bool can_save_game(void);
static void skip_ending(void);
static void open_credits(void);

// the last entry of the list of hotkeys is empty
static int key_pages(void) { return ((int)rd16(res(ARC_STR, STR_KEYS), 0) - 1 + KEY_LINES - 1) / KEY_LINES; }

static void issue(action_t a);

// do other players still need the match which runs on this computer
static bool is_needed(void) {
	const auto n = &state.net;
	return n->active && n->host && n->started && n->peers && !n->watching && !find_winners(find_alive());
}

static void menu_action(const int action) {
	const bool pair = count_bits(state.game.people & ~state.game.gone) <= 2; // two players do not need the host for the way to the lobby
	if (state.net.active && !state.net.host && (action == ACT_SAVE || action == ACT_LOAD || action == ACT_ASK_RESTART || (action == ACT_ASK_LOBBY && !pair))) { // only the host can do this
		insert_name(state.mp.notice, sizeof(state.mp.notice), localized(STR_MESSAGES, 27, "Only player %s can load, save and restart games."), state.net.seats[0].name);
		return;
	}
	if (state.net.active && action == ACT_RESTART) {
		if (state.net.loaded) SDL_strlcpy(state.mp.notice, localized(STR_MESSAGES, 17, "This game cannot be restarted."), sizeof(state.mp.notice));
		else net_begin_match();
		return;
	}
	if (state.net.active && action == ACT_LOBBY) { ask_lobby(); return; }
	if (is_needed() && (action == ACT_SURRENDER || (action == ACT_FINISH && state.game.dialog == DIALOG_DEFEAT))) { // the match of the others goes on
		menu_action(ACT_RESUME);
		if (action == ACT_SURRENDER) { issue((action_t){ .kind = DO_QUIT }); return; }
		state.net.watching = true;
		state.game.selected = 0;
		update_sight();
		message(phrase(PHRASE_WATCH));
		return;
	}
	if (action == ACT_FINISH || (state.net.active && action == ACT_SURRENDER)) { open_stats(state.game.dialog == DIALOG_VICTORY); return; }
	if (state.net.active && (action == ACT_QUIT || action == ACT_EXIT)) {
		net_close();
		if (action != ACT_EXIT) { open_menu(SCREEN_MENU); return; }
	}
	switch (action) {
		case ACT_SINGLE: open_menu(SCREEN_SINGLE); break;
		case ACT_MULTIPLAYER: open_multiplayer(); break;
		case ACT_CUSTOM: open_custom(); break;
		case ACT_SAVE: open_saves(true); break;
		case ACT_LOAD: open_saves(false); break;
		case ACT_CAMPAIGN: open_menu(SCREEN_CAMPAIGN); break;
		case ACT_REPLAY: replay_intro(); break;
		case ACT_EXIT: state.core.running = false; break;
		case ACT_HUMAN: state.mission = 0; open_mission(0); break;
		case ACT_ORC: state.mission = 0; open_mission(1); break;
		case ACT_BACK: open_menu(state.ui.screen == SCREEN_CAMPAIGN ? SCREEN_SINGLE : SCREEN_MENU); break;
		case ACT_PLAY: {
			state.net.custom = false;
			play_mission(state.game.race);
			break;
		}
		case ACT_RESUME: state.game.dialog = DIALOG_NONE; state.ui.count = state.ui.controls = 0; state.ui.held = -1; break;
		case ACT_QUIT: open_menu(SCREEN_MENU); break;
		case ACT_CONTINUE: close_stats(); break;
		case ACT_GAME_MENU: open_dialog(DIALOG_MENU); break;
		case ACT_END_MENU: state.ui.direct = false; open_dialog(DIALOG_END); break;
		case ACT_HELP: open_dialog(DIALOG_HELP); break;
		case ACT_CREDITS: open_credits(); break;
		case ACT_KEYS: state.ui.page = 0; state.ui.direct = false; open_dialog(DIALOG_KEYS); break;
		case ACT_KEYS_BACK: if (state.ui.page > 0) state.ui.page--; open_dialog(DIALOG_KEYS); break;
		case ACT_KEYS_NEXT: if (state.ui.page + 1 < key_pages()) state.ui.page++; open_dialog(DIALOG_KEYS); break;
		case ACT_KEYS_CLOSE: menu_action(state.ui.direct ? ACT_RESUME : ACT_HELP); break;
		case ACT_OPTIONS: open_dialog(DIALOG_OPTIONS); break;
		case ACT_SOUND: state.before = state.settings; open_dialog(DIALOG_SOUND); break;
		case ACT_SPEED: state.before = state.settings; open_dialog(DIALOG_SPEED); break;
		case ACT_PREFS: state.before = state.settings; open_dialog(DIALOG_PREFS); break;
		case ACT_TIPS: open_dialog(DIALOG_TIPS); break;
		case ACT_OBJECTIVES: open_dialog(DIALOG_OBJECTIVES); break;
		case ACT_CANCEL: state.settings = state.before; apply_settings(); open_dialog(DIALOG_OPTIONS); break;
		case ACT_OK:
			save_settings();
			if (state.game.dialog == DIALOG_TIPS) menu_action(ACT_RESUME);
			else open_dialog(DIALOG_OPTIONS);
			break;
		case ACT_NEXT_TIP: {
			const int count = (int)rd16(res(ARC_STR, STR_TIPS), 0) - 1; // the last entry is empty
			state.settings.tip = (uint8_t)((state.settings.tip + 1) % SDL_max(count, 1));
			open_dialog(DIALOG_TIPS);
			break;
		}
		case ACT_ASK_RESTART: ask(STR_ASK_RESTART); break;
		case ACT_ASK_LOBBY: ask(STR_ASK_LOBBY); break;
		case ACT_ASK_CUSTOM: ask(STR_ASK_CUSTOM); break;
		case ACT_ASK_SURRENDER: ask(STR_ASK_SURRENDER); break;
		case ACT_ASK_QUIT: ask(STR_ASK_QUIT); break;
		case ACT_ASK_EXIT: ask(STR_ASK_EXIT); break;
		case ACT_RESTART: {
			if (state.net.custom) { start_custom(); break; }
			play_mission(state.game.race);
			break;
		}
		case ACT_SURRENDER: open_dialog(DIALOG_DEFEAT); break;
		case ACT_ALLIES: case ACT_ADDRESSEES: {
			int mask = 0;
			for (int i = 0; i < state.choice.count; i++) if (state.choice.on[i]) mask |= 1 << state.choice.slot[i];
			if (action == ACT_ALLIES) issue((action_t){ .kind = DO_ALLY, .arg = (uint8_t)mask, .target = state.choice.shared });
			else state.chat.mask = (uint8_t)mask;
			menu_action(ACT_RESUME);
			break;
		}
		case ACT_FRIENDS: case ACT_FOES:
			for (int i = 0; i < state.choice.count; i++) state.choice.on[i] = (state.game.allied[state.game.player] >> state.choice.slot[i] & 1) == (action == ACT_FRIENDS);
			break;
	}
}

// return the button below the mouse
static int hovered_button(void) {
	for (int i = 0; i < state.ui.count; i++) {
		const button_t *b = &state.ui.button[i];
		if (b->enabled && state.input.x >= b->x && state.input.y >= b->y && state.input.x < b->x + b->w && state.input.y < b->y + b->h) return i;
	}
	return -1;
}

// the frames of the buttons depend on their width, inside of the game their text looks like all other text there
static void draw_buttons(const int style) {
	const bool game = state.ui.screen == SCREEN_GAME;
	const int hover = hovered_button();
	for (int i = 0; i < state.ui.count; i++) {
		const button_t *b = &state.ui.button[i];
		const bool down = i == hover && i == state.ui.pressed;
		const bool small = b->h == 20; // like the one of the menu
		draw_widget(style, (small ? 3 : b->w < 164 ? 9 : 15) + (!b->enabled ? 0 : down ? 2 : 1), b->x, b->y);
		if (i == hover || (game && b->preferred)) draw_rect(b->x, b->y, b->w, b->h, find_color(252, 216, 0));
		const int font = ids->font + small;
		draw_text(font, b->x + (b->w - text_width(font, b->text)) / 2 + down, b->y + (small ? 3 : 7) + down, b->text, i == hover || !b->enabled ? TEXT_WHITE : game ? TEXT_GAME : TEXT_YELLOW);
	}
}

// The original shows its videos with 320x200 pixels, which fill a screen of 4:3. All but the intro start at line 30.
static void draw_video(void) {
	const smk_t *m = &state.smk;
	if (!m->image) return;
	for (int i = 0; i < 256; i++) state.video.palette[i] = (uint32_t)m->palette[i][0] << 24 | (uint32_t)m->palette[i][1] << 16 | (uint32_t)m->palette[i][2] << 8 | 255;
	memset(state.video.screen, 0, sizeof(state.video.screen));
	const bool small = m->width <= 320 && m->height <= 200;
	const int top = !small ? (VIDEO_HEIGHT - m->height) / 2 : m->height + 30 <= 200 ? 30 : 0, left = small ? 0 : (VIDEO_WIDTH - m->width) / 2;
	for (int y = 0; y < VIDEO_HEIGHT; y++) {
		const int line = (small ? y * 200 / VIDEO_HEIGHT : y) - top;
		if (line < 0 || line >= m->height) continue;
		for (int x = 0; x < (small ? m->width * 2 : m->width); x++) pset(left + x, y, m->image[line * m->width + (small ? x / 2 : x)]);
	}
}

// break a text into lines
static int draw_wrapped(const int font, const int style, const int x, int y, const int width, const int pitch, const char *text) {
	while (*text) {
		char line[256];
		int length = 0, space = 0;
		while (text[length] && text[length] != '\n' && length < 255) {
			line[length] = text[length]; line[length + 1] = 0;
			if (text[length] != ' ' && text_width(font, line) > width && space) { length = space; break; } // spaces at the end do not count
			if (text[length] == ' ') space = length;
			length++;
		}
		memcpy(line, text, (size_t)length); line[length] = 0;
		if (y > -TILE * 2 && y < VIDEO_HEIGHT) draw_text(font, x, y, line, style);
		text += length;
		if (*text == ' ' || *text == '\n') text++;
		y += length ? pitch : pitch + 1; // empty lines are a bit higher
	}
	return y;
}

// darken an area of the picture
static void shade_rect(const int x, const int y, const int w, const int h) {
	uint8_t darker[256];
	for (int i = 0; i < 256; i++) {
		const uint32_t c = state.video.palette[i];
		darker[i] = (uint8_t)find_color((int)(c >> 24) * 2 / 5, (int)((c >> 16) & 255) * 2 / 5, (int)((c >> 8) & 255) * 2 / 5);
	}
	for (int v = y; v < y + h; v++) for (int u = x; u < x + w; u++) pset(u, v, darker[state.video.screen[v * VIDEO_WIDTH + u]]);
}

// the only button of the screens between the missions
static void draw_stone_button(void) {
	if (!state.ui.count) return;
	const button_t *button = &state.ui.button[0];
	const bool down = hovered_button() == 0 && state.ui.pressed == 0;
	draw_widget(0, down ? 2 : 1, button->x, button->y);
	draw_rect(button->x, button->y, button->w, button->h, find_color(252, 252, 0));
	draw_text(ids->font, button->x + (button->w - text_width(ids->font, button->text)) / 2 + down, button->y + 7 + down, button->text, TEXT_BOOK);
}

static void draw_briefing(void) {
	const int race = state.game.race;
	set_palette(race ? res(ARC_MAIN, ids->book_orc_pal) : res(ARC_REZ, ids->book_pal));
	if (race) draw_image(ARC_MAIN, ids->book_orc, 0, 0);
	else draw_image(ARC_REZ, ids->book, 0, 0);
	const bool shareware = !ids->full;
	const char *title = game_text(ids->missions, ids->mission_title + state.mission * 2 + race);
	// the positions are those of the layouts for both races
	draw_text(ids->font, (race ? 424 : 252) - text_width(ids->font, title) / 2, 28, title, TEXT_BOOK);
	// the text moves upwards through a small window until it is gone
	set_clip(0, 80, VIDEO_WIDTH, 174);
	draw_wrapped(ids->font, TEXT_BOOK, race ? 264 : 72, 254 - state.ui.ticks * 3 / 5, 320, 29, game_text((shareware ? STR_SHAREWARE_BRIEFING : ids->briefing) + state.mission * 2 + race, 0));
	set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
	shade_rect(368, 302, 258, 139);
	draw_text(ids->font, 372, 306, localized(STR_DISPATCH, 2, "Objectives:"), TEXT_BOOK);
	draw_wrapped(ids->font, TEXT_BOOK, 372, 330, 252, 20, game_text(ids->missions, ids->objectives + state.mission * 2 + race));
	draw_stone_button();
}

// The border of the fog lies inside of the last known tile. Every side towards an unknown tile has a flat arc,
// two such sides form a round corner. The original draws these shapes with code, they have been measured there.
typedef struct fog_t {
	int edge; // depth of the arc at its ends
	int inner; // radius of the corner towards a single unknown diagonal neighbor
} fog_t;

// is there nothing known about this tile? The outside of the map does not count.
static bool is_unknown(const uint8_t *known, const int x, const int y) { return on_map(x, y) && !known[y * state.game.width + x]; }

// which pixels of a known tile are covered?
static void fog_tile(const uint8_t *known, const int x, const int y, const fog_t *fog, bool covered[TILE][TILE]) {
	const bool w = is_unknown(known, x - 1, y), e = is_unknown(known, x + 1, y), n = is_unknown(known, x, y - 1), s = is_unknown(known, x, y + 1);
	if (!w && !e && !n && !s && !is_unknown(known, x - 1, y - 1) && !is_unknown(known, x + 1, y - 1) && !is_unknown(known, x - 1, y + 1) && !is_unknown(known, x + 1, y + 1)) {
		memset(covered, 0, sizeof(covered[0]) * TILE); // most tiles have no edge
		return;
	}
	int arc[TILE];
	for (int i = 0; i < TILE; i++) arc[i] = fog->edge + (int)SDL_lroundf(3.0f * SDL_sinf(SDL_PI_F * ((float)i + 0.5f) / TILE));
	for (int v = 0; v < TILE; v++) for (int u = 0; u < TILE; u++) {
		// single sides
		bool c = (e && !n && !s && u >= arc[v]) || (w && !n && !s && TILE - 1 - u >= arc[v]) ||
			(s && !w && !e && v >= arc[u]) || (n && !w && !e && TILE - 1 - v >= arc[u]);
		// corners, the distances are measured towards the side or corner which is unknown
		for (int k = 0; k < 4 && !c; k++) {
			const bool east = k & 1, south = k & 2;
			const int du = east ? u : TILE - 1 - u, dv = south ? v : TILE - 1 - v;
			const bool side_x = east ? e : w, side_y = south ? s : n;
			if (side_x && side_y) { // a quarter circle which continues the arcs of the sides
				const int d = du * du + dv * dv;
				const float radius = (float)fog->edge + (d ? 6.0f * (float)(du * dv) / (float)d : 0.0f);
				c = (float)d >= radius * radius;
			}
			else if (!side_x && !side_y && is_unknown(known, x + (east ? 1 : -1), y + (south ? 1 : -1))) {
				const int iu = TILE - 1 - du, iv = TILE - 1 - dv;
				c = iu * iu + iv * iv < fog->inner * fog->inner;
			}
		}
		covered[v][u] = c;
	}
}

// unexplored parts are black, the ones which cannot be seen are darkened with a pattern
static void draw_fog(void) {
	static const fog_t black = { 24, 8 }, shade = { 18, 15 };
	auto g = &state.game;
	bool dark[TILE][TILE], dim[TILE][TILE];
	for (int y = g->cam_y / TILE; y <= (g->cam_y + VIEW_H - 1) / TILE && y < g->height; y++) {
		for (int x = g->cam_x / TILE; x <= (g->cam_x + VIEW_W - 1) / TILE && x < g->width; x++) {
			const int at = y * g->width + x, left = VIEW_X + x * TILE - g->cam_x, top = VIEW_Y + y * TILE - g->cam_y;
			if (!g->explored[at]) { fill_rect(left, top, TILE, TILE, 0); continue; }
			fog_tile(g->explored, x, y, &black, dark);
			if (g->visible[at]) fog_tile(g->visible, x, y, &shade, dim);
			else memset(dim, 1, sizeof(dim));
			for (int v = 0; v < TILE; v++) for (int u = 0; u < TILE; u++) {
				if (dark[v][u] || (dim[v][u] && ((left + u + top + v) & 1))) pset(left + u, top + v, 0);
			}
		}
	}
}

// the scripts select a row, the sprites have five directions and the others are mirrored
static void unit_frame(const unit_t *u, int *frame, bool *flip) {
	*flip = u->dir > 4;
	*frame = u->frame + (u->dir > 4 ? 8 - u->dir : u->dir);
}

// check if a unit can be seen by the player, buildings stay visible on explored ground
static bool is_shown(const unit_t *u) {
	const auto g = &state.game;
	if (!u->used || u->hidden) return false;
	if (u->owner == g->player || state.demo.active) return true;
	if (is_unseen(u, g->player)) return false;
	const int size = unit_info(u)->size;
	for (int y = u->y; y < u->y + size; y++) for (int x = u->x; x < u->x + size; x++) {
		if (on_map(x, y) && (is_building(u->type) ? g->explored : g->visible)[y * g->width + x]) return true;
	}
	return false;
}

static bool is_selected(const int i) {
	for (int k = 0; k < state.game.selected; k++) if (state.game.select[k] == i) return true;
	return false;
}

// a tanker is inside of the platform to take oil
static bool is_loading(const int platform) {
	for (int i = 0; i < state.game.units; i++) {
		const unit_t *u = &state.game.unit[i];
		if (u->used && u->hidden && u->order == ORDER_HARVEST && u->mine == platform) return true;
	}
	return false;
}

static void draw_unit(const int i) {
	auto g = &state.game;
	const unit_t *u = &g->unit[i];
	const info_t *type = unit_info(u);
	const int size = type->size * TILE, x = VIEW_X + u->x * TILE + u->ox - g->cam_x, y = VIEW_Y + u->y * TILE + u->oy - g->cam_y;
	if (x < VIEW_X - 128 || y < VIEW_Y - 128 || x > VIEW_X + VIEW_W + 64 || y > VIEW_Y + VIEW_H + 64) return;
	int sprite = unit_sprite(type), frame = 0;
	bool flip = false;
	if (u->dying && is_building(u->type)) {
		frame = u->frame; // a ruin
	} else if (u->built) { // two pictures of the building site, one for each quarter, then a half finished building
		const int quarter = u->timer * 4 / build_ticks(type);
		if (quarter < 2 && ids->full) { sprite = site_sprite(u->type); frame = quarter; }
		else if (quarter < 2 && !is_shipyard(u->type) && !is_refinery(u->type) && !is_platform(u->type)) sprite = ids->site;
		else frame = 1;
	} else if (is_building(u->type) && u->train && is_building(u->train - 1)) { // the next building is already half finished
		sprite = unit_sprite(info(u->train - 1)); frame = 1;
	} else if ((is_platform(u->type) || u->type == UNIT_MINE) && is_loading(i)) {
		frame = is_platform(u->type) ? 2 : 1; // a tanker lies inside, or there is light in the mine
	} else if (!is_building(u->type)) {
		unit_frame(u, &frame, &flip);
		if (u->dying == 2) sprite = RES_CORPSES;
		if (u->carry && !u->working && !u->dying && is_tanker(u->type)) sprite = RES_TANKER_LOADED + (u->type & 1);
		else if (u->carry && !u->working && !u->dying) sprite = (u->carry == CARRY_GOLD ? RES_CARRY_GOLD : RES_CARRY_LUMBER) + (u->type == UNIT_PEON);
	}
	const blob_t b = res(ARC_MAIN, sprite);
	const int w = (int)rd16(b, 2), h = (int)rd16(b, 4); // units are bigger than their tile
	// ships which lie still rock on the waves and flying units hover, only their picture moves
	const int rock = (is_naval(u->type) || is_flyer(u->type)) && !u->dying && !u->ox && !u->oy ? (int)((SDL_GetTicks() / ROCK_TIME + (uint64_t)i) & 1) : 0;
	if (is_flyer(u->type) && !u->dying) draw_sprite(ids->arrow + 14, 0, x, y + SHADOW_DEPTH, false, u->color);
	draw_sprite(sprite, frame, x + (size - w) / 2, y + (size - h) / 2 - rock, flip, u->color);
	const int fire = find_fire(u);
	if (fire) {
		const int id = ids->arrow - MISSILE_ARROW + fire;
		const blob_t f = res(ARC_MAIN, id);
		draw_sprite(id, (int)(((uint32_t)g->tick / FIRE_TICKS + (uint32_t)i) % SDL_max(rd16(f, 0), 1)), x + (size - (int)rd16(f, 2)) / 2, y + (size - (int)rd16(f, 4)) / 2, false, 0);
	}
	const bool flash = g->target_ticks && g->target == i && (g->target_ticks - 1) / FLASH_TICKS != 1;
	if (is_selected(i) || flash) { // green for the own units, yellow for allies and the neutral gold mine, red for enemies
		const bool own = u->owner == g->player, neutral = u->owner == NEUTRAL || (state.net.active && g->allied[g->player] >> u->owner & 1);
		const int box = type->box * TILE; // ships are bigger than their tile
		draw_rect(x + (size - box) / 2, y + (size - box) / 2, box, box, find_color(own ? 0 : 252, own || neutral ? 252 : 0, 0));
	}
	// small signs show the spells: bloodlust, haste or slow, invisibility and unholy armor
	const int signs[4] = { u->bloodlust ? 0 : -1, u->haste > 0 ? 1 : u->haste ? 2 : -1, u->invisible ? 3 : -1, u->armored ? 4 : -1 };
	for (int k = 0; k < 4 && !u->dying; k++) {
		if (signs[k] >= 0) draw_frame(ids->arrow - 16, signs[k], x + (size - type->box * TILE) / 2 + k * 16, y + (size - type->box * TILE) / 2);
	}
}

// the lower edge of a unit on the map, in pixels
static int depth(const unit_t *u) { return (u->y + unit_info(u)->size) * TILE + u->oy; }

// the southern one covers the northern one, buildings come first inside of a row
static int compare_units(const void *a, const void *b) {
	const int i = *(const int *)a, k = *(const int *)b;
	const unit_t *u = &state.game.unit[i], *v = &state.game.unit[k];
	if (is_flyer(u->type) != is_flyer(v->type)) return is_flyer(u->type) ? 1 : -1;
	if (depth(u) != depth(v)) return depth(u) - depth(v);
	if (is_building(u->type) != is_building(v->type)) return is_building(u->type) ? -1 : 1;
	return i - k;
}

static void draw_units(void) {
	auto g = &state.game;
	static int order[UNITS_MAX];
	int count = 0;
	for (int i = 0; i < g->units; i++) if (g->unit[i].type == UNIT_PATCH && is_shown(&g->unit[i])) draw_unit(i);
	for (int i = 0; i < g->units; i++) { // the dead lie below everything else but the oil
		if (!is_shown(&g->unit[i]) || g->unit[i].type == UNIT_PATCH) continue;
		if (g->unit[i].dying || g->unit[i].type == UNIT_CIRCLE) draw_unit(i);
		else order[count++] = i;
	}
	SDL_qsort(order, (size_t)count, sizeof(order[0]), compare_units);
	for (int i = 0; i < count; i++) draw_unit(order[i]);
}

static void draw_blasts(void) {
	auto g = &state.game;
	for (int i = 0; i < MISSILES_MAX; i++) {
		const blast_t *e = &g->blast[i];
		if (!e->used || e->age < 0 || !on_map(e->x / TILE, e->y / TILE) || !g->visible[e->y / TILE * g->width + e->x / TILE]) continue;
		const int id = ids->arrow - MISSILE_ARROW + e->kind;
		const blob_t b = res(ARC_MAIN, id);
		const int frame = SDL_min(e->age / blast_ticks(e->kind), (int)rd16(b, 0) - 1);
		draw_sprite(id, frame, VIEW_X + e->x - g->cam_x - (int)rd16(b, 2) / 2, VIEW_Y + e->y - g->cam_y - (int)rd16(b, 4) / 2, false, 0);
	}
}

// the pictures of the spells, their frames follow the scripts of the original
static void draw_effects(void) {
	auto g = &state.game;
	for (int i = 0; i < EFFECTS_MAX; i++) {
		const effect_t *e = &g->effect[i];
		if (!e->used || e->kind == EFFECT_SIGHT || (e->kind == EFFECT_SHARD && e->age <= 0)) continue;
		if (e->kind == EFFECT_FLAME && g->unit[e->target].hidden) continue;
		const int tx = pixel(e->x) / TILE, ty = pixel(e->y) / TILE;
		if (e->x < 0 || e->y < 0 || !on_map(tx, ty) || !g->visible[ty * g->width + tx]) continue;
		int frame = 0;
		bool flip = false;
		switch (e->kind) {
			case EFFECT_HAMMER: case EFFECT_FIREBALL: case EFFECT_SHOT: {
				const float dx = (float)(e->kind == EFFECT_SHOT ? e->gx - e->x : e->gx), dy = (float)(e->kind == EFFECT_SHOT ? e->gy - e->y : e->gy);
				const int dir = (int)SDL_roundf(SDL_atan2f(dx, -dy) * 4 / SDL_PI_F) & 7;
				flip = dir > 4;
				frame = flip ? 8 - dir : dir;
				if (e->kind == EFFECT_HAMMER) frame += 5 * (e->age / 2 % 3); // it spins
				break;
			}
			case EFFECT_FLAME: frame = e->age / 2; break;
			case EFFECT_SHARD: frame = e->age / 3 % 2; break;
			case EFFECT_SHATTER: frame = 2 + (e->age > 2); break;
			case EFFECT_CLOUD: { static const uint8_t frames[24] = { 2, 2, 3, 3, 3, 4, 4, 5, 5, 5, 6, 6, 7, 7, 7 }; frame = frames[e->age % 24]; break; }
			case EFFECT_WHIRLWIND: frame = e->age / 3; break;
			case EFFECT_RUNE: frame = abs(3 - SDL_min(e->age / 3, 6)); break;
			default: frame = SDL_min(e->age / 4, 5); break;
		}
		const int id = ids->arrow - 15 + (e->kind == EFFECT_SHATTER ? EFFECT_SHARD : e->kind);
		const blob_t b = res(ARC_MAIN, id);
		const int count = (int)rd16(b, 0);
		if (count) draw_sprite(id, frame % count, VIEW_X + pixel(e->x) - g->cam_x - (int)rd16(b, 2) / 2, VIEW_Y + pixel(e->y) - g->cam_y - (int)rd16(b, 4) / 2, flip, 0);
	}
}

static void draw_missiles(void) {
	auto g = &state.game;
	for (int i = 0; i < MISSILES_MAX; i++) {
		const missile_t *m = &g->missile[i];
		if (!m->used) continue;
		const int tx = pixel(m->x) / TILE, ty = pixel(m->y) / TILE;
		if (!on_map(tx, ty) || !g->visible[ty * g->width + tx]) continue;
		fixed_t x, y;
		missile_goal(m, &x, &y);
		if (m->splash) { x = m->x + m->gx * TILE; y = m->y + m->gy * TILE; }
		const int dir = (int)SDL_roundf(SDL_atan2f((float)(x - m->x), (float)(m->y - y)) * 4 / SDL_PI_F) & 7; // 0 is north, clockwise
		int frame = dir > 4 ? 8 - dir : dir;
		const int id = missile_sprite(m->from.type);
		const blob_t b = res(ARC_MAIN, id);
		if (id == ids->axe) frame += 5 * (m->age / 2 % 3); // it spins
		const bool round = rd16(b, 0) < 5; // looks the same from all sides
		if (round) frame = 0;
		if (m->splash == MISSILE_ROCK || m->splash == MISSILE_BALL) { // it gets bigger in the middle of its flight
			static const uint8_t height[5] = { 0, 1, 2, 1, 0 };
			frame += 5 * height[SDL_clamp(scale(m->way - m->left, 5, m->way), 0, 4)];
		} else if (m->splash == MISSILE_SHELL) frame += 5 * (m->age % 4);
		draw_sprite(id, frame, VIEW_X + pixel(m->x) - g->cam_x - (int)rd16(b, 2) / 2, VIEW_Y + pixel(m->y) - g->cam_y - (int)rd16(b, 4) / 2, dir > 4 && !round, m->from.owner);
	}
}

// every other pixel of the rectangle gets the color, the picture below stays visible
static void dither_rect(const int x, const int y, const int w, const int h, const int color) {
	for (int v = y; v < y + h; v++) for (int u = x + ((x + v) & 1); u < x + w; u += 2) pset(u, v, color);
}

// the shadow of the building with green tiles where it fits and red ones where it does not
static void draw_placement(const int px, const int py) {
	auto g = &state.game;
	const info_t *type = info(g->place);
	const int size = type->size, x = VIEW_X + px * TILE - g->cam_x, y = VIEW_Y + py * TILE - g->cam_y;
	for (int i = 0; i < g->units; i++) { // the other buildings show their ground
		const unit_t *u = &g->unit[i];
		if (!is_building(u->type) || !is_shown(u)) continue;
		const int s = unit_info(u)->size * TILE;
		draw_rect(VIEW_X + u->x * TILE - g->cam_x, VIEW_Y + u->y * TILE - g->cam_y, s, s, find_color(252, 252, 252));
	}
	const int sprite = unit_sprite(type);
	const blob_t b = res(ARC_MAIN, sprite);
	draw_sprite(sprite, 0, x + (size * TILE - (int)rd16(b, 2)) / 2, y + (size * TILE - (int)rd16(b, 4)) / 2, false, g->unit[g->select[0]].color);
	const int problem = check_site(g->place, px, py, g->select[0]);
	const bool all = !problem, none = problem == SITE_OUTSIDE || problem == SITE_MINE || problem == SITE_OIL || problem == SITE_NO_PATCH;
	const int patch = is_platform(g->place) ? patch_at(px, py) : -1;
	bool tiles = true; // if every single tile fits then something else is wrong with the whole place
	for (int v = 0; v < size; v++) for (int u = 0; u < size; u++) tiles &= fits_tile(g->place, px + u, py + v, g->select[0], patch);
	for (int v = 0; v < size; v++) for (int u = 0; u < size; u++) {
		const bool ok = all || (!none && !tiles && fits_tile(g->place, px + u, py + v, g->select[0], patch));
		dither_rect(x + u * TILE, y + v * TILE, TILE, TILE, ok ? find_color(61, 130, 8) : find_color(182, 57, 57));
	}
}

static void draw_map(void) {
	auto g = &state.game;
	set_clip(VIEW_X, VIEW_Y, VIEW_W, VIEW_H);
	fill_rect(VIEW_X, VIEW_Y, VIEW_W, VIEW_H, 0);
	uint8_t pixels[TILE * TILE];
	for (int y = g->cam_y / TILE; y <= (g->cam_y + VIEW_H - 1) / TILE && y < g->height; y++) {
		for (int x = g->cam_x / TILE; x <= (g->cam_x + VIEW_W - 1) / TILE && x < g->width; x++) {
			mega_pixels(g->look[y * g->width + x], pixels);
			draw_pixels(pixels, TILE, TILE, VIEW_X + x * TILE - g->cam_x, VIEW_Y + y * TILE - g->cam_y, -1);
		}
	}
	draw_units();
	draw_missiles();
	draw_effects();
	draw_blasts();
	draw_fog();

	// the building which is going to be placed
	const int mx = (state.input.x - VIEW_X + g->cam_x) / TILE, my = (state.input.y - VIEW_Y + g->cam_y) / TILE;
	if (g->place && g->selected) {
		int px = mx, py = my;
		place_position(g->place, &px, &py);
		draw_placement(px, py);
	}
	// the mark of the last order
	if (g->mark_ticks) { // the cross is put together, stays for a moment and falls apart
		static const uint8_t frames[MARK_TICKS] = { 0, 1, 2, 3, 3, 3, 3, 3, 3, 2, 1, 0, 0 };
		draw_sprite(ids->order_mark, frames[MARK_TICKS - g->mark_ticks], VIEW_X + g->mark_x - g->cam_x - TILE / 2, VIEW_Y + g->mark_y - g->cam_y - TILE / 2, false, g->player);
	}
	if (state.input.dragging) {
		const int x = SDL_min(state.input.x, state.input.drag_x), y = SDL_min(state.input.y, state.input.drag_y);
		draw_rect(x, y, abs(state.input.x - state.input.drag_x) + 1, abs(state.input.y - state.input.drag_y) + 1, find_color(0, 252, 0));
	}
	set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
}

// the minimap of the original leaves out the tiles at the border of the unexplored land
static bool on_minimap(const int x, const int y) {
	for (int v = y - 1; v <= y + 1; v++) for (int u = x - 1; u <= x + 1; u++) {
		if (on_map(u, v) && !state.game.explored[v * state.game.width + u]) return false;
	}
	return true;
}

static const uint8_t DOTS[NET_PLAYERS] = { 208, 1, 216, 220, 224, 228, 255, 2 }; // the colors of the players, brighter than their units

static void draw_minimap(void) {
	auto g = &state.game;
	const int side = g->width > g->height ? g->width : g->height;
	// every point of the minimap shows its own pixel of the terrain, the same one as in the original
	for (int y = 0; y < MINI_SIZE; y++) for (int x = 0; x < MINI_SIZE; x++) {
		const int px = x * side * TILE / MINI_SIZE, py = y * side * TILE / MINI_SIZE, tx = px / TILE, ty = py / TILE;
		int color = 0;
		if (state.settings.terrain && on_map(tx, ty) && on_minimap(tx, ty) && (g->visible[ty * g->width + tx] || !((x + y) & 1))) {
			color = mega_pixel(g->look[ty * g->width + tx], (px + MINI_SAMPLE_X) % TILE, (py + MINI_SAMPLE_Y) % TILE);
		}
		pset(MINI_X + x, MINI_Y + y, color);
	}
	const int white = find_color(252, 252, 252);
	for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i];
		if (!is_shown(u) || u->dying || u->type == UNIT_CIRCLE || u->type == UNIT_PATCH) continue;
		const int size = unit_info(u)->size * MINI_SIZE / side;
		const int color = u->color == g->player ? 250 : u->color == NEUTRAL ? 251 : DOTS[u->color & 7];
		fill_rect(MINI_X + u->x * MINI_SIZE / side, MINI_Y + u->y * MINI_SIZE / side, size, size, color);
	}
	draw_rect(MINI_X + g->cam_x * MINI_SIZE / (side * TILE), MINI_Y + g->cam_y * MINI_SIZE / (side * TILE), VIEW_W * MINI_SIZE / (side * TILE), VIEW_H * MINI_SIZE / (side * TILE), white);
}

// an icon inside of its frame, one pixel of the background stays visible inside of the black border
static void draw_icon(const int icon, const int x, const int y) {
	const int black = find_color(0, 0, 0), white = find_color(252, 252, 252), grey = find_color(130, 130, 130);
	fill_rect(x - 4, y - 4, 54, 2, black); fill_rect(x - 4, y + 40, 54, 2, black);
	fill_rect(x - 4, y - 4, 2, 46, black); fill_rect(x + 48, y - 4, 2, 46, black);
	fill_rect(x - 1, y - 1, 47, 1, white); fill_rect(x - 1, y - 1, 1, 39, white);
	fill_rect(x + 46, y - 1, 2, 41, grey); fill_rect(x - 1, y + 38, 49, 2, grey);
	// the icons of the forest, winter and wasteland follow each other
	const int era = state.game.era;
	draw_sprite(ids->icons + (!ids->full || era == 1 ? 0 : era == 2 ? 1 : -1), icon, x, y, false, state.game.player);
}

// the health bar belongs to the icon above it
static void draw_health(const unit_t *u, const int x, const int y) {
	const int max = unit_info(u)->hp;
	const int color = u->hp * 4 >= max * 3 ? find_color(52, 112, 4) : u->hp * 2 >= max ? find_color(252, 252, 0) : find_color(252, 0, 0);
	fill_rect(x - 4, y + 40, 54, 9, find_color(0, 0, 0));
	fill_rect(x - 2, y + 42, 50, 5, find_color(52, 52, 52));
	if (max > 0) fill_rect(x - 2, y + 42, 50 * SDL_clamp(u->hp, 0, max) / max, 5, color);
}

// the frame around the information about one unit
static void draw_info_box(void) {
	const int black = find_color(0, 0, 0), light = find_color(206, 206, 206), grey = find_color(130, 130, 130);
	fill_rect(5, 165, 166, 2, black); fill_rect(5, 332, 166, 2, black);
	fill_rect(5, 165, 2, 169, black); fill_rect(169, 165, 2, 169, black);
	fill_rect(7, 167, 162, 2, light); fill_rect(7, 167, 2, 165, light);
	fill_rect(167, 169, 2, 163, grey); fill_rect(9, 330, 160, 2, grey);
}

// the progress of a construction or training
static void draw_progress(const int part, const int total) {
	const int black = find_color(0, 0, 0), gold = find_color(140, 100, 8);
	fill_rect(9, 310, 158, 20, black);
	fill_rect(10, 311, 156, 18, gold);
	fill_rect(11, 312, 154, 16, black);
	fill_rect(12, 313, 152, 7, find_color(40, 40, 40));
	fill_rect(12, 320, 152, 7, find_color(76, 76, 76));
	if (total > 0) fill_rect(12, 313, 152 * SDL_clamp(part, 0, total) / total, 14, find_color(52, 112, 4));
	const char *label = localized(STR_UNITS, 382, "% Complete");
	draw_text((ids->font + 1), (VIEW_X - text_width((ids->font + 1), label)) / 2 - 1, 313, label, TEXT_GAME);
}

// a line of the statistics, the colons are below each other
static void draw_value(const int y, const char *label, const char *value) {
	draw_text((ids->font + 1), 100 - text_width((ids->font + 1), label), y, label, TEXT_GAME);
	draw_text((ids->font + 1), 104, y, value, TEXT_GAME);
}

// the part which comes from upgrades is marked
static void draw_bonus(const int y, const char *label, const char *value, const int bonus) {
	char text[48];
	if (bonus) SDL_snprintf(text, sizeof(text), "%s\x04+%d\x01", value, bonus);
	draw_value(y, label, bonus ? text : value);
}

// the speed which is shown, the units themselves follow their animation scripts
static int speed_of(const int type) {
	switch (plain_type(type) & ~1) {
		case 4: return 5;
		case 6: return 13;
		case 10: return 8;
		case 32: return 6;
		case 38: return 7;
		case 40: return 17;
		case 42: return 14;
		default: return 10;
	}
}

static void draw_centered(const int font, const int y, const char *text) {
	draw_text(font, (VIEW_X - text_width(font, text)) / 2, y, text, TEXT_GAME);
}

// the unit whose portrait is on one of the nine places of the info box, or -1
static int portrait_unit(const int slot) {
	const auto g = &state.game;
	if (g->selected != 1) return slot < g->selected ? g->select[slot] : -1;
	const int only = g->select[0];
	if (!slot) return only;
	const unit_t *u = &g->unit[only];
	if (slot < CARGO_FIRST || !is_transport(u->type) || u->owner != g->player) return -1;
	int n = CARGO_FIRST;
	for (int i = 0; i < g->units; i++) if (is_aboard(i, only) && n++ == slot) return i;
	return -1;
}

static spot_t portrait_place(const int slot) { return (spot_t){ .x = (int16_t)(9 + slot % 3 * 56), .y = (int16_t)(169 + slot / 3 * 54), .w = 46, .h = 38 }; }

static void draw_portrait(const int slot) {
	const int i = portrait_unit(slot);
	if (i < 0) return;
	const spot_t p = portrait_place(slot);
	draw_icon(unit_info(&state.game.unit[i])->icon, p.x, p.y);
	draw_health(&state.game.unit[i], p.x, p.y);
}

// the information about the selected units
static void draw_info(void) {
	auto g = &state.game;
	if (!g->selected) return;
	if (g->selected > 1) {
		for (int k = 0; k < g->selected; k++) draw_portrait(k);
		return;
	}
	const unit_t *u = &g->unit[g->select[0]];
	const info_t *type = unit_info(u);
	// buildings of both races differ only by a remark which does not fit into the box
	char name[48];
	SDL_strlcpy(name, game_text(STR_UNITS, u->type + 1), sizeof(name));
	char *remark = SDL_strstr(name, " (");
	if (remark) *remark = 0;
	const bool own = u->owner == g->player, mine = u->type == UNIT_MINE, oil = u->type == UNIT_PATCH || is_platform(u->type);
	char text[64];
	if (own || mine || oil) draw_info_box(); // nothing is told about the enemy
	draw_icon(type->icon, 9, 169);
	if (!mine && u->type != UNIT_PATCH) draw_health(u, 9, 169);
	char *second = text_width(ids->font + 1, name) > 110 ? SDL_strstr(name, " - ") : nullptr; // too long for one line
	if (second) {
		*second++ = 0;
		draw_text((ids->font + 1), 113 - text_width((ids->font + 1), name) / 2, 170, name, TEXT_GAME);
	}
	const char *last = second ? second : name;
	draw_text((ids->font + 1), 113 - text_width((ids->font + 1), last) / 2, 185, last, TEXT_GAME);
	SDL_snprintf(text, sizeof(text), "%s %d", localized(STR_UNITS, 359, "Level"), own ? level_of(u) : 1);
	if (!is_building(u->type)) draw_text((ids->font + 1), 114 - text_width((ids->font + 1), text) / 2, 200, text, TEXT_GAME);
	if (mine) {
		SDL_snprintf(text, sizeof(text), "%s %d", localized(STR_UNITS, 374, "Gold Left:"), u->value);
		draw_centered((ids->font + 1), 260, text);
	}
	if (oil) {
		SDL_snprintf(text, sizeof(text), "%s %d", localized(STR_UNITS, 366, "Oil Left:"), u->value);
		draw_centered((ids->font + 1), 260, text);
	}
	if (!own) return;
	if (portrait_unit(CARGO_FIRST) >= 0) { // the passengers take the place of the values
		for (int k = CARGO_FIRST; k < SELECT_MAX; k++) draw_portrait(k);
		return;
	}
	SDL_snprintf(text, sizeof(text), "%d/%d", u->hp, type->hp);
	draw_text((ids->font + 2), 34 - text_width((ids->font + 2), text) / 2, 220, text, TEXT_GAME);
	if (u->built) draw_progress(u->timer, build_ticks(type));
	else if (u->train) {
		const bool grows = is_building(u->train - 1);
		const char *label = localized(STR_UNITS, grows ? 371 : 370, grows ? "Upgrading:" : "Training:");
		draw_text((ids->font + 1), SDL_min(37, 107 - text_width((ids->font + 1), label)), 247, label, TEXT_GAME);
		draw_icon(info(u->train - 1)->icon, 111, 242);
		draw_progress(u->timer, is_building(u->train - 1) ? build_ticks(info(u->train - 1)) : train_ticks(info(u->train - 1)));
	} else if (u->research) {
		const bool church = (u->type & ~1) == UNIT_CHURCH || (u->type & ~1) == UNIT_MAGE_TOWER;
		const char *label = localized(STR_UNITS, church ? 373 : 371, church ? "Researching:" : "Upgrading:");
		draw_text((ids->font + 1), SDL_min(37, 107 - text_width((ids->font + 1), label)), 247, label, TEXT_GAME);
		draw_icon(RESEARCH[u->research - 1].icon, 111, 242);
		draw_progress(u->timer, train_ticks(&RESEARCH[u->research - 1]));
	} else if (is_hall(u->type)) {
		draw_text((ids->font + 1), 14, 238, localized(STR_UNITS, 375, "Production"), TEXT_GAME);
		draw_bonus(252, localized(STR_UNITS, 376, "Gold:"), "100", delivery(u->owner, CARRY_GOLD) - 100);
		draw_bonus(266, localized(STR_UNITS, 377, "Lumber:"), "100", delivery(u->owner, CARRY_LUMBER) - 100);
		draw_bonus(280, localized(STR_UNITS, 378, "Oil:"), "100", delivery(u->owner, CARRY_OIL) - 100);
	} else if (is_mill(u->type) || is_refinery(u->type)) {
		const bool mill = is_mill(u->type);
		draw_text((ids->font + 1), 14, 238, localized(STR_UNITS, 375, "Production"), TEXT_GAME);
		draw_bonus(252, mill ? localized(STR_UNITS, 377, "Lumber:") : localized(STR_UNITS, 378, "Oil:"), "100", delivery(u->owner, mill ? CARRY_LUMBER : CARRY_OIL) - 100);
	} else if (u->type == UNIT_FARM || u->type == UNIT_FARM + 1) {
		draw_text((ids->font + 1), 14, 238, localized(STR_UNITS, 367, "Food Usage"), TEXT_GAME);
		SDL_snprintf(text, sizeof(text), "%d", food_supply(u->owner));
		draw_value(252, localized(STR_UNITS, 368, "Grown:"), text);
		SDL_snprintf(text, sizeof(text), "%d", food_used(u->owner));
		draw_value(267, localized(STR_UNITS, 369, "Used:"), text);
	} else if (!is_building(u->type)) {
		const int low = is_worker(u->type) ? 1 : type->range > 1 ? 3 : 2; // as shown by the original
		SDL_snprintf(text, sizeof(text), "%d", type->armor);
		if (!is_tanker(u->type)) draw_bonus(232, localized(STR_UNITS, 360, "Armor:"), text, extra_armor(u));
		const int strength = type->basic + type->pierce;
		if (strength) SDL_snprintf(text, sizeof(text), "%d-%d", low, strength);
		else SDL_strlcpy(text, "0", sizeof(text));
		draw_bonus(247, localized(STR_UNITS, 361, "Damage:"), text, extra_damage(u) + (is_marksman(u) ? 3 : 0)); // the original shows this number too, but it lets the arrows pierce instead
		SDL_snprintf(text, sizeof(text), "%d", type->range); draw_bonus(262, localized(STR_UNITS, 362, "Range:"), text, extra_range(u));
		SDL_snprintf(text, sizeof(text), "%d", type->sight); draw_bonus(277, localized(STR_UNITS, 363, "Sight:"), text, extra_sight(u));
		SDL_snprintf(text, sizeof(text), "%d", speed_of(u->type)); draw_value(292, localized(STR_UNITS, 364, "Speed:"), text);
		if (type->flags & FLAG_MAGIC) { SDL_snprintf(text, sizeof(text), "%d", u->mana); draw_value(307, localized(STR_UNITS, 365, "Magic:"), text); }
	}
}

// The names of the commands of the full version start with the hotkey and a byte for the kind of the button.
static void add_command(const int slot, const int command, const int arg, const int icon, char key, const int entry, const char *text) {
	if (ids->full) {
		const char *s = game_text(STR_UNITS, entry);
		if (*s) {
			if (key != 27) key = (char)SDL_tolower((uint8_t)s[0]);
			text = s + 2;
		}
	}
	if (slot < COMMANDS_MAX) state.ui.command[slot] = (command_t){ .command = (uint8_t)command, .arg = (uint8_t)arg, .icon = (uint16_t)icon, .key = key, .text = text };
}

// is a unit or building part of the current mission or match
static bool is_unlocked(int type) {
	type = plain_type(type);
	// the bit of a type pair in the ALOW section of a map
	static const struct { uint8_t type, bit; } bits[] = {
		{ 0, 0 }, { 2, 1 }, { 4, 2 }, { 6, 3 }, { 8, 4 }, { 10, 5 }, { 26, 6 }, { 30, 7 }, { 28, 8 }, { 32, 9 }, { 38, 10 },
		{ 40, 11 }, { 42, 12 }, { 14, 14 }, { 70, 15 }, { 58, 16 }, { 60, 17 }, { 76, 18 }, { 66, 19 }, { 80, 20 }, { 78, 21 }, { 84, 22 },
		{ 68, 23 }, { 62, 24 }, { 64, 25 }, { 96, 25 }, { 98, 25 }, { 74, 26 }, { 88, 27 }, { 90, 28 }, { 82, 29 }, { 72, 30 },
	};
	for (int i = 0; i < (int)SDL_arraysize(bits); i++) if (bits[i].type == (type & ~1)) return state.game.allowed[state.game.player] >> bits[i].bit & 1;
	return true;
}

// can the player build this?
static bool is_available(const int type) { return is_unlocked(type) && has_needed(state.game.player, type); }

static void add_train(const int slot, const int plain, const int entry, const char *text) {
	const int unit = promoted(state.game.player, plain);
	if (is_available(unit)) add_command(slot, COMMAND_TRAIN, unit, info(unit)->icon, 't', entry, text);
}

static void add_upgrade(const int slot, const int to, const int entry, const char *text) {
	if (is_available(to)) add_command(slot, COMMAND_UPGRADE, to, info(to)->icon, 'u', entry, text);
}

// the buttons of a finished building
static void building_commands(const unit_t *u) {
	const int race = state.game.race;
	const int type = u->type & ~1;
	for (int i = 0; i < (int)SDL_arraysize(RESEARCHES); i++) {
		const research_t *r = &RESEARCHES[i];
		const int id = r->house == type ? next_upgrade(state.game.player, r) : -1;
		if (id >= 0) add_command(r->slot, COMMAND_RESEARCH, id, RESEARCH[id].icon, 'r', r->label[race], "Upgrade");
	}
	if (is_hall(u->type)) add_train(0, UNIT_PEASANT + race, race ? 217 : 218, race ? "Train \x04P\x01""eon" : "Train \x04P\x01""easant");
	if (type == UNIT_HALL) add_upgrade(1, UNIT_KEEP + race, 265 + race, "Upgrade to Keep");
	if (type == UNIT_KEEP) add_upgrade(1, UNIT_CASTLE + race, 263 + race, "Upgrade to Castle");
	if (type == UNIT_BARRACKS) {
		add_train(0, race, race ? 230 : 231, race ? "Train \x04G\x01runt" : "Train \x04""F\x01ootman");
		add_train(1, UNIT_ARCHER + race, promoted(state.game.player, UNIT_ARCHER + race) >= UNIT_RANGER ? 221 + race : 220 - race, "Train Archer");
		add_train(2, UNIT_BALLISTA + race, 232 + race, "Build Ballista");
		add_train(3, UNIT_KNIGHT + race, promoted(state.game.player, UNIT_KNIGHT + race) >= UNIT_PALADIN ? 225 + race : 223 + race, "Train Knight");
	}
	if (is_shipyard(u->type)) {
		add_train(0, UNIT_TANKER + race, 234, "Build \x04O\x01il Tanker");
		add_train(1, UNIT_DESTROYER + race, 235, "Build \x04""D\x01""estroyer");
		add_train(2, UNIT_TRANSPORT + race, 236, "Build Transport");
		add_train(3, UNIT_BATTLESHIP + race, 237 + race, "Build Battleship");
		add_train(4, UNIT_SUBMARINE + race, 239 + race, "Build Submarine");
	}
	if (type == UNIT_TOWER) { // the second button moves up if there is no first one
		add_upgrade(0, UNIT_GUARD_TOWER + race, 267, "Upgrade to Guard Tower");
		add_upgrade(state.ui.command[0].command ? 1 : 0, 98 + race, 268, "Upgrade to Cannon Tower");
	}
	if (type == UNIT_INVENTOR) {
		add_train(0, UNIT_MACHINE + race, 242 - race, "Build Flying Machine");
		add_train(1, UNIT_DWARVES + race, 245 + race, race ? "Train Goblin Sappers" : "Train Demolition Squad");
	}
	if (type == UNIT_AVIARY) add_train(0, UNIT_GRYPHON + race, 243 + race, "Train Gryphon Rider");
	if (type == UNIT_MAGE_TOWER) add_train(0, UNIT_MAGE + race, 229 - 2 * race, "Train Mage");
}

// the advanced buildings in the order of their buttons, returns their number, without add it only counts them
static int advanced_commands(const bool add) {
	const int race = state.game.race;
	const struct { int type, entry; const char *text; } list[] = {
		{ UNIT_SHIPYARD, 261, "Build S\x04h\x01ipyard" },
		{ UNIT_FOUNDRY, 259, "Build Foundry" },
		{ UNIT_REFINERY, 258, "Build Oil \x04R\x01""efinery" },
		{ 68, 269 + race, "Build Inventor" },
		{ 66, 249 + race, "Build Stables" },
		{ 62, 252 + race, "Build Church" },
		{ 80, 273 + race, "Build Mage Tower" },
		{ 70, 271 + race, "Build Aviary" },
	};
	int count = 0;
	for (int i = 0; i < (int)SDL_arraysize(list); i++) {
		const int type = list[i].type + race;
		if (!is_available(type)) continue;
		count++;
		if (add) add_command(i, COMMAND_PLACE, type, info(type)->icon, 'x', list[i].entry, list[i].text);
	}
	return count;
}

// The buttons show the weapons and the armor of the last upgrade. The shield is shown for all but the workers, even
// for those whose armor does not get better.
static int stop_icon(const unit_t *u) {
	const int orc = u->type & 1;
	if (is_naval(u->type)) return (orc ? 150 : 153) + steps_of(u->owner, UP_HULLS);
	return (orc ? 167 : 164) + (is_worker(u->type) ? 0 : steps_of(u->owner, UP_SHIELDS));
}

static int attack_icon(const unit_t *u) {
	const int orc = u->type & 1, steps = weapon_steps(u);
	switch (weapon_kind(u->type)) {
		case UP_CANNONS: return (orc ? 147 : 144) + steps;
		case UP_ARROWS: return (orc ? 127 : 124) + steps;
		case UP_SIEGE: return (orc ? 138 : 140) + (steps > 1); // there are only two pictures
		default: return (orc ? 119 : 116) + steps;
	}
}

// The spells which are known, false if there are still places for the common commands. Everybody has to know them.
static bool spell_commands(const unit_t *u) {
	const auto g = &state.game;
	for (int k = 0; k < g->selected; k++) if (g->unit[g->select[k]].type != u->type) return false;
	const int type = caster_of(u->type);
	const bool magician = type == UNIT_MAGE || type == UNIT_DEATH_KNIGHT;
	if (magician) add_command(2, COMMAND_ATTACK, 0, u->type == UNIT_MAGE ? 99 : 102, 'a', u->type == UNIT_MAGE ? 296 : 303, "\x04""A\x01ttack");
	for (int i = 0; i < SPELLS; i++) {
		const spell_t *s = &SPELL[i];
		if (s->cost && s->caster == type && knows_spell(u, i)) add_command(s->slot, COMMAND_CAST, i, s->icon, 'x', s->label, "Cast a Spell");
	}
	return magician;
}

// catapults and battleships can hit a place on the ground, one of them in the selection is enough
static void ground_command(void) {
	const auto g = &state.game;
	bool able = false;
	for (int k = 0; k < g->selected; k++) able |= (unit_info(&g->unit[g->select[k]])->flags & FLAG_GROUND) != 0;
	if (able) add_command(5, COMMAND_GROUND, 0, 182 + g->race, 'g', 350, "Attack \x04G\x01round");
}

// the buttons below the information depend on the selection
// ships of the same kind share their commands
static void ship_commands(const unit_t *u) {
	const int race = state.game.race;
	add_command(0, COMMAND_MOVE, 0, 157 - race, 'm', 340, "\x04M\x01ove");
	add_command(1, COMMAND_STOP, 0, stop_icon(u), 's', 341, "\x04S\x01top");
	if (is_transport(u->type)) { add_command(2, COMMAND_UNLOAD, 0, 162 + race, 'u', 353, "\x04U\x01nload"); return; }
	if (!is_tanker(u->type)) {
		add_command(2, COMMAND_ATTACK, 0, attack_icon(u), 'a', 342, "\x04""A\x01ttack");
		add_command(3, COMMAND_PATROL, 0, 184 + race, 'p', 352, "\x04P\x01""atrol");
		add_command(4, COMMAND_STAND, 0, 180 + race, 't', 351, "S\x04t\x01""and Ground");
		ground_command();
		return;
	}
	if (!u->carry) add_command(3, COMMAND_PLACE, UNIT_PLATFORM + race, 54 + race, 'b', 257, "\x04""B\x01uild Oil Platform");
	add_command(u->carry ? 5 : 4, u->carry ? COMMAND_RETURN : COMMAND_HARVEST, 0, (u->carry ? 158 : 160) + race, u->carry ? 'g' : 'h', u->carry ? 349 : 345, u->carry ? "Return with \x04G\x01oods" : "\x04H\x01""aul Oil");
}

// the simple buildings
static void basic_commands(void) {
	auto g = &state.game;
	const int race = g->race;
	if (is_unlocked(UNIT_FARM)) add_command(0, COMMAND_PLACE, UNIT_FARM + race, race ? 39 : 38, 'f', 254, "Build \x04""F\x01""arm");
	if (is_unlocked(UNIT_BARRACKS)) add_command(1, COMMAND_PLACE, UNIT_BARRACKS + race, race ? 43 : 42, 'b', 247, "Build \x04""B\x01""arracks");
	if (is_unlocked(UNIT_HALL)) add_command(2, COMMAND_PLACE, UNIT_HALL + race, race ? 41 : 40, 'h', race ? 256 : 255, race ? "Build Great \x04H\x01""all" : "Build Town \x04H\x01""all");
	if (is_unlocked(UNIT_MILL)) add_command(3, COMMAND_PLACE, UNIT_MILL + race, race ? 45 : 44, 'l', 248, "Build \x04L\x01umber Mill");
	if (is_unlocked(UNIT_SMITH)) add_command(4, COMMAND_PLACE, UNIT_SMITH + race, info(UNIT_SMITH + race)->icon, 's', 262, "Build Blacksmith");
	if (is_unlocked(UNIT_TOWER)) add_command(6, COMMAND_PLACE, UNIT_TOWER + race, info(UNIT_TOWER + race)->icon, 't', 251, "Build Tower");
	if (state.net.active && g->allowed[g->player] >> 31) add_command(7, COMMAND_PLACE, UNIT_WALL + race, 92 + race, 'w', 260, "Build Wall"); // only in matches
}

static void update_commands(void) {
	auto g = &state.game;
	memset(state.ui.command, 0, sizeof(state.ui.command));
	if (!g->selected) return;
	const unit_t *u = &g->unit[g->select[0]];
	if (u->owner != g->player || is_inert(u->type)) return;
	const int race = g->race;
	if (g->place || g->targeting) { add_command(8, COMMAND_CANCEL, 0, 91, 27, 355, "Cancel"); return; }
	if (is_building(u->type)) {
		if (u->built || u->train || u->research) {
			const bool training = u->train && !is_building(u->train - 1);
			add_command(8, COMMAND_CANCEL, 0, 91, 27, u->built ? 356 : training ? 357 : 358, u->built ? "Cancel Construction" : training ? "Cancel Training" : "Cancel Upgrade");
			return;
		}
		building_commands(u);
		return;
	}
	if (is_naval(u->type)) { ship_commands(u); return; }
	bool workers = true, carrying = false, empty = false;
	for (int k = 0; k < g->selected; k++) { workers &= is_worker(g->unit[g->select[k]].type); carrying |= g->unit[g->select[k]].carry != 0; empty |= !g->unit[g->select[k]].carry; }
	const bool sea = ids->full && (state.net.active || state.net.custom || state.mission >= OIL_MISSION); // harbors and oil
	if (workers && g->page == 2) {
		advanced_commands(true);
		add_command(8, COMMAND_CANCEL, 0, 91, 27, 355, "Cancel");
		return;
	}
	if (workers && g->page) {
		basic_commands();
		add_command(8, COMMAND_CANCEL, 0, 91, 27, 355, "Cancel");
		return;
	}
	add_command(0, COMMAND_MOVE, 0, 83 + race, 'm', 340, "\x04M\x01ove");
	add_command(1, COMMAND_STOP, 0, stop_icon(u), 's', 341, "\x04S\x01top");
	if (u->type == UNIT_MILITIA || u->type == UNIT_MILITIA + 1) return; // the original has nothing else for them
	if (!(unit_info(u)->basic + unit_info(u)->pierce)) return; // the flying machine only looks around
	add_command(2, COMMAND_ATTACK, 0, attack_icon(u), 'a', 342, "\x04""A\x01ttack");
	bool sappers = true;
	for (int k = 0; k < g->selected; k++) sappers &= is_sapper(g->unit[g->select[k]].type);
	if (sappers) { add_command(8, COMMAND_DEMOLISH, 0, 142 + race, 'd', 354, "\x04""D\x01""emolish"); return; }
	if (spell_commands(u)) return;
	if (!workers) {
		add_command(3, COMMAND_PATROL, 0, 178 + race, 'p', 352, "\x04P\x01""atrol");
		add_command(4, COMMAND_STAND, 0, 180 + race, 't', 351, "S\x04t\x01""and Ground");
		ground_command();
		return;
	}
	add_command(3, COMMAND_REPAIR, 0, 85, 'r', 343, "\x04R\x01""epair");
	if (empty) add_command(4, COMMAND_HARVEST, 0, 86, 'h', 344, "\x04H\x01""arvest");
	if (carrying) add_command(5, COMMAND_RETURN, 0, 89 + race, 'g', 349, "Return with \x04G\x01oods");
	if (g->selected != 1) return; // only one worker can build
	add_command(6, COMMAND_PAGE, 1, 87, 'b', 346, "\x04""B\x01uild Basic Structure");
	// the advanced buildings, the button only shows up if there is one to build
	if (sea && advanced_commands(false)) add_command(7, COMMAND_PAGE, 2, 88, 'v', 347, "Build Ad\x04v\x01""anced Structure");
}

static int hovered_command(void) {
	const int x = state.input.x - 9, y = state.input.y - 340;
	if (x < 0 || y < 0 || x % 56 >= 46 || y % 47 >= 38 || x / 56 > 2 || y / 47 > 2) return -1;
	const int slot = y / 47 * 3 + x / 56;
	return state.ui.command[slot].command ? slot : -1;
}

// the lowest line shows messages or the meaning of the button below the mouse
static void draw_status(void) {
	auto g = &state.game;
	const int slot = hovered_command();
	if (slot >= 0) {
		const command_t *c = &state.ui.command[slot];
		draw_text((ids->font + 1), VIEW_X + 2, 465, c->text, TEXT_GAME);
		if (c->command != COMMAND_PLACE && c->command != COMMAND_TRAIN && c->command != COMMAND_UPGRADE && c->command != COMMAND_RESEARCH) return;
		const info_t *type = c->command == COMMAND_RESEARCH ? &RESEARCH[c->arg] : info(c->arg);
		const int amounts[3] = { type->gold, type->lumber, type->oil };
		for (int i = 0, x = VIEW_X + 220; i < 3; i++) {
			if (!amounts[i]) continue;
			char text[16];
			SDL_snprintf(text, sizeof(text), "%d", amounts[i]);
			draw_frame(RES_RESOURCES, i, x, 465);
			draw_text((ids->font + 1), x + 17, 465, text, TEXT_GAME);
			x += 80;
		}
	} else if (g->message_ticks) draw_text((ids->font + 1), VIEW_X + 2, 465, g->message, TEXT_GAME);
	else if (g->targeting) draw_text((ids->font + 1), VIEW_X + 2, 465, localized(STR_MESSAGES, 67, "Select a target"), TEXT_GAME);
	else if (g->place) draw_text((ids->font + 1), VIEW_X + 2, 465, localized(STR_MESSAGES, 68, "Select a position"), TEXT_GAME);
	if (g->typing && !g->dialog) {
		char line[64];
		SDL_snprintf(line, sizeof(line), "%s %s_", localized(STR_STATUS, 1, "Message:"), g->typed);
		draw_text((ids->font + 1), VIEW_X + 4, VIEW_Y + VIEW_H - 18, line, TEXT_GAME);
	}
}

// is this what the first selected unit is doing?
static bool is_active(const command_t *c) {
	const unit_t *u = &state.game.unit[state.game.select[0]];
	switch (c->command) {
		case COMMAND_STOP: return u->order == ORDER_STOP;
		case COMMAND_MOVE: return u->order == ORDER_MOVE;
		case COMMAND_ATTACK: return u->order == ORDER_ATTACK || u->order == ORDER_WALL;
		case COMMAND_DEMOLISH: return u->order == ORDER_DEMOLISH;
		case COMMAND_GROUND: return u->order == ORDER_GROUND;
		case COMMAND_PATROL: return u->order == ORDER_PATROL;
		case COMMAND_STAND: return u->order == ORDER_STAND;
		case COMMAND_REPAIR: return u->order == ORDER_REPAIR;
		case COMMAND_CAST: return u->order == ORDER_CAST && c->arg == u->spell;
		case COMMAND_HARVEST: case COMMAND_RETURN: return u->order == ORDER_HARVEST || u->order == ORDER_RETURN || u->order == ORDER_DEPOT;
		default: return false;
	}
}

// the layout of a dialog of the full version, 0 for all others
static int dialog_layout(const int dialog) {
	if (!ids->full) return 0;
	switch (dialog) {
		case DIALOG_HELP: return REZ_LAYOUT_HELP;
		case DIALOG_OPTIONS: return REZ_LAYOUT_OPTIONS;
		case DIALOG_SOUND: return REZ_LAYOUT_SOUND;
		case DIALOG_SPEED: return REZ_LAYOUT_SPEED;
		case DIALOG_PREFS: return REZ_LAYOUT_PREFS;
		case DIALOG_TIPS: return REZ_LAYOUT_TIPS;
		case DIALOG_KEYS: return REZ_LAYOUT_KEYS;
		case DIALOG_VICTORY: return REZ_LAYOUT_VICTORY;
		case DIALOG_DEFEAT: return REZ_LAYOUT_DEFEAT;
		case DIALOG_ALLIES: return REZ_LAYOUT_ALLIES;
		case DIALOG_ADDRESSEES: return REZ_LAYOUT_ADDRESSEES;
		default: return 0;
	}
}

// the position of a record of a layout on the screen
static SDL_Rect layout_rect(const int layout, const int record) {
	const blob_t b = res(ARC_REZ, layout);
	const size_t p = (size_t)record * 72;
	return (SDL_Rect){ (record ? rds16(b, 4) : 0) + rds16(b, p + 4), (record ? rds16(b, 6) : 0) + rds16(b, p + 6), rds16(b, p + 12), rds16(b, p + 14) };
}

static void dialog_text(const int layout, const int record, const int font, const char *text, const int align) {
	const SDL_Rect r = layout_rect(layout, record);
	draw_text(font, r.x + (align > 0 ? r.w - text_width(font, text) : align ? 0 : (r.w - text_width(font, text)) / 2), r.y + 1, text, TEXT_GAME);
}

static void draw_controls(const int race) {
	for (int i = 0; i < state.ui.controls; i++) {
		const control_t *c = &state.ui.control[i];
		if (c->kind == CONTROL_SLIDER) {
			draw_widget(race, WIDGET_TRACK, c->x, c->y);
			draw_widget(race, c->enabled ? WIDGET_LEFT : WIDGET_LEFT - 1, c->x, c->y);
			draw_widget(race, c->enabled ? WIDGET_RIGHT : WIDGET_RIGHT - 1, c->x + c->w - 20, c->y);
			draw_widget(race, WIDGET_KNOB, c->x + 20 + *c->value * (c->w - 57) / SLIDER_MAX, c->y + 1);
			continue;
		}
		const bool on = c->kind == CONTROL_RADIO ? *c->value == c->set : *c->value;
		const int frame = c->kind == CONTROL_RADIO ? (on ? WIDGET_RADIO_ON : WIDGET_RADIO) : (on ? WIDGET_CHECKED : WIDGET_CHECK);
		draw_widget(race, c->enabled ? frame : WIDGET_CHECK - 1, c->x, c->y);
		draw_text(ids->font + 1, c->x + 24, c->y + 4, c->text, TEXT_GAME);
	}
}

static void draw_saves(void);
static void draw_box(int x, int y, int w, int h);

static void draw_dialog(void) {
	if (state.game.dialog == DIALOG_SAVE || state.game.dialog == DIALOG_LOAD) { draw_saves(); return; }
	auto g = &state.game;
	const int race = g->race, layout = dialog_layout(g->dialog), small = ids->font + 1;
	const SDL_Rect r = layout ? layout_rect(layout, 0) : (SDL_Rect){ VIEW_X + (VIEW_W - 256) / 2, VIEW_Y + (VIEW_H - 288) / 2, 256, 288 };
	if (r.h == 128) draw_box(r.x, r.y, r.w, r.h);
	else if (r.h == 224) { // there is no picture with this height, the ends of the usual one are put together
		set_clip(r.x, r.y, r.w, r.h / 2); draw_image(ARC_REZ, REZ_DIALOG + race, r.x, r.y);
		set_clip(r.x, r.y + r.h / 2, r.w, r.h / 2); draw_image(ARC_REZ, REZ_DIALOG + race, r.x, r.y + r.h - 288);
		set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
	}
	else draw_image(ARC_REZ, (r.w == 352 ? REZ_KEYS : r.w == 288 ? REZ_DIALOG + 2 : REZ_DIALOG) + race, r.x, r.y);

	const char *lines[3] = {};
	switch (g->dialog) {
		case DIALOG_MENU: lines[0] = game_text(STR_GAME_MENU, 8); break;
		case DIALOG_END: lines[0] = game_text(STR_END_MENU, 8); break;
		case DIALOG_ASK: for (int i = 0; i < 3; i++) lines[i] = game_text(g->question, 3 + i); break;
		case DIALOG_VICTORY: for (int i = 0; layout && i < 2; i++) dialog_text(layout, 3 + i, ids->font, game_text(STR_VICTORY, 3 + i), 0); if (!layout) lines[0] = "You are victorious!"; break;
		case DIALOG_DEFEAT: for (int i = 0; layout && i < 2; i++) dialog_text(layout, 2 + i, ids->font, game_text(STR_DEFEAT, 2 + i), 0); if (!layout) lines[0] = "You failed!"; break;
		case DIALOG_OBJECTIVES:
			lines[0] = game_text(STR_OBJECTIVES, 2); lines[1] = game_text(STR_OBJECTIVES, 3);
			draw_wrapped(small, TEXT_GAME, r.x + 16, r.y + 80, 224, 18, state.net.custom || state.net.active ? phrase(PHRASE_DEFEAT_ALL) : game_text(ids->missions, ids->objectives + state.mission * 2 + race));
			break;
		case DIALOG_HELP: dialog_text(layout, 4, ids->font, game_text(STR_HELP, 4), 0); break;
		case DIALOG_OPTIONS: dialog_text(layout, 5, ids->font, game_text(STR_OPTIONS, 5), 0); break;
		case DIALOG_SOUND:
			dialog_text(layout, 10, small, game_text(STR_SOUND, 7), 0);
			for (int i = 0; i < 3; i++) {
				dialog_text(layout, 11 + i, small, game_text(STR_SOUND, 8 + i), -1);
				dialog_text(layout, 14 + i, ids->font + 2, game_text(STR_SOUND, 11 + i), -1);
				dialog_text(layout, 17 + i, ids->font + 2, game_text(STR_SOUND, 14 + i), 1);
			}
			break;
		case DIALOG_SPEED:
			dialog_text(layout, 6, small, game_text(STR_SPEED, 3), 0);
			for (int i = 0; i < 3; i++) {
				dialog_text(layout, 7 + i, small, game_text(STR_SPEED, 4 + i), -1);
				dialog_text(layout, 10 + i, ids->font + 2, game_text(STR_SPEED, 7 + i), -1);
				dialog_text(layout, 13 + i, ids->font + 2, game_text(STR_SPEED, 10 + i), 1);
			}
			break;
		case DIALOG_PREFS:
			dialog_text(layout, 12, ids->font, game_text(STR_PREFS, 12), 0);
			dialog_text(layout, 3, ids->font, game_text(STR_PREFS, 3), -1);
			dialog_text(layout, 6, ids->font, game_text(STR_PREFS, 6), -1);
			dialog_text(layout, 9, ids->font, game_text(STR_PREFS, 9), -1);
			break;
		case DIALOG_KEYS:
			dialog_text(layout, 4, ids->font, game_text(STR_KEYS_DIALOG, 4), 0);
			for (int i = 0; i < KEY_LINES; i++) dialog_text(layout, 5 + i, small, game_text(STR_KEYS, state.ui.page * KEY_LINES + i), -1);
			break;
		case DIALOG_ALLIES: case DIALOG_ADDRESSEES: {
			const bool allies = g->dialog == DIALOG_ALLIES;
			dialog_text(layout, allies ? 11 : 12, small, game_text(allies ? STR_ALLIES : STR_ADDRESSEES, allies ? 4 : 5), 0);
			for (int i = 0; i < state.choice.count; i++) { // every name has the color of its units
				const SDL_Rect box = layout_rect(layout, (allies ? 12 : 13) + i);
				fill_rect(box.x, box.y, box.w, box.h, DOTS[state.choice.slot[i]]);
				draw_rect(box.x, box.y, box.w, box.h, find_color(0, 0, 0));
			}
			break;
		}
		case DIALOG_TIPS: {
			dialog_text(layout, 5, ids->font, game_text(STR_TIPS_DIALOG, 4), 0);
			const SDL_Rect box = layout_rect(layout, 4);
			draw_wrapped(small, TEXT_GAME, box.x, box.y + 4, box.w, 17, game_text(STR_TIPS, state.settings.tip));
			break;
		}
	}
	for (int i = 0; i < 3; i++) {
		if (lines[i]) draw_text(ids->font, r.x + (r.w - text_width(ids->font, lines[i])) / 2, r.y + 12 + i * 24, lines[i], TEXT_GAME);
	}
	draw_controls(race);
	draw_buttons(race);
}

// In a match both windows of the full version for the other players are opened in the upper right corner.
enum { PANEL_X = 500, PANEL_W = 69, PANEL_H = 15 };
static int panel_below(void) {
	for (int i = 0; i < 2 && state.net.active && ids->full; i++) {
		if (state.input.y < PANEL_H && state.input.x >= PANEL_X + i * PANEL_W && state.input.x < PANEL_X + (i + 1) * PANEL_W) return i;
	}
	return -1;
}

// messages of the players, a message which is typed is shown below them
static void draw_chat(void) {
	const auto c = &state.chat;
	const int font = ids->font + 1, pitch = (int)rd8(res(ARC_MAIN, font), 7) + 2;
	set_clip(VIEW_X, VIEW_Y, VIEW_W, VIEW_H);
	for (int i = 0; i < CHAT_LINES && state.net.active; i++) {
		if (c->line[i].text[0] && SDL_GetTicks() < c->line[i].until) draw_text(font, VIEW_X + 10, VIEW_Y + 10 + i * pitch, c->line[i].text, TEXT_WHITE);
	}
	set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
	for (int i = 0; i < 2 && state.net.active && ids->full; i++) {
		const char *text = game_text(STR_PANEL, 1 + i);
		const bool over = !state.game.dialog && panel_below() == i;
		draw_text(font + 1, PANEL_X + i * PANEL_W + (PANEL_W - text_width(font + 1, text)) / 2, 3, text, over ? TEXT_WHITE : TEXT_GAME); // the smallest one
	}
}

// the others are waited for longer than usual
static bool is_waiting(void) { return state.net.active && state.net.waiting && SDL_GetTicks() - state.net.waiting > NET_PATIENCE; }
static int missing_players(void);

static void draw_waiting(void) {
	const auto n = &state.net;
	const int font = ids->font + 1, x = 256, y = 112;
	char line[400] = "";
	draw_box(x, y, 288, 256);
	draw_text(ids->font, x + 16, y + 12, localized(STR_WAITING, 1, "Waiting for player:"), TEXT_GAME);
	const int missing = missing_players();
	for (int k = 0; k < NET_PLAYERS; k++) {
		if (!(missing >> k & 1)) continue;
		if (line[0]) SDL_strlcat(line, ", ", sizeof(line));
		SDL_strlcat(line, state.game.names[k], sizeof(line));
	}
	draw_wrapped(font, TEXT_WHITE, x + 16, y + 40, 256, 16, n->host ? line : n->seats[0].name);
	draw_wrapped(font, TEXT_GAME, x + 16, y + 160, 256, 16, localized(STR_WAITING, 2, "Hold Ctrl-F1 to abandon the game"));
	if (n->host) draw_wrapped(font, TEXT_GAME, x + 16, y + 200, 256, 16, localized(STR_WAITING, 3, "Hold Alt-F2 to drop the players"));
}

static void draw_game(void) {
	auto g = &state.game;
	set_palette(res(ARC_MAIN, g->tiles));
	cycle_palette(SDL_GetTicks() / CYCLE_TIME);
	update_commands();
	draw_map();

	// the frame around the map, the pictures of both races follow each other
	const int race = g->race;
	draw_image(ARC_MAIN, ids->panel + 6 + race, 0, 0); // menu button
	draw_image(ARC_MAIN, ids->panel + 8 + race, 0, 24); // minimap
	for (int y = 160; y < 336; y += 144) { set_clip(0, y, VIEW_X, 336 - y); draw_image(ARC_MAIN, ids->panel + 10 + race, 0, y); }
	set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
	draw_image(ARC_MAIN, ids->panel + 10 + race, 0, 336); // command buttons
	draw_image(ARC_MAIN, ids->panel + race, VIEW_X, 0); // resources
	draw_image(ARC_MAIN, ids->panel + 4 + race, VIEW_X, VIEW_Y + VIEW_H); // status line
	draw_image(ARC_MAIN, ids->panel + 2 + race, VIEW_X + VIEW_W, 0); // right border
	draw_widget(race, 4, 24, 2);
	draw_text((ids->font + 1), 53, 5, phrase(PHRASE_MENU), TEXT_GAME);
	draw_minimap();

	const bool demo = state.demo.active; // without any numbers
	const int amounts[3] = { g->gold[g->player], g->lumber[g->player], g->oil[g->player] };
	for (int i = 0; i < 3 && !demo; i++) {
		char text[16];
		SDL_snprintf(text, sizeof(text), "%d", amounts[i]);
		draw_frame(RES_RESOURCES, i, 264 + i * 88, 1);
		draw_text((ids->font + 1), 282 + i * 88, 1, text, TEXT_GAME);
	}
	draw_info();
	for (int slot = 0; slot < COMMANDS_MAX; slot++) {
		const command_t *c = &state.ui.command[slot];
		if (!c->command) continue;
		const int x = 9 + (slot % 3) * 56, y = 340 + (slot / 3) * 47;
		draw_icon(c->icon, x, y);
		if (is_active(c)) draw_rect(x, y, 46, 38, find_color(0, 252, 0));
	}
	draw_status();

	draw_chat();
	if (g->dialog) draw_dialog();
	else if (is_waiting()) draw_waiting();
}

// add a button of a dialog, the positions of its layout are relative to the dialog itself
static void add_dialog_button(const int layout, const int record, const char *text, const int action) {
	const blob_t b = res(ARC_REZ, layout);
	const size_t p = (size_t)record * 72;
	add_button(rds16(b, 4) + rds16(b, p + 4), rds16(b, 6) + rds16(b, p + 6), rds16(b, p + 12), rds16(b, p + 14), text, action, true);
}

static void add_control(const int layout, const int record, const int kind, uint8_t *value, const int set, const char *text) {
	if (state.ui.controls >= CONTROLS_MAX) return;
	const SDL_Rect r = layout_rect(layout, record);
	state.ui.control[state.ui.controls++] = (control_t){ .kind = kind, .x = r.x, .y = r.y, .w = r.w, .value = value, .set = (uint8_t)set,
		.text = *text ? text + 1 : "", .key = *text ? SDL_tolower((uint8_t)text[0]) : 0, .enabled = value != nullptr };
}

// buttons, check boxes and sliders of the dialogs which are only known from the full version
static void add_options(const int dialog) {
	static uint8_t none; // there is no CD with audio tracks
	const int layout = dialog_layout(dialog);
	auto o = &state.settings;
	none = 0;
	switch (dialog) {
		case DIALOG_HELP:
			add_dialog_button(layout, 1, game_text(STR_HELP, 1), ACT_GAME_MENU);
			add_dialog_button(layout, 2, game_text(STR_HELP, 2), ACT_KEYS);
			add_dialog_button(layout, 3, game_text(STR_HELP, 3), ACT_TIPS);
			break;
		case DIALOG_OPTIONS:
			add_dialog_button(layout, 1, game_text(STR_OPTIONS, 1), ACT_GAME_MENU);
			for (int i = 0; i < 3; i++) add_dialog_button(layout, 2 + i, game_text(STR_OPTIONS, 2 + i), ACT_SOUND + i);
			break;
		case DIALOG_SOUND:
			add_dialog_button(layout, 1, game_text(STR_SOUND, 1), ACT_OK);
			add_dialog_button(layout, 2, game_text(STR_SOUND, 2), ACT_CANCEL);
			add_control(layout, 3, CONTROL_SLIDER, &o->music, 0, "");
			add_control(layout, 4, CONTROL_SLIDER, &o->sound, 0, "");
			add_control(layout, 5, CONTROL_SLIDER, &none, 0, "");
			add_control(layout, 6, CONTROL_CHECK, &none, 0, game_text(STR_SOUND, 3));
			add_control(layout, 7, CONTROL_CHECK, &o->speech, 0, game_text(STR_SOUND, 4));
			add_control(layout, 8, CONTROL_CHECK, &o->feedback, 0, game_text(STR_SOUND, 5));
			add_control(layout, 9, CONTROL_CHECK, &o->building, 0, game_text(STR_SOUND, 6));
			state.ui.control[2].enabled = state.ui.control[3].enabled = false;
			break;
		case DIALOG_SPEED:
			add_dialog_button(layout, 1, game_text(STR_SPEED, 1), ACT_OK);
			add_dialog_button(layout, 2, game_text(STR_SPEED, 2), ACT_CANCEL);
			add_control(layout, 3, CONTROL_SLIDER, &o->speed, 0, "");
			add_control(layout, 4, CONTROL_SLIDER, &o->mouse_scroll, 0, "");
			add_control(layout, 5, CONTROL_SLIDER, &o->key_scroll, 0, "");
			break;
		case DIALOG_PREFS:
			add_dialog_button(layout, 1, game_text(STR_PREFS, 1), ACT_OK);
			add_dialog_button(layout, 2, game_text(STR_PREFS, 2), ACT_CANCEL);
			add_control(layout, 4, CONTROL_RADIO, &o->war1_mouse, 0, game_text(STR_PREFS, 4));
			add_control(layout, 5, CONTROL_RADIO, &o->war1_mouse, 1, game_text(STR_PREFS, 5));
			add_control(layout, 7, CONTROL_RADIO, &o->fog, 1, game_text(STR_PREFS, 7));
			add_control(layout, 8, CONTROL_RADIO, &o->fog, 0, game_text(STR_PREFS, 8));
			add_control(layout, 10, CONTROL_RADIO, &o->terrain, 1, game_text(STR_PREFS, 10));
			add_control(layout, 11, CONTROL_RADIO, &o->terrain, 0, game_text(STR_PREFS, 11));
			break;
		case DIALOG_KEYS:
			add_dialog_button(layout, 1, game_text(STR_KEYS_DIALOG, 1), ACT_KEYS_CLOSE);
			add_dialog_button(layout, 2, game_text(STR_KEYS_DIALOG, 2), ACT_KEYS_BACK);
			add_dialog_button(layout, 3, game_text(STR_KEYS_DIALOG, 3), ACT_KEYS_NEXT);
			state.ui.button[1].enabled = state.ui.page > 0;
			state.ui.button[2].enabled = state.ui.page + 1 < key_pages();
			break;
		case DIALOG_TIPS:
			add_dialog_button(layout, 1, game_text(STR_TIPS_DIALOG, 1), ACT_OK);
			add_dialog_button(layout, 2, game_text(STR_TIPS_DIALOG, 2), ACT_NEXT_TIP);
			add_control(layout, 3, CONTROL_CHECK, &o->tips, 0, ""); // its text has no hotkey
			state.ui.control[0].text = game_text(STR_TIPS_DIALOG, 3);
			break;
		case DIALOG_ALLIES: case DIALOG_ADDRESSEES: { // one check box for each of the others who are still there
			const auto g = &state.game;
			auto c = &state.choice;
			const bool allies = dialog == DIALOG_ALLIES;
			static char texts[2][32]; // these have no hotkey
			c->count = 0;
			add_dialog_button(layout, 1, game_text(STR_QUESTION, 1), allies ? ACT_ALLIES : ACT_ADDRESSEES);
			add_dialog_button(layout, 2, game_text(STR_QUESTION, 2), ACT_RESUME);
			for (int i = 0; i < 2 && !allies; i++) {
				SDL_snprintf(texts[i], sizeof(texts[i]), "\x01%s", game_text(STR_ADDRESSEES, 3 + i));
				add_dialog_button(layout, 3 + i, texts[i], ACT_FRIENDS + i);
			}
			for (int k = 0; k < NET_PLAYERS; k++) {
				if (k == g->player || !((g->people & ~g->gone) >> k & 1)) continue;
				const int i = c->count++;
				c->slot[i] = (uint8_t)k;
				c->on[i] = (allies ? g->allied[g->player] : state.chat.mask) >> k & 1;
				add_control(layout, (allies ? 3 : 5) + i, CONTROL_CHECK, &c->on[i], 0, "");
				state.ui.control[state.ui.controls - 1].text = g->names[k];
			}
			if (!allies) break;
			c->shared = g->shared >> g->player & 1;
			add_control(layout, 10, CONTROL_CHECK, &c->shared, 0, "");
			state.ui.control[state.ui.controls - 1].text = game_text(STR_ALLIES, 3);
			break;
		}
	}
	state.ui.button[0].preferred = true;
}

static void open_dialog(const int dialog) {
	state.game.dialog = dialog;
	state.input.dragging = state.input.minimap = false;
	state.ui.count = state.ui.controls = 0;
	state.ui.pressed = state.ui.held = -1;
	if (dialog == DIALOG_SAVE || dialog == DIALOG_LOAD) {
		// their buttons are drawn like those of the multiplayer menus
	} else if (dialog_layout(dialog) && (dialog == DIALOG_VICTORY || dialog == DIALOG_DEFEAT)) {
		add_dialog_button(dialog_layout(dialog), 1, game_text(dialog == DIALOG_VICTORY ? STR_VICTORY : STR_DEFEAT, 1), ACT_FINISH);
		if (dialog == DIALOG_VICTORY) add_dialog_button(REZ_LAYOUT_VICTORY, 2, game_text(STR_VICTORY, 2), ACT_SAVE);
		if (state.net.active && state.ui.count > 1) state.ui.button[1].enabled = false;
	} else if (dialog_layout(dialog)) {
		add_options(dialog);
	} else if (dialog == DIALOG_OBJECTIVES) {
		add_button(VIEW_X + (VIEW_W - 224) / 2, VIEW_Y + (VIEW_H - 288) / 2 + 244, 224, 28, game_text(STR_OBJECTIVES, 1), ACT_RESUME, true);
	} else if (dialog == DIALOG_MENU) {
		add_dialog_button(ids->layout_game_menu, 1, game_text(STR_GAME_MENU, 1), ACT_RESUME);
		static const int actions[] = { ACT_SAVE, ACT_LOAD, ACT_OPTIONS, ACT_HELP, ACT_OBJECTIVES };
		for (int i = 0; i < 5; i++) add_dialog_button(ids->layout_game_menu, 2 + i, game_text(STR_GAME_MENU, 2 + i), ids->full ? actions[i] : ACT_NONE);
		for (int i = 1; state.net.active && state.net.host && i < 3; i++) state.ui.button[i].enabled = can_save_game(); // the others are told that only the host can do it
		add_dialog_button(ids->layout_game_menu, 7, game_text(STR_GAME_MENU, 7), ACT_END_MENU);
	} else if (dialog == DIALOG_END) {
		add_dialog_button(ids->layout_end_menu, 1, game_text(STR_END_MENU, 1), ACT_GAME_MENU);
		// three buttons share the same place: a mission starts again, a match goes back to the lobby, an own scenario to its settings
		const int kind = !ids->full ? 0 : state.net.active ? 1 : state.net.custom ? 2 : 0;
		add_dialog_button(ids->layout_end_menu, 2 + kind, game_text(STR_END_MENU, 2 + kind), (int[]){ ACT_ASK_RESTART, ACT_ASK_LOBBY, ACT_ASK_CUSTOM }[kind]);
		add_dialog_button(ids->layout_end_menu, 5, game_text(STR_END_MENU, 5), ACT_ASK_SURRENDER);
		add_dialog_button(ids->layout_end_menu, 6, game_text(STR_END_MENU, 6), ACT_ASK_QUIT);
		add_dialog_button(ids->layout_end_menu, 7, game_text(STR_END_MENU, 7), ACT_ASK_EXIT);
	} else if (dialog == DIALOG_ASK) {
		const int question = state.game.question;
		const int action = question == STR_ASK_RESTART ? ACT_RESTART : question == STR_ASK_SURRENDER ? ACT_SURRENDER :
			question == STR_ASK_LOBBY ? ACT_LOBBY : question == STR_ASK_CUSTOM ? ACT_CUSTOM : question == STR_ASK_QUIT ? ACT_QUIT : ACT_EXIT;
		add_dialog_button(ids->layout_ask, 1, game_text(question, 1), action);
		add_dialog_button(ids->layout_ask, 2, game_text(question, 2), state.ui.direct ? ACT_RESUME : ACT_END_MENU);
	} else {
		add_button(VIEW_X + (VIEW_W - 224) / 2, VIEW_Y + (VIEW_H - 288) / 2 + 244, 224, 28, phrase(PHRASE_OK), dialog == DIALOG_VICTORY || dialog == DIALOG_DEFEAT ? ACT_FINISH : ACT_QUIT, true);
	}
	// the way back has a border
	if (dialog == DIALOG_MENU || dialog == DIALOG_END) state.ui.button[0].preferred = true;
}

// ask before the scenario is ended
static void ask(const int question) {
	state.game.question = question;
	open_dialog(DIALOG_ASK);
}

static void draw_cursor(const int id) {
	const blob_t c = res(ARC_MAIN, id);
	const int w = (int)rd16(c, 4), h = (int)rd16(c, 6);
	if (w && h && (size_t)w * (size_t)h + 8 <= c.size) draw_pixels(c.data + 8, w, h, state.input.x - (int)rd16(c, 0), state.input.y - (int)rd16(c, 2), 0);
}

static int unit_at(int x, int y);

static void draw_stats(void);
static void draw_ending(void);
static void draw_credits(void);
static void draw_multiplayer(void);
static void draw_open_list(void);
static void draw_notice(void);
static void mp_click(bool down);
static void mp_key(SDL_Keycode key);
static void mp_text(const char *utf8);
static void click_saves(spot_t p);

static void draw_screen(void) {
	set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
	int cursor = ids->cursor + 1; // the menus use the hand of the orcs
	switch (state.ui.screen) {
		case SCREEN_VIDEO: draw_video(); return; // without a mouse cursor
		case SCREEN_TITLE:
			set_palette(res(ARC_MAIN, ids->title_pal));
			draw_image(ARC_MAIN, ids->title, 0, 0);
			return;
		case SCREEN_ACT: draw_act(); return;
		case SCREEN_NAME: case SCREEN_CONNECT: case SCREEN_ADDRESS: case SCREEN_GAMES: case SCREEN_SETUP: case SCREEN_CUSTOM: draw_multiplayer(); break;
		case SCREEN_LOAD:
			set_palette(res(ARC_REZ, REZ_MENU_PAL));
			draw_image(ARC_REZ, REZ_MENU, 0, 0);
			draw_saves();
			break;
		case SCREEN_MENU: case SCREEN_SINGLE: case SCREEN_CAMPAIGN:
			set_palette(res(ARC_REZ, REZ_MENU_PAL));
			draw_image(ARC_REZ, REZ_MENU, 0, 0);
			draw_buttons(1);
			if (ids->full) draw_text(ids->font + 1, 60, 459, phrase(PHRASE_VERSION), TEXT_WHITE);
			break;
		case SCREEN_STATS: draw_stats(); cursor = (ids->cursor + 13); break;
		case SCREEN_ENDING: draw_ending(); return;
		case SCREEN_CREDITS: draw_credits(); cursor = (ids->cursor + 13); break;
		case SCREEN_BRIEFING: draw_briefing(); cursor = (ids->cursor + 13); break;
		case SCREEN_GAME: {
			draw_game();
			if (state.demo.active) return; // without a mouse cursor
			cursor = ids->cursor + state.game.race;
			const bool map = state.input.x >= VIEW_X && state.input.y >= VIEW_Y && state.input.x < VIEW_X + VIEW_W && state.input.y < VIEW_Y + VIEW_H;
			if (state.game.dialog) break;
			const int under = map && !state.input.dragging ? unit_at(state.input.x, state.input.y) : -1;
			if (state.game.targeting) { // the color tells what is under the cursor
				const int owner = under >= 0 ? state.game.unit[under].owner : NEUTRAL;
				const int color = owner == NEUTRAL ? 0 : owner == state.game.player ? 2 : 1;
				cursor = (ids->cursor + 4) + color * 2 + state.game.race;
			} else if (under >= 0) cursor = (ids->cursor + 10);
			break;
		}
	}
	if (state.ui.screen >= SCREEN_NAME && state.ui.screen <= SCREEN_CUSTOM) draw_open_list();
	draw_notice();
	draw_cursor(cursor);
}

// catch the mouse while playing so that it stays at the border to scroll the map, menus and dialogs release it
static void update_mouse(void) {
	const bool grab = state.ui.screen == SCREEN_GAME && !state.demo.active && state.game.dialog == DIALOG_NONE && !state.core.paused;
	if (SDL_GetWindowRelativeMouseMode(state.video.window) == grab) return;
	if (!SDL_SetWindowRelativeMouseMode(state.video.window, grab)) return;
	if (grab) { state.input.inside = true; return; }
	if (state.core.paused) return;
	float x, y; // the system cursor continues at the position of our own cursor
	if (SDL_RenderCoordinatesToWindow(state.video.renderer, state.input.fx, state.input.fy, &x, &y)) SDL_WarpMouseInWindow(state.video.window, x, y);
}

// convert the picture and show it, new screens fade in
static void update_video(void) {
	uint32_t palette[256];
	const uint32_t fade = (uint32_t)(state.ui.screen == SCREEN_VIDEO ? FADE_TICKS : state.ui.fade);
	for (int i = 0; i < 256; i++) {
		const uint32_t c = state.video.palette[i];
		palette[i] = ((c >> 24) * fade / FADE_TICKS) << 24 | (((c >> 16) & 255) * fade / FADE_TICKS) << 16 | (((c >> 8) & 255) * fade / FADE_TICKS) << 8 | 255;
	}
	for (int i = 0; i < VIDEO_WIDTH * VIDEO_HEIGHT; i++) state.video.pixels[i] = palette[state.video.screen[i]];
	if (!SDL_UpdateTexture(state.video.texture, nullptr, state.video.pixels, VIDEO_WIDTH * sizeof(uint32_t))) fail("SDL_UpdateTexture() error: %s", SDL_GetError());
	if (!SDL_RenderClear(state.video.renderer)) fail("SDL_RenderClear() error: %s", SDL_GetError());
	if (!SDL_RenderTexture(state.video.renderer, state.video.texture, nullptr, nullptr)) fail("SDL_RenderTexture() error: %s", SDL_GetError());
	if (!SDL_RenderPresent(state.video.renderer)) fail("SDL_RenderPresent() error: %s", SDL_GetError());
}


// save what is shown as screen00.png and so on in the preferences directory, the next free number is used
static void save_screen(void) {
	char path[1100];
	if (!state.core.pref[0]) return;
	for (int i = 0; i < 1000; i++) {
		SDL_snprintf(path, sizeof(path), "%sscreen%02d.png", state.core.pref, i);
		if (SDL_GetPathInfo(path, nullptr)) continue;
		SDL_Surface *surface = SDL_CreateSurfaceFrom(VIDEO_WIDTH, VIDEO_HEIGHT, SDL_PIXELFORMAT_RGBA8888, state.video.pixels, VIDEO_WIDTH * sizeof(uint32_t));
		if (!surface || !SDL_SavePNG(surface, path)) SDL_Log("The screenshot could not be saved: %s", SDL_GetError());
		SDL_DestroySurface(surface);
		return;
	}
}


//==[[ Input Routines ]]================================================================================================

// center the view on a position of the minimap
static void click_minimap(void) {
	const int side = state.game.width > state.game.height ? state.game.width : state.game.height;
	move_camera((state.input.x - MINI_X) * side * TILE / MINI_SIZE - VIEW_W / 2, (state.input.y - MINI_Y) * side * TILE / MINI_SIZE - VIEW_H / 2);
}

static void set_mouse(const float x, const float y) {
	state.input.fx = SDL_clamp(x, 0.0f, VIDEO_WIDTH - 1.0f);
	state.input.fy = SDL_clamp(y, 0.0f, VIDEO_HEIGHT - 1.0f);
	state.input.x = (int)state.input.fx;
	state.input.y = (int)state.input.fy;
	state.input.inside = true;
	state.demo.idle = 0;
	if (state.ui.screen == SCREEN_GAME && state.input.minimap) click_minimap();
}

// return the unit at a position of the screen or -1
static int unit_at(const int sx, const int sy) {
	const auto g = &state.game;
	const int x = sx - VIEW_X + g->cam_x, y = sy - VIEW_Y + g->cam_y;
	int found = -1;
	for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i];
		if (!is_shown(u) || u->dying || u->type == UNIT_CIRCLE) continue;
		const int size = unit_info(u)->box * TILE, grow = (size - unit_info(u)->size * TILE) / 2;
		const int left = u->x * TILE + u->ox - grow, top = u->y * TILE + u->oy - grow;
		if (x >= left && y >= top && x < left + size && y < top + size && (found < 0 || (is_flyer(u->type) != is_flyer(g->unit[found].type) ? is_flyer(u->type) : !is_building(u->type) && (is_building(g->unit[found].type) || depth(u) >= depth(&g->unit[found]))))) found = i;
	}
	return found;
}

static void issue_selected(int kind, int arg, int x, int y, int target);

static void show_unit(const int i) {
	fixed_t x, y;
	unit_center(&state.game.unit[i], &x, &y);
	move_camera(pixel(x) - VIEW_W / 2, pixel(y) - VIEW_H / 2);
}

static void set_selection(const int *list, const int count) {
	auto g = &state.game;
	g->page = 0; g->place = 0; g->targeting = 0;
	g->selected = count;
	for (int k = 0; k < count; k++) g->select[k] = list[k];
}

// the group of a selection replaces the oldest one
static void remember_group(const int *list, const int count) {
	int best = 0;
	for (int k = 0; k < count; k++) forget_group(list[k]);
	for (int n = 0; n < GROUPS_MAX; n++) {
		bool empty = true;
		for (int k = 0; k < SELECT_MAX; k++) empty &= !state.group[n].unit[k];
		if (empty) state.group[n].age = 0;
		if (state.group[n].age < state.group[best].age) best = n;
	}
	memset(state.group[best].unit, 0, sizeof(state.group[best].unit));
	for (int k = 0; k < count; k++) state.group[best].unit[k] = list[k] + 1;
	state.group[best].age = ++state.group_age;
}

// select the last group of a unit, false if it has none
static bool recall_group(const int unit) {
	const auto g = &state.game;
	for (int n = 0; n < GROUPS_MAX; n++) {
		int list[SELECT_MAX], count = 0;
		bool found = false;
		for (int k = 0; k < SELECT_MAX; k++) {
			const int i = state.group[n].unit[k] - 1;
			if (i < 0) continue;
			found |= i == unit;
			const unit_t *u = &g->unit[i];
			if (u->used && !u->dying && !u->hidden && u->owner == g->player) list[count++] = i;
		}
		if (!found || !count) continue;
		set_selection(list, count);
		state.group[n].age = ++state.group_age;
		return true;
	}
	return false;
}

// Select the units inside of a rectangle, or one if it is only a point. Own units are preferred, everything else is
// selected alone. With shift units are added or removed, with alt the last group of a unit is selected. Nothing happens
// if there is nothing. Returns true if somebody may answer.
static bool select_area(const int x1, const int y1, const int x2, const int y2, const bool shift, const bool alt) {
	const auto g = &state.game;
	const bool single = abs(x2 - x1) <= 3 && abs(y2 - y1) <= 3;
	const int point = single ? unit_at(x2, y2) : -1;
	int list[SELECT_MAX], count = 0, other = -1;
	bool removed = false;
	for (int k = 0; shift && k < g->selected; k++) {
		if (g->select[k] == point) removed = true;
		else if (g->unit[g->select[k]].owner == g->player) list[count++] = g->select[k];
	}
	const bool house = count && is_building(g->unit[list[0]].type); // buildings do not belong to a group
	const int left = SDL_min(x1, x2) - VIEW_X + g->cam_x, right = SDL_max(x1, x2) - VIEW_X + g->cam_x;
	const int top = SDL_min(y1, y2) - VIEW_Y + g->cam_y, bottom = SDL_max(y1, y2) - VIEW_Y + g->cam_y;
	for (int i = 0; i < g->units && count < SELECT_MAX && !removed; i++) {
		const unit_t *u = &g->unit[i];
		if (single) { if (i != point) continue; }
		else {
			if (!is_shown(u) || u->dying || u->type == UNIT_CIRCLE) continue;
			const int size = unit_info(u)->box * TILE, grow = (size - unit_info(u)->size * TILE) / 2;
			const int x = u->x * TILE + u->ox - grow, y = u->y * TILE + u->oy - grow;
			if (x > right || y > bottom || x + size <= left || y + size <= top || (shift && is_selected(i))) continue;
		}
		if (u->owner != g->player || is_building(u->type) || house) other = i;
		else list[count++] = i;
	}
	if (!count && !removed && other >= 0) list[count++] = other;
	if (!count && !removed) return false;
	if (count == 1 && alt && recall_group(list[0])) return true;
	if (count > 1) remember_group(list, count);
	set_selection(list, count);
	return !removed;
}

// the left button on a portrait of the info box, false if there is none
static bool click_portrait(const int x, const int y, const bool shift) {
	const auto g = &state.game;
	for (int slot = 0; slot < SELECT_MAX; slot++) {
		const spot_t p = portrait_place(slot);
		const int i = portrait_unit(slot);
		if (i < 0 || x < p.x || y < p.y || x >= p.x + p.w || y >= p.y + p.h) continue;
		if (g->selected > 1) {
			int list[SELECT_MAX], count = 0;
			for (int k = 0; k < g->selected; k++) if ((g->select[k] == i) != shift) list[count++] = g->select[k];
			set_selection(list, count);
		} else if (slot) issue_selected(DO_UNLOAD, 0, 0, 0, i);
		else show_unit(i);
		return true;
	}
	return false;
}

// everybody who fights but workers, sappers and magicians
static bool can_patrol(const int type) {
	return !is_building(type) && info(type)->basic + info(type)->pierce && !is_worker(type) && !is_sapper(type) && type != UNIT_MAGE && type != UNIT_DEATH_KNIGHT;
}

// give a command of the player to one of the units
static bool has_weapon(const unit_t *u) { return unit_info(u)->basic + unit_info(u)->pierce != 0; }

static bool is_own_platform(const unit_t *u, const unit_t *t) { return t && is_platform(t->type) && t->owner == u->owner && !t->built && is_tanker(u->type); }

// what a simple click with the right button means for a unit
static int smart_command(const unit_t *u, const int x, const int y, const int target, const int wall) {
	const unit_t *t = target >= 0 ? &state.game.unit[target] : nullptr;
	const bool enemy = t && are_enemies(u, t), own = t && t->owner == u->owner;
	if (is_sapper(u->type) && !t) return COMMAND_MOVE;
	if (is_sapper(u->type) && enemy && !is_flyer(t->type)) return COMMAND_DEMOLISH;
	if (wall && wall != side_of(u->owner) + 1) return COMMAND_ATTACK;
	if (enemy && has_weapon(u)) return COMMAND_ATTACK;
	if (is_own_platform(u, t)) return COMMAND_HARVEST;
	if (own && u->carry == CARRY_OIL && (is_shipyard(t->type) || is_refinery(t->type))) return COMMAND_RETURN;
	if (is_worker(u->type) && ((t && t->type == UNIT_MINE) || is_tree(x, y))) return COMMAND_HARVEST;
	if (own && is_worker(u->type) && u->carry && (is_hall(t->type) || is_mill(t->type))) return COMMAND_RETURN;
	if (own && is_building(t->type) && can_repair(u, target)) return COMMAND_REPAIR;
	return COMMAND_MOVE;
}

// a command for a place or a unit, whoever cannot follow it just goes there
static void order_unit(const int i, int command, const int x, const int y, const int target) {
	auto g = &state.game;
	unit_t *u = &g->unit[i];
	const unit_t *t = target >= 0 ? &g->unit[target] : nullptr;
	const int wall = !t && knows(u->owner, y * g->width + x) ? wall_at(x, y) : 0;
	if (command == COMMAND_SMART) {
		if (t && t->owner == u->owner && is_transport(t->type) && !is_naval(u->type) && !is_flyer(u->type)) { set_order(u, ORDER_BOARD, x, y, target); return; }
		command = smart_command(u, x, y, target, wall);
	}
	switch (command) {
		case COMMAND_DEMOLISH: {
			const bool aimed = t && !is_flyer(t->type) && !is_inert(t->type);
			if (is_sapper(u->type)) set_order(u, ORDER_DEMOLISH, aimed ? -1 : x, aimed ? -1 : y, aimed ? target : -1);
			return;
		}
		case COMMAND_PATROL:
			if (!can_patrol(u->type)) return;
			set_order(u, ORDER_PATROL, x, y, -1);
			u->from_x = u->x; u->from_y = u->y;
			return;
		case COMMAND_GROUND: // the others do not take part
			if (unit_info(u)->flags & FLAG_GROUND) set_order(u, ORDER_GROUND, x, y, -1);
			return;
		case COMMAND_REPAIR: // everything else is only a place to go to
			if (can_repair(u, target)) set_order(u, ORDER_REPAIR, x, y, target);
			else if (is_worker(u->type)) set_order(u, ORDER_MOVE, x, y, -1);
			return;
		case COMMAND_ATTACK:
			if (wall) { set_order(u, ORDER_WALL, x, y, -1); return; }
			if (t && !is_inert(t->type)) { set_order(u, ORDER_ATTACK, x, y, target); return; }
			break;
		case COMMAND_HARVEST: {
			const bool mine = is_own_platform(u, t) || (is_worker(u->type) && t && t->type == UNIT_MINE);
			if (!mine && !(is_worker(u->type) && is_tree(x, y))) break;
			u->carry = 0; u->mine = (int16_t)(mine ? target : -1);
			set_order(u, ORDER_HARVEST, x, y, mine ? target : -1);
			return;
		}
		case COMMAND_RETURN:
			if (u->carry) { set_order(u, ORDER_RETURN, x, y, -1); return; }
			break;
	}
	const bool follow = command == COMMAND_MOVE && t && t->owner == u->owner && !is_building(t->type) && !is_inert(t->type);
	set_order(u, ORDER_MOVE, x, y, follow ? target : -1);
}

// Units which are close to each other keep their formation on the way to a place outside of their group: everybody goes
// as far as the center of the group. The two directions do not depend on each other.
typedef struct formation_t { bool wide, high; int dx, dy; } formation_t;

static formation_t find_formation(const action_t *a, const int x, const int y) {
	const auto g = &state.game;
	int n = 0, sum_x = 0, sum_y = 0, left = INT32_MAX, right = 0, top = INT32_MAX, bottom = 0;
	for (int k = 0; k < a->count && k < SELECT_MAX; k++) {
		const unit_t *u = a->unit[k] < g->units ? &g->unit[a->unit[k]] : nullptr;
		if (!u || !u->used || u->dying || u->hidden || u->owner != a->player || is_building(u->type)) continue;
		n++; sum_x += u->x; sum_y += u->y;
		left = SDL_min(left, u->x); right = SDL_max(right, u->x); top = SDL_min(top, u->y); bottom = SDL_max(bottom, u->y);
	}
	if (!n || (x >= left && x <= right && y >= top && y <= bottom) || wall_at(x, y)) return (formation_t){}; // they gather
	return (formation_t){ .wide = right - left <= FORMATION_MAX, .high = bottom - top <= FORMATION_MAX, .dx = x - sum_x / n, .dy = y - sum_y / n };
}

// the orders for a unit or a tree are the same for everybody
static void keep_formation(unit_t *u, const formation_t *f, const int x, const int y) {
	if ((u->order != ORDER_MOVE && u->order != ORDER_PATROL && u->order != ORDER_GROUND) || u->target >= 0 || u->tx != x || u->ty != y) return;
	if (f->wide) u->tx = (int16_t)clampi(u->x + f->dx, 0, state.game.width - 1);
	if (f->high) u->ty = (int16_t)clampi(u->y + f->dy, 0, state.game.height - 1);
}

// apply an order, it may come from another computer and everything of it is checked
// a player of a match chooses the allies and if a victory is shared with them, soldiers let go of new friends
static void set_allies(const int player, const int mask, const bool shared) {
	auto g = &state.game;
	if (!is_human(player)) return;
	const int bit = 1 << player;
	g->allied[player] = (uint8_t)(mask & g->people & ~bit);
	g->shared = (uint8_t)(shared ? g->shared | bit : g->shared & ~bit);
	for (int i = 0; i < g->units; i++) {
		unit_t *u = &g->unit[i];
		if (u->used && !u->dying && u->owner == player && u->order == ORDER_ATTACK && u->target >= 0 && (g->allied[player] >> g->unit[u->target].owner & 1)) halt(u);
	}
}

// The cheats which also work in a match if the host allows them, those without a flag take effect once.
static const struct { const char *text; int flag; bool single; } CHEATS[] = {
	{ "it is a good day to die", CHEAT_GOD, false }, { "make it so", CHEAT_BUILD, false }, { "hatchet", CHEAT_HATCHET, false }, { "on screen", CHEAT_SIGHT, false }, { "never a winner", CHEAT_NEVER, true },
	{ "disco", CHEAT_DISCO, false }, { "every little thing she does", CHEAT_MAGIC, false }, { "glittering prizes", 0, false }, { "valdez", 0, false },
	{ "deck me out", 0, false },
};

static int find_cheat(const char *text) {
	for (int i = 0; i < (int)SDL_arraysize(CHEATS); i++) if (!SDL_strcasecmp(text, CHEATS[i].text) && !(CHEATS[i].single && state.net.active)) return i;
	return -1;
}

// All weapons, shields and armor, and what the rangers or berserkers can learn. As in the original this neither includes
// the paladins and ogre-magi nor replaces the archers which are there already.
static void learn_upgrades(const int owner) {
	auto g = &state.game;
	const int side = side_of(owner) & 1;
	for (int k = 0; k < (int)SDL_arraysize(RESEARCHES); k++) {
		const research_t *r = &RESEARCHES[k];
		if (r->house == UNIT_CHURCH || r->house == UNIT_MAGE_TOWER) continue;
		for (int n = 0; n < r->steps; n++) g->researched[owner] |= 1ull << (r->id[side] + n);
	}
}

// all computers of a match do this in the same turn, the cheat counts for everybody
static void apply_cheat(const int player, const int number) {
	auto g = &state.game;
	if (number >= (int)SDL_arraysize(CHEATS) || (state.net.active && (!state.net.cheats || CHEATS[number].single))) return;
	const int flag = CHEATS[number].flag;
	g->cheats ^= flag;
	for (int i = 0; i < PLAYERS; i++) if (flag == CHEAT_MAGIC && (g->cheats & flag) && is_human(i)) g->spells[i] = UINT32_MAX; // and they know all spells
	for (int i = 0; !flag && i < PLAYERS; i++) {
		if (!is_human(i) && !g->computer[i].active) continue; // the computers get the first one too
		if (!SDL_strcasecmp(CHEATS[number].text, "deck me out")) { if (is_human(i)) learn_upgrades(i); }
		else if (!SDL_strcasecmp(CHEATS[number].text, "valdez")) { if (is_human(i)) g->oil[i] += 5000; }
		else { g->gold[i] += 10000; g->lumber[i] += 5000; g->oil[i] += 5000; }
	}
	g->cheated = true;
	update_sight();
	const char *text = !flag || (g->cheats & flag) ? localized(STR_MESSAGES, 77, "Cheat enabled!") : localized(STR_MESSAGES, 78, "Cheat disabled!");
	char line[96];
	SDL_snprintf(line, sizeof(line), "%s - %s", g->names[player % NET_PLAYERS], text);
	message(state.net.active ? line : text);
}

static void execute(const action_t *a) {
	auto g = &state.game;
	if (a->kind == DO_QUIT) {
		for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == a->player) { if (!g->unit[i].dying) count_loss(&g->unit[i], -1); remove_unit(i); }
		if (!is_human(a->player) || (g->gone >> a->player & 1)) return;
		g->gone |= (uint8_t)(1 << a->player);
		if (a->player != g->player && !(g->fallen >> a->player & 1)) tell_player(a->player, a->arg ? 62 : 61, a->arg ? "Player %s has been thrown out." : "Player %s has left the game.");
		return;
	}
	if (a->kind == DO_CHEAT) { apply_cheat(a->player, a->arg); return; }
	if (a->kind == DO_ALLY) { set_allies(a->player, a->arg, a->target != 0); return; }
	const formation_t formation = a->kind == DO_ORDER && a->target < 0 && a->x >= 0 && a->y >= 0 && on_map(a->x / TILE, a->y / TILE) ? find_formation(a, a->x / TILE, a->y / TILE) : (formation_t){};
	for (int k = 0; k < a->count && k < SELECT_MAX; k++) {
		const int i = a->unit[k];
		if (i >= g->units) continue;
		unit_t *u = &g->unit[i];
		if (!u->used || u->dying || u->hidden || u->owner != a->player || is_inert(u->type)) continue;
		const bool house = is_building(u->type);
		switch (a->kind) {
			case DO_ORDER: {
				const int x = a->x / TILE, y = a->y / TILE, target = a->target;
				if (house || i == target || a->x < 0 || a->y < 0 || !on_map(x, y)) break;
				if (target >= 0 && (target >= g->units || !g->unit[target].used)) break;
				order_unit(i, a->arg, x, y, target < 0 ? -1 : target);
				if (target < 0) keep_formation(u, &formation, x, y);
				break;
			}
			case DO_STOP: if (!house) set_order(u, ORDER_STOP, 0, 0, -1); break;
			case DO_STAND: if (can_patrol(u->type)) set_order(u, ORDER_STAND, 0, 0, -1); break;
			case DO_RETURN: if (!house && u->carry) set_order(u, ORDER_RETURN, 0, 0, -1); break;
			case DO_BUILD:
				if (!(is_platform(a->arg) ? is_tanker(u->type) : is_worker(u->type)) || !is_building(a->arg) || !info(a->arg) || !on_map(a->x, a->y) || !has_needed(a->player, a->arg) || (is_wall(a->arg) && !state.net.active)) break;
				u->build = a->arg;
				set_order(u, ORDER_BUILD, a->x, a->y, -1);
				break;
			case DO_TRAIN: if (house && a->arg < UNIT_TYPES && !is_building(a->arg) && info(a->arg) && has_needed(a->player, a->arg)) train_unit(i, a->arg); break;
			case DO_UPGRADE: if (house && is_building(a->arg) && info(a->arg) && has_needed(a->player, a->arg)) upgrade_building(i, a->arg); break;
			case DO_CAST: if (!house && a->arg < SPELLS && on_map(a->x / TILE, a->y / TILE) && a->target < g->units) order_cast(i, a->arg, a->x / TILE, a->y / TILE, a->target); break;
			case DO_RESEARCH: if (house && a->arg < UPGRADES) start_research(i, a->arg); break;
			case DO_CANCEL: if (house) cancel_building(i); break;
			case DO_UNLOAD: // everybody or only one
				if (!is_transport(u->type)) break;
				if (a->target < 0) unload(i);
				else if (a->target < g->units && is_aboard(a->target, i)) unload_unit(i, a->target);
				break;
		}
	}
}

// an order of the local player: it is executed at once or, in a match, by all computers in a later turn
static void issue(action_t a) {
	a.player = (uint8_t)state.game.player;
	if (!state.net.active) execute(&a);
	else if (state.net.outgoing < (int)SDL_arraysize(state.net.out)) state.net.out[state.net.outgoing++] = a;
}

// the same order for all selected units
static void issue_selected(const int kind, const int arg, const int x, const int y, const int target) {
	const auto g = &state.game;
	action_t a = { .kind = (uint8_t)kind, .arg = (uint8_t)arg, .x = (int16_t)x, .y = (int16_t)y, .target = (int16_t)target };
	for (int k = 0; k < g->selected && a.count < SELECT_MAX; k++) a.unit[a.count++] = (uint16_t)g->select[k];
	issue(a);
}

static void give_order(const int command, const int mx, const int my, const int target) {
	auto g = &state.game;
	if (!on_map(mx / TILE, my / TILE)) return;
	int speaker = -1;
	for (int k = 0; k < g->selected && speaker < 0; k++) {
		const unit_t *u = &g->unit[g->select[k]];
		if (u->owner == g->player && !is_building(u->type) && (g->select[k] != target || command == COMMAND_CAST)) speaker = g->select[k];
	}
	if (speaker < 0) return;
	if (command == COMMAND_CAST) issue_selected(DO_CAST, g->spell, mx, my, target);
	else issue_selected(DO_ORDER, command, mx, my, target);
	speak(&g->unit[speaker], SPEECH_ORDER);
	state.sound.unit = 0;
	if (target < 0) { g->mark_x = mx; g->mark_y = my; g->mark_ticks = MARK_TICKS; }
	else { g->target = target; g->target_ticks = 3 * FLASH_TICKS; }
}

static void run_command(const int slot) {
	auto g = &state.game;
	const command_t c = state.ui.command[slot];
	if (!c.command || !g->selected) return;
	unit_t *u = &g->unit[g->select[0]];
	switch (c.command) {
		case COMMAND_STOP: issue_selected(DO_STOP, 0, 0, 0, -1); break;
		case COMMAND_STAND: issue_selected(DO_STAND, 0, 0, 0, -1); break;
		case COMMAND_MOVE: case COMMAND_ATTACK: case COMMAND_HARVEST: case COMMAND_DEMOLISH: case COMMAND_PATROL: case COMMAND_REPAIR: case COMMAND_GROUND: g->targeting = c.command; break;
		case COMMAND_CAST:
			if (!(g->cheats & CHEAT_MAGIC) && u->mana < SPELL[c.arg].cost) { message(localized(STR_UNITS, 383, "Not enough mana to cast spell.")); break; }
			g->spell = c.arg;
			if (c.arg == SPELL_EYE) { issue_selected(DO_CAST, c.arg, u->x * TILE, u->y * TILE, -1); speak(u, SPEECH_ORDER); }
			else g->targeting = COMMAND_CAST;
			break;
		case COMMAND_RETURN:
			if (u->carry && find_depot(u, u->carry) < 0) message(localized(STR_UNITS, 384, "No place to deliver... cannot return."));
			else issue_selected(DO_RETURN, 0, 0, 0, -1);
			break;
		case COMMAND_PAGE: g->page = c.arg; break;
		case COMMAND_PLACE: if (can_pay(g->player, info(c.arg))) g->place = c.arg; break;
		case COMMAND_TRAIN: issue_selected(DO_TRAIN, c.arg, 0, 0, -1); break;
		case COMMAND_UPGRADE: issue_selected(DO_UPGRADE, c.arg, 0, 0, -1); break;
		case COMMAND_RESEARCH: issue_selected(DO_RESEARCH, c.arg, 0, 0, -1); break;
		case COMMAND_UNLOAD: issue_selected(DO_UNLOAD, 0, 0, 0, -1); break;
		case COMMAND_CANCEL:
			if (g->place) g->place = 0;
			else if (g->targeting) g->targeting = 0;
			else if (is_building(u->type)) issue_selected(DO_CANCEL, 0, 0, 0, -1);
			else g->page = 0;
			break;
	}
	update_commands();
}

static void game_button(const bool left, const bool down) {
	auto g = &state.game;
	auto in = &state.input;
	const int x = in->x, y = in->y;
	const bool map = x >= VIEW_X && y >= VIEW_Y && x < VIEW_X + VIEW_W && y < VIEW_Y + VIEW_H;
	const bool mini = x >= MINI_X && y >= MINI_Y && x < MINI_X + MINI_SIZE && y < MINI_Y + MINI_SIZE;
	const int side = g->width > g->height ? g->width : g->height;
	const int mx = mini ? (x - MINI_X) * side * TILE / MINI_SIZE : x - VIEW_X + g->cam_x;
	const int my = mini ? (y - MINI_Y) * side * TILE / MINI_SIZE : y - VIEW_Y + g->cam_y;
	if (left && !down) {
		const SDL_Keymod mod = SDL_GetModState();
		if (in->dragging && select_area(in->drag_x, in->drag_y, clampi(x, VIEW_X, VIEW_X + VIEW_W - 1), clampi(y, VIEW_Y, VIEW_Y + VIEW_H - 1), mod & SDL_KMOD_SHIFT, mod & SDL_KMOD_ALT)) sound_selection();
		in->dragging = in->minimap = false;
		return;
	}
	if (!down) return;
	if (!left) { // the right button cancels or gives an order
		if (g->place || g->targeting) g->place = g->targeting = 0;
		else if ((map || mini) && !state.settings.war1_mouse) give_order(COMMAND_SMART, mx, my, map ? unit_at(x, y) : -1);
		return;
	}
	if (x < VIEW_X && y < 24) { open_dialog(DIALOG_MENU); return; }
	if (panel_below() >= 0) { open_dialog(DIALOG_ALLIES + panel_below()); return; }
	update_commands();
	if (hovered_command() >= 0) { run_command(hovered_command()); return; }
	if (!map && !mini && click_portrait(x, y, SDL_GetModState() & SDL_KMOD_SHIFT)) return;
	if (g->targeting && (map || mini)) {
		give_order(g->targeting, mx, my, map ? unit_at(x, y) : -1);
		g->targeting = 0;
		return;
	}
	if (g->place && map) {
		if (!g->selected) { g->place = 0; return; }
		int px = mx / TILE, py = my / TILE;
		place_position(g->place, &px, &py);
		const int problem = check_site(g->place, px, py, g->select[0]);
		if (problem) { play_sound(SFX_PLACE_ERROR); tell_site(problem); return; }
		play_sound(SFX_PLACE);
		issue((action_t){ .kind = DO_BUILD, .arg = (uint8_t)g->place, .count = 1, .unit = { (uint16_t)g->select[0] }, .x = (int16_t)px, .y = (int16_t)py });
		g->place = 0; g->page = 0;
		return;
	}
	if (mini) { in->minimap = true; click_minimap(); }
	else if (map) { in->dragging = true; in->drag_x = x; in->drag_y = y; }
}

// set a slider to the position of the mouse
static void drag_slider(void) {
	if (state.ui.held < 0 || state.ui.held >= state.ui.controls) return;
	const control_t *c = &state.ui.control[state.ui.held];
	const int width = c->w - 57;
	*c->value = (uint8_t)clampi(((state.input.x - c->x - 28) * SLIDER_MAX + width / 2) / width, 0, SLIDER_MAX);
	apply_settings();
}

// check boxes react on the press of the button, sliders can be dragged
static bool control_button(const bool down) {
	if (!down) { const bool held = state.ui.held >= 0; state.ui.held = -1; return held; }
	const int x = state.input.x, y = state.input.y;
	for (int i = 0; i < state.ui.controls; i++) {
		const control_t *c = &state.ui.control[i];
		if (!c->enabled || x < c->x || y < c->y || x >= c->x + c->w || y >= c->y + 20) continue;
		if (c->kind == CONTROL_CHECK) *c->value = !*c->value;
		else if (c->kind == CONTROL_RADIO) *c->value = c->set;
		else if (x < c->x + 20) *c->value -= *c->value > 0;
		else if (x >= c->x + c->w - 20) *c->value += *c->value < SLIDER_MAX;
		else { state.ui.held = i; drag_slider(); }
		apply_settings();
		return true;
	}
	return false;
}

static bool control_key(const SDL_Keycode key) {
	for (int i = 0; i < state.ui.controls; i++) {
		const control_t *c = &state.ui.control[i];
		if (!c->enabled || !c->key || (SDL_Keycode)c->key != key) continue;
		if (c->kind == CONTROL_CHECK) *c->value = !*c->value;
		else *c->value = c->set;
		apply_settings();
		return true;
	}
	return false;
}

// is one of the windows for saving and loading shown
static bool saves_open(void) {
	return state.ui.screen == SCREEN_LOAD || (state.ui.screen == SCREEN_GAME && (state.game.dialog == DIALOG_SAVE || state.game.dialog == DIALOG_LOAD));
}

static void saves_key(SDL_Keycode key);

static void handle_button(const bool left, const bool down) {
	state.demo.idle = 0;
	if (state.demo.active) { if (down) end_demo(); return; }
	if (state.mp.notice[0] || (state.ui.screen >= SCREEN_NAME && state.ui.screen <= SCREEN_CUSTOM) || saves_open()) { if (left) mp_click(down); return; }
	switch (state.ui.screen) {
		case SCREEN_VIDEO: if (down) end_video(state.ui.video); return;
		case SCREEN_TITLE: if (down) open_menu(SCREEN_MENU); return;
		case SCREEN_ACT: if (down) end_act(); return;
		case SCREEN_STATS: if (down && !state.ui.count) { close_stats(); return; } break; // there is no space for the button with many players
		case SCREEN_ENDING: if (down) skip_ending(); return;
		case SCREEN_GAME:
			if (!state.game.dialog) { game_button(left, down); return; }
			if (left && control_button(down)) return;
			break;
	}
	if (!left) return;
	if (down) state.ui.pressed = hovered_button();
	else {
		const int i = hovered_button(), pressed = state.ui.pressed;
		state.ui.pressed = -1;
		if (i >= 0 && i == pressed) { play_wave(1, ARC_MAIN, SFX_CLICK); menu_action(state.ui.button[i].action); }
	}
}

static bool button_key(const SDL_Keycode key) {
	for (int i = 0; i < state.ui.count; i++) {
		if (state.ui.button[i].enabled && (SDL_Keycode)state.ui.button[i].key == key) { menu_action(state.ui.button[i].action); return true; }
	}
	return false;
}

// the cheats of the original game, typed as a message
static void enter_cheat(const char *text) {
	auto g = &state.game;
	const int number = find_cheat(text);
	if (number >= 0) { issue((action_t){ .kind = DO_CHEAT, .arg = (uint8_t)number }); return; }
	if (state.net.active) return; // the others are for a single player only
	// "tigerlily" allows to jump to any mission of the full version with "human 1" to "orc 14"
	if (!SDL_strcasecmp(text, "tigerlily") && ids->full) state.secrets |= SECRET_LEVELS;
	else if (!SDL_strcasecmp(text, "noglues") && ids->full) {
		state.secrets ^= SECRET_SKIP;
		g->cheated = true;
		if (!(state.secrets & SECRET_SKIP)) { message(localized(STR_MESSAGES, 78, "Cheat disabled!")); return; }
	}
	else if (!SDL_strcasecmp(text, "there can be only one") && ids->full) { g->cheated = true; open_ending(); return; } // the end of the campaign
	else if ((state.secrets & SECRET_LEVELS) && (!SDL_strncasecmp(text, "human ", 6) || !SDL_strncasecmp(text, "orc ", 4))) {
		const int race = SDL_tolower((uint8_t)text[0]) == 'o', mission = SDL_atoi(text + (race ? 4 : 6));
		if (mission < 1 || mission > MISSIONS) return;
		state.mission = mission - 1;
		open_mission(race);
		return;
	}
	else if (!SDL_strcasecmp(text, "showpath")) memset(g->explored, 1, sizeof(g->explored)); // the fog of war stays
	else if (!SDL_strcasecmp(text, "unite the clans")) { g->cheated = true; open_dialog(DIALOG_VICTORY); return; }
	else if (!SDL_strcasecmp(text, "you pitiful worm")) { g->cheated = true; open_dialog(DIALOG_DEFEAT); return; }
	else return;
	g->cheated = true;
	message(localized(STR_MESSAGES, 77, "Cheat enabled!"));
}

static void type_name(bool on);
static void send_chat(const char *text);

// Return opens and sends a message, escape discards it. In a match its characters arrive as text.
static void type_key(const SDL_Keycode key) {
	auto g = &state.game;
	const size_t length = SDL_strlen(g->typed);
	if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
		g->typing = false;
		if (state.net.active) type_name(false);
		if (state.net.active && !(state.net.cheats && find_cheat(g->typed) >= 0)) send_chat(g->typed); // everything else is said to the others
		else enter_cheat(g->typed);
	} else if (key == SDLK_ESCAPE) { g->typing = false; if (state.net.active) type_name(false); }
	else if (key == SDLK_BACKSPACE) { if (length) g->typed[length - 1] = 0; }
	else if (!state.net.active && key >= ' ' && key < 127 && length + 1 < sizeof(g->typed)) { g->typed[length] = (char)key; g->typed[length + 1] = 0; }
}

// only the full version has the windows for it, a match goes on meanwhile and belongs to the host
static bool can_save_game(void) { return ids->full && state.ui.screen == SCREEN_GAME && (!state.net.active || (state.net.host && !state.game.over)); }

// The hotkeys of the full version which do not belong to a button, true if there was one. Control and Alt are the same.
static bool hotkey(const SDL_Keycode key, const SDL_Keymod mod) {
	auto g = &state.game;
	if (key >= SDLK_F2 && key <= SDLK_F4) { // remember a place of the map or go there
		int *mark = state.mark[key - SDLK_F2];
		if (mod & SDL_KMOD_SHIFT) { mark[0] = g->cam_x; mark[1] = g->cam_y; }
		else move_camera(mark[0], mark[1]);
		return true;
	}
	const bool faster = key == SDLK_PLUS || key == SDLK_EQUALS || key == SDLK_KP_PLUS;
	if (faster || key == SDLK_MINUS || key == SDLK_KP_MINUS) {
		if (state.net.active) return true; // all players of a match have the same speed
		state.settings.speed = (uint8_t)clampi(state.settings.speed + (faster ? 1 : -1), 0, SLIDER_MAX);
		save_settings();
		return true;
	}
	if (!(mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT)) || key < SDLK_A || key > SDLK_Z) return false;
	switch (key) {
		case SDLK_H: menu_action(ACT_KEYS); state.ui.direct = true; break;
		case SDLK_O: menu_action(ACT_OPTIONS); break;
		case SDLK_T: menu_action(ACT_TIPS); break;
		case SDLK_M: case SDLK_S: menu_action(ACT_SOUND); break;
		case SDLK_Q: state.ui.direct = true; ask(STR_ASK_QUIT); break;
		case SDLK_R: state.ui.direct = true; menu_action(ACT_ASK_RESTART); break;
		case SDLK_X: state.ui.direct = true; ask(STR_ASK_EXIT); break;
		case SDLK_Z:
			if (g->selected) show_unit(g->select[0]);
			break;
	}
	return true;
}

static bool is_enter(const SDL_Keycode key) { return key == SDLK_RETURN || key == SDLK_KP_ENTER; }

// the action of escape in the windows of the game
static int escape_action(void) {
	switch (state.game.dialog) {
		case DIALOG_MENU: case DIALOG_OBJECTIVES: case DIALOG_ALLIES: case DIALOG_ADDRESSEES: return ACT_RESUME;
		case DIALOG_ASK: return state.ui.direct ? ACT_RESUME : ACT_END_MENU;
		case DIALOG_END: case DIALOG_HELP: case DIALOG_OPTIONS: return ACT_GAME_MENU;
		case DIALOG_KEYS: return ACT_KEYS_CLOSE;
		case DIALOG_SOUND: case DIALOG_SPEED: case DIALOG_PREFS: return ACT_CANCEL;
		case DIALOG_TIPS: return ACT_OK;
		default: return ACT_NONE;
	}
}

// the action of a key in the windows of the game, the other keys belong to their buttons
static int dialog_action(const SDL_Keycode key) {
	const int dialog = state.game.dialog;
	if (key == SDLK_ESCAPE) return escape_action();
	if (is_enter(key) && dialog == DIALOG_KEYS) return ACT_KEYS_CLOSE;
	if (is_enter(key) && (dialog == DIALOG_ALLIES || dialog == DIALOG_ADDRESSEES)) return dialog == DIALOG_ALLIES ? ACT_ALLIES : ACT_ADDRESSEES;
	if (is_enter(key) && (dialog == DIALOG_VICTORY || dialog == DIALOG_DEFEAT)) return ACT_FINISH;
	if (can_save_game() && key == SDLK_F11 && (dialog == DIALOG_MENU || dialog == DIALOG_VICTORY)) return ACT_SAVE;
	if (can_save_game() && key == SDLK_F12 && dialog == DIALOG_MENU) return ACT_LOAD;
	if (!ids->full) return ACT_NONE;
	if (dialog == DIALOG_OPTIONS && key >= SDLK_F7 && key <= SDLK_F9) return ACT_SOUND + (int)(key - SDLK_F7);
	if (dialog == DIALOG_MENU && key == SDLK_F5) return ACT_OPTIONS;
	if (dialog == DIALOG_MENU && key == SDLK_F1) return ACT_HELP;
	return ACT_NONE;
}

static void dialog_key(const SDL_Keycode key) {
	const int action = dialog_action(key);
	if (action) menu_action(action);
	else if (!control_key(key)) button_key(key);
}

// the keys of the full version while there is no window
static bool full_key(const SDL_Keycode key, const SDL_Keymod mod) {
	if (key == SDLK_F5) open_dialog(DIALOG_OPTIONS);
	else if (key == SDLK_F1) open_dialog(DIALOG_HELP);
	else if (key >= SDLK_F7 && key <= SDLK_F9) menu_action(ACT_SOUND + (int)(key - SDLK_F7));
	else if (key == SDLK_TAB) state.settings.terrain = !state.settings.terrain;
	else return hotkey(key, mod);
	return true;
}

static void throw_out(int players);

static void game_key(const SDL_Keycode key, const SDL_Keymod mod) {
	auto g = &state.game;
	if (is_waiting()) {
		if (key == SDLK_F1 && (mod & SDL_KMOD_CTRL)) { menu_action(ACT_QUIT); return; }
		if (key == SDLK_F2 && (mod & SDL_KMOD_ALT) && state.net.host) { throw_out(missing_players()); return; }
	}
	if (g->dialog) { dialog_key(key); return; }
	if (g->typing) { type_key(key); return; }
	if (is_enter(key)) { g->typing = true; g->typed[0] = 0; if (state.net.active) type_name(true); return; }
	if (key == SDLK_F10) { open_dialog(DIALOG_MENU); return; }
	if (can_save_game() && (key == SDLK_F11 || key == SDLK_F12)) { menu_action(key == SDLK_F11 ? ACT_SAVE : ACT_LOAD); return; }
	if (ids->full && full_key(key, mod)) return;
	update_commands();
	for (int slot = 0; slot < COMMANDS_MAX; slot++) {
		if (state.ui.command[slot].command && (SDL_Keycode)state.ui.command[slot].key == key) { run_command(slot); break; }
	}
}

static void handle_key(const SDL_Keycode key, const bool down, const bool repeat) {
	if (key == SDLK_UP) state.input.up = down;
	if (key == SDLK_DOWN) state.input.down = down;
	if (key == SDLK_LEFT) state.input.west = down;
	if (key == SDLK_RIGHT) state.input.east = down;
	const bool erase = key == SDLK_BACKSPACE && (state.game.typing || saves_open()); // held down to erase more
	if (!down || (repeat && !erase) || (key >= SDLK_LCTRL && key <= SDLK_RGUI)) return; // modifiers alone do nothing
	const SDL_Keymod mod = SDL_GetModState(), mute = SDL_KMOD_ALT | (ids->full && state.ui.screen == SCREEN_GAME ? 0 : SDL_KMOD_CTRL);
	if (key == SDLK_M && (mod & mute)) { state.music.mute = !state.music.mute; return; }
	if (key == SDLK_S && (mod & mute)) { state.sound.mute = !state.sound.mute; return; }
	state.demo.idle = 0;
	if (state.demo.active) { end_demo(); return; }
	if (state.mp.notice[0]) { mp_key(key); return; }
	if (saves_open()) { saves_key(key); return; }
	switch (state.ui.screen) {
		case SCREEN_VIDEO: end_video(state.ui.video); break;
		case SCREEN_NAME: case SCREEN_CONNECT: case SCREEN_ADDRESS: case SCREEN_GAMES: case SCREEN_SETUP: case SCREEN_CUSTOM: mp_key(key); break;
		case SCREEN_TITLE: open_menu(SCREEN_MENU); break;
		case SCREEN_ACT: end_act(); break;
		case SCREEN_STATS:
			if (is_enter(key) || key == SDLK_ESCAPE || key == SDLK_SPACE) close_stats();
			else button_key(key);
			break;
		case SCREEN_ENDING: skip_ending(); break;
		case SCREEN_CREDITS:
			if (is_enter(key) || key == SDLK_ESCAPE || key == SDLK_SPACE) open_menu(SCREEN_MENU);
			else button_key(key);
			break;
		case SCREEN_BRIEFING:
			if (key == SDLK_RETURN) menu_action(ACT_PLAY);
			else if (key == SDLK_ESCAPE) open_menu(SCREEN_CAMPAIGN);
			else button_key(key);
			break;
		case SCREEN_MENU: case SCREEN_SINGLE: case SCREEN_CAMPAIGN:
			if (key == SDLK_ESCAPE && state.ui.screen != SCREEN_MENU) menu_action(ACT_BACK);
			else button_key(key);
			break;
		case SCREEN_GAME: game_key(key, mod); break;
	}
}

//==[[ Multiplayer Routines ]]==========================================================================================

// Every computer simulates the whole game, only the orders of the players travel. The host collects those of one turn
// and sends them to everybody, a computer goes on when it has the orders of its current turn. Messages have their
// length in 4 bytes and a byte for the type, all numbers are little endian.
enum { MSG_HELLO, MSG_START, MSG_ORDERS, MSG_TURN, MSG_DESYNC, MSG_LOBBY, MSG_CHOICE, MSG_BYE, MSG_CHAT, MSG_RESUME, MSG_RETURN };
enum { SEAT_OPEN, SEAT_CLOSED, SEAT_TAKEN, SEAT_COMPUTER };
enum { BYE_FULL, BYE_VERSION, BYE_KICKED, BYE_CANCELLED };
enum { ACTION_SIZE = 4 + 6 + 2 * 9, START_HEADER = 8 + 8 + NET_PLAYERS * (1 + NET_NAME) + 2, RESUME_HEADER = 2 + NET_PLAYERS * NET_NAME };

typedef struct writer_t { uint8_t *data; size_t size, max; } writer_t;

static void put(writer_t *w, uint64_t value, const int bytes) {
	for (int i = 0; i < bytes && w->size < w->max; i++, value >>= 8) w->data[w->size++] = (uint8_t)value;
}

static void put_action(writer_t *w, const action_t *a) {
	put(w, a->kind, 1); put(w, a->player, 1); put(w, a->arg, 1); put(w, a->count, 1);
	put(w, (uint16_t)a->x, 2); put(w, (uint16_t)a->y, 2); put(w, (uint16_t)a->target, 2);
	for (int i = 0; i < 9; i++) put(w, a->unit[i], 2);
}

static action_t get_action(const blob_t b, const size_t p) {
	action_t a = { .kind = (uint8_t)rd8(b, p), .player = (uint8_t)rd8(b, p + 1), .arg = (uint8_t)rd8(b, p + 2), .count = (uint8_t)rd8(b, p + 3),
		.x = (int16_t)rd16(b, p + 4), .y = (int16_t)rd16(b, p + 6), .target = (int16_t)rd16(b, p + 8) };
	for (int i = 0; i < 9; i++) a.unit[i] = (uint16_t)rd16(b, p + 10 + (size_t)i * 2);
	return a;
}

static void net_close(void) {
	auto n = &state.net;
	for (int i = 0; i < NET_PLAYERS; i++) {
		if (n->peer[i].socket) { NET_WaitUntilStreamSocketDrained(n->peer[i].socket, 200); NET_DestroyStreamSocket(n->peer[i].socket); }
		SDL_free(n->peer[i].data);
	}
	if (n->server) NET_DestroyServer(n->server);
	if (n->lan) NET_DestroyDatagramSocket(n->lan);
	for (int i = 0; i < n->games; i++) NET_UnrefAddress(n->found[i].address);
	if (n->initialized) NET_Quit();
	SDL_zerop(n);
}

// send a message, the first five bytes of the buffer are filled here
static void net_send(const peer_t *p, const int type, writer_t *w) {
	const size_t length = w->size - 5;
	for (int i = 0; i < 4; i++) w->data[i] = (uint8_t)(length >> (8 * i));
	w->data[4] = (uint8_t)type;
	if (p->socket) NET_WriteToStreamSocket(p->socket, w->data, (int)w->size); // a broken connection is noticed when reading
}

static void net_broadcast(const int type, writer_t *w) {
	for (int i = 0; i < state.net.peers; i++) net_send(&state.net.peer[i], type, w);
}

// show why the match is over and go back to the menu
static void net_abort(const char *why) {
	if (state.ui.screen == SCREEN_GAME && state.game.over) { open_stats(state.game.dialog == DIALOG_VICTORY); return; } // it is decided already
	net_close();
	open_menu(SCREEN_MENU);
	SDL_strlcpy(state.mp.notice, why, sizeof(state.mp.notice));
}

// where each player starts, the units 94 and 95 of a map mark it for humans and orcs
static int start_positions(const blob_t f, int x[NET_PLAYERS], int y[NET_PLAYERS]) {
	const blob_t units = pud_chunk(f, "UNIT");
	int mask = 0;
	for (size_t p = 0; p + 8 <= units.size; p += 8) {
		const int type = (int)rd8(units, p + 4), owner = (int)rd8(units, p + 5);
		if ((type != UNIT_START && type != UNIT_START + 1) || owner >= NET_PLAYERS) continue;
		x[owner] = (int)rd16(units, p); y[owner] = (int)rd16(units, p + 2);
		mask |= 1 << owner;
	}
	return mask;
}

// resources, permissions and units for the players of a map which is not part of the campaign
static void populate(const blob_t f, const int players, const int side[NET_PLAYERS], const int x[NET_PLAYERS], const int y[NET_PLAYERS]) {
	auto g = &state.game;
	const rules_t *rules = &state.net.rules;
	load_unit_data(pud_chunk(f, "UDTA")); // without it units have neither hit points nor sight
	load_upgrade_data(pud_chunk(f, "UGRD"));
	static const int stock[][3] = { { 2000, 1000, 1000 }, { 5000, 2000, 2000 }, { 10000, 5000, 5000 } }; // gold, lumber and oil
	for (int i = 0; rules->resources && i < PLAYERS; i++) {
		const int *amount = stock[(rules->resources - 1) % 3];
		g->gold[i] = amount[0]; g->lumber[i] = amount[1]; g->oil[i] = amount[2];
	}
	const blob_t allowed = pud_chunk(f, "ALOW"); // only maps with restrictions have it
	for (int i = 0; allowed.size >= 384 && i < PLAYERS; i++) {
		g->allowed[i] = rd32(allowed, (size_t)i * 4);
		g->spells[i] |= rd32(allowed, 64 + (size_t)i * 4);
		g->spells_allowed[i] = rd32(allowed, 128 + (size_t)i * 4);
		g->upgrades_allowed[i] = rd32(allowed, 256 + (size_t)i * 4);
	}
	const blob_t units = pud_chunk(f, "UNIT");
	bool has[NET_PLAYERS] = {};
	for (size_t p = 0; p + 8 <= units.size; p += 8) {
		const int ux = (int)rd16(units, p), uy = (int)rd16(units, p + 2), owner = (int)rd8(units, p + 5) & 15;
		int type = (int)rd8(units, p + 4);
		const bool nature = type == UNIT_MINE || type == UNIT_PATCH || type == UNIT_CRITTER;
		const bool plays = owner < NET_PLAYERS && (players >> owner & 1);
		if (!on_map(ux, uy) || type == UNIT_START || type == UNIT_START + 1 || (!nature && (!plays || rules->units))) continue; // nobody plays this side or only a worker
		// the units change with the chosen side, the types of both races follow each other
		if (!nature && (type < 44 || (type >= UNIT_FARM && type < UNIT_MINE) || is_tower(type))) type = (type & ~1) + (side[owner] & 1);
		const int i = add_unit(type, nature ? NEUTRAL : owner, ux, uy);
		if (i < 0) continue;
		if (!nature) has[owner] = true;
		if (type == UNIT_MINE || type == UNIT_PATCH || is_platform(type)) g->unit[i].value = (int)rd16(units, p + 6) * 2500;
	}
	for (int k = 0; k < NET_PLAYERS; k++) { // a worker for everybody without units
		if ((players >> k & 1) && !has[k]) add_unit(side[k] ? UNIT_PEON : UNIT_PEASANT, k, x[k], y[k]);
	}
	g->army = true;
	g->goal = GOAL_DESTROY;
	set_screen(SCREEN_GAME);
	move_camera(x[g->player] * TILE - VIEW_W / 2, y[g->player] * TILE - VIEW_H / 2);
	reset_marks();
	update_sight();
}

// The match begins at the current tick, orders of an earlier one do not count anymore.
static void net_rewind(void) {
	auto n = &state.net;
	auto g = &state.game;
	for (int i = 0; i < NET_RING; i++) { n->pending[i].number = n->turn[i].number = -1; n->turn[i].ready = false; }
	n->first = n->turns = (g->tick + NET_TICKS - 1) / NET_TICKS;
	n->outgoing = 0; n->waiting = 0; n->watching = false; n->started = true;
	SDL_zero(state.chat.line);
	state.chat.next = 0;
	state.chat.mask = (uint8_t)~(1 << g->player);
}

// set up a match on a map, this has to be the same on all computers
static void start_match(const blob_t f, const uint64_t seed) {
	auto g = &state.game;
	auto n = &state.net;
	int x[NET_PLAYERS], y[NET_PLAYERS];
	const int starts = start_positions(f, x, y);
	const blob_t types = pud_chunk(f, "AIPL");
	n->humans &= starts;
	n->computers &= starts & ~n->humans;
	load_terrain(f, 0);
	g->seed = seed;
	g->player = n->slot;
	g->race = n->side[n->slot];
	g->people = (uint8_t)n->humans;
	g->roster = n->humans | n->computers;
	g->speed = (uint8_t)n->speed;
	memcpy(g->names, n->names, sizeof(g->names));
	for (int k = 0; k < NET_PLAYERS; k++) {
		g->nation[k] = n->side[k] & 1;
		if (n->computers >> k & 1) load_computer(k, (int)rd8(types, (size_t)k), n->side[k]);
	}
	populate(f, g->roster, n->side, x, y);
	net_rewind();
}

// read a file which is named by the user or lies next to the game data
static blob_t load_map(const char *name) {
	size_t size = 0;
	void *data = SDL_LoadFile(name, &size);
	if (data) return (blob_t){ data, size };
	const blob_t b = load_file(name);
	if (b.data) return b;
	char path[1100];
	SDL_snprintf(path, sizeof(path), "../%s", name);
	return load_file(path);
}

// A map which comes from outside: it can be played if it has everything the game needs, at least two start positions too.
static bool check_map(const blob_t f) {
	const blob_t dim = pud_chunk(f, "DIM "), data = pud_chunk(f, "UDTA");
	const int width = (int)rd16(dim, 0);
	if (memcmp(pud_chunk(f, "TYPE").size >= 8 ? pud_chunk(f, "TYPE").data : (const uint8_t *)"        ", "WAR2 MAP", 8)) return false;
	if (width < 32 || width > MAP_MAX || width != (int)rd16(dim, 2) || pud_chunk(f, "MTXM").size < (size_t)(width * width) * 2) return false;
	if (data.size > 2 && !rd16(data, 0) && data.size < UNIT_DATA_SIZE + 2) return false;
	int x[NET_PLAYERS], y[NET_PLAYERS], count = 0;
	const int mask = start_positions(f, x, y);
	for (int k = 0; k < NET_PLAYERS; k++) {
		if (!(mask >> k & 1)) continue;
		if (x[k] >= width || y[k] >= width) return false;
		count++;
	}
	return count > 1;
}

// the map of the lobby of the host
static blob_t host_map(void) { return state.net.scenario >= 0 ? res(ARC_MAIN, SCENARIO_MAP + state.net.scenario) : state.mp.file; }

// use a file as own map from now on, its content belongs to the menus afterwards
static void set_map(const blob_t f, const char *name) {
	SDL_free((void *)state.mp.file.data);
	state.mp.file = f;
	SDL_strlcpy(state.mp.file_name, name, MAP_NAME);
}

// the start positions and the size of the chosen map, false if it cannot be used
static bool read_map(void) {
	auto n = &state.net;
	const blob_t f = host_map();
	int x[NET_PLAYERS], y[NET_PLAYERS];
	const int mask = f.data ? start_positions(f, x, y) : 0;
	n->starts = 0;
	for (int k = 0; k < NET_PLAYERS; k++) n->starts += mask >> k & 1;
	n->width = f.data ? (int)rd16(pud_chunk(f, "DIM "), 0) : 0;
	SDL_strlcpy(n->map, n->scenario < 0 ? state.mp.file_name : "", MAP_NAME);
	return n->starts > 0;
}

// a character in the code page 437 of the fonts, 0 if there is none
static char font_char(const uint32_t code) {
	static const struct { uint32_t code; uint8_t byte; } special[] = { { 0xe4, 0x84 }, { 0xf6, 0x94 }, { 0xfc, 0x81 }, { 0xc4, 0x8e }, { 0xd6, 0x99 }, { 0xdc, 0x9a }, { 0xdf, 0xe1 } };
	for (int i = 0; i < (int)SDL_arraysize(special); i++) if (special[i].code == code) return (char)special[i].byte;
	return code >= 32 && code <= 126 ? (char)code : 0;
}

// the name of a file without its directory and extension
static void map_name(const char *path, char name[MAP_NAME]) {
	const char *s = path;
	for (const char *c = path; *c; c++) if (*c == '/' || *c == '\\') s = c + 1;
	const char *end = SDL_strrchr(s, '.');
	int length = 0;
	for (uint32_t c; length < MAP_NAME - 1 && (!end || s < end) && (c = SDL_StepUTF8(&s, nullptr));) {
		if (c == 0x308 && length) { // macOS keeps the dots of an umlaut as a character of their own
			static const char from[] = "aouAOU", to[] = "\x84\x94\x81\x8e\x99\x9a";
			const char *base = SDL_strchr(from, name[length - 1]);
			if (base) name[length - 1] = to[base - from];
			continue;
		}
		name[length++] = font_char(c) ? font_char(c) : '?';
	}
	do name[length] = 0; while (text_width(ids->font + 1, name) > MAP_NAME_WIDTH && length--);
}

static SDL_EnumerationResult SDLCALL add_map(void *arg, const char *directory, const char *file) {
	(void)arg;
	auto m = &state.mp;
	const size_t length = SDL_strlen(file);
	if (m->map_count >= MAPS_MAX) return SDL_ENUM_SUCCESS;
	if (length < 5 || file[0] == '.' || SDL_strcasecmp(file + length - 4, ".PUD")) return SDL_ENUM_CONTINUE;
	mapfile_t *map = &m->maps[m->map_count];
	SDL_PathInfo info;
	if (SDL_snprintf(map->path, sizeof(map->path), "%s%s", directory, file) >= (int)sizeof(map->path)) return SDL_ENUM_CONTINUE;
	if (!SDL_GetPathInfo(map->path, &info) || info.type != SDL_PATHTYPE_FILE || info.size > MAP_FILE_MAX) return SDL_ENUM_CONTINUE;
	for (int i = 0; i < m->map_count; i++) { // the same file can be found in several ways
		const char *other = SDL_strrchr(m->maps[i].path, '/');
		if (!SDL_strcasecmp(other ? other + 1 : m->maps[i].path, file)) return SDL_ENUM_CONTINUE;
	}
	blob_t f = {};
	f.data = SDL_LoadFile(map->path, &f.size);
	if (f.data && check_map(f)) {
		int x[NET_PLAYERS], y[NET_PLAYERS];
		const int mask = start_positions(f, x, y);
		map->players = 0;
		for (int k = 0; k < NET_PLAYERS; k++) map->players += mask >> k & 1;
		map->width = (int)rd16(pud_chunk(f, "DIM "), 0);
		map_name(file, map->name);
		m->map_count++;
	}
	SDL_free((void *)f.data);
	return SDL_ENUM_CONTINUE;
}

static int SDLCALL compare_maps(const void *a, const void *b) { return SDL_strcasecmp(((const mapfile_t *)a)->name, ((const mapfile_t *)b)->name); }

// find all own maps, they are in the preferences directory or next to the game data and may be in a directory "maps" there
static void find_maps(void) {
	auto m = &state.mp;
	if (!m->maps && !(m->maps = SDL_calloc(MAPS_MAX, sizeof(mapfile_t)))) fail("Out of memory");
	m->map_count = 0;
	char parent[1024];
	SDL_strlcpy(parent, state.core.root, sizeof(parent));
	char *sub = SDL_strrchr(parent, '/');
	if (sub && (!SDL_strcmp(sub, "/DATA") || !SDL_strcmp(sub, "/DEMODATA"))) *sub = 0;
	else parent[0] = 0;
	const char *const places[] = { state.core.pref, state.core.root, parent };
	for (int i = 0; i < (int)SDL_arraysize(places); i++) {
		char path[1100];
		const size_t length = SDL_strlen(places[i]);
		if (!length) continue;
		SDL_snprintf(path, sizeof(path), "%s%smaps", places[i], places[i][length - 1] == '/' ? "" : "/");
		SDL_EnumerateDirectory(path, add_map, nullptr); // a missing directory is no error
		SDL_EnumerateDirectory(places[i], add_map, nullptr);
	}
	SDL_qsort(m->maps, (size_t)m->map_count, sizeof(mapfile_t), compare_maps);
}

static int seats_taken(void) {
	int count = 0;
	for (int k = 0; k < NET_PLAYERS; k++) count += state.net.seats[k].state == SEAT_TAKEN;
	return count;
}

// players and computers of the lobby
static int seats_used(void) {
	int count = seats_taken();
	for (int k = 0; k < NET_PLAYERS; k++) count += state.net.seats[k].state == SEAT_COMPUTER;
	return count;
}

static void put_text(writer_t *w, const char *text, const int size) {
	const int length = (int)SDL_strnlen(text, (size_t)size - 1);
	for (int i = 0; i < size; i++) put(w, i < length ? (uint8_t)text[i] : 0, 1);
}
static void get_text(const blob_t b, const size_t p, char *text, const int size) {
	for (int i = 0; i < size; i++) { const uint8_t c = (uint8_t)rd8(b, p + (size_t)i); text[i] = (char)(c && c < 32 ? '?' : c); }
	text[size - 1] = 0;
}
static void put_name(writer_t *w, const char *name) { put_text(w, name, NET_NAME); }
static void get_name(const blob_t b, const size_t p, char name[NET_NAME]) { get_text(b, p, name, NET_NAME); }

// the host tells everybody who is there and what is going to be played
static void send_lobby(void) {
	auto n = &state.net;
	if (!n->host || n->started) return;
	for (int i = 0; i < n->peers; i++) {
		if (!n->peer[i].joined) continue;
		uint8_t data[5 + 12 + MAP_NAME + NET_PLAYERS * (3 + NET_NAME)];
		writer_t w = { .data = data, .size = 5, .max = sizeof(data) };
		put(&w, (uint64_t)n->peer[i].seat, 1); put(&w, (uint64_t)n->starts, 1);
		put(&w, n->rules.fog, 1); put(&w, n->rules.resources, 1); put(&w, n->rules.era, 1); put(&w, n->rules.units, 1); put(&w, n->rules.position, 1);
		put(&w, (uint64_t)n->width, 2); put(&w, (uint8_t)(n->scenario + 1), 1); put(&w, n->loaded, 1); put(&w, n->cheats, 1); put_text(&w, n->map, MAP_NAME);
		for (int k = 0; k < NET_PLAYERS; k++) {
			const seat_t *seat = &n->seats[k];
			put(&w, seat->state, 1); put(&w, seat->side, 1); put(&w, seat->ready, 1); put_name(&w, seat->name);
		}
		net_send(&n->peer[i], MSG_LOBBY, &w);
	}
}

// a client tells the host about the own side and if it is ready
static void send_choice(void) {
	auto n = &state.net;
	if (n->host || n->started || !n->peers) return;
	uint8_t data[5 + 2];
	writer_t w = { .data = data, .size = 5, .max = sizeof(data) };
	put(&w, n->seats[n->seat].side, 1); put(&w, n->seats[n->seat].ready, 1);
	net_send(&n->peer[0], MSG_CHOICE, &w);
}

static void send_bye(const peer_t *p, const int reason) {
	uint8_t data[5 + 1];
	writer_t w = { .data = data, .size = 5, .max = sizeof(data) };
	put(&w, (uint64_t)reason, 1);
	net_send(p, MSG_BYE, &w);
}

// Start an own scenario: the player gets one of the start positions, computer players some or all of the others. The
// map tells which of the scripts they follow.
static void start_custom(void) {
	auto g = &state.game;
	auto n = &state.net;
	const blob_t f = host_map();
	int x[NET_PLAYERS], y[NET_PLAYERS], slots[NET_PLAYERS], count = 0, players = 0;
	const int starts = start_positions(f, x, y);
	const blob_t sides = pud_chunk(f, "SIDE"), types = pud_chunk(f, "AIPL");
	for (int k = 0; k < NET_PLAYERS; k++) if (starts >> k & 1) slots[count++] = k;
	uint64_t seed = SDL_GetTicksNS();
	for (int i = count - 1; i > 0; i--) {
		const int k = SDL_rand_r(&seed, i + 1), t = slots[i];
		slots[i] = slots[k]; slots[k] = t;
	}
	if (n->rules.enemies && n->rules.enemies + 1 < count) count = n->rules.enemies + 1;
	load_terrain(f, 0);
	g->seed = seed;
	for (int i = 0; i < count; i++) {
		const int k = slots[i];
		players |= 1 << k;
		n->side[k] = !i && n->seats[0].side ? n->seats[0].side - 1 : (int)rd8(sides, (size_t)k) & 1;
		if (i) load_computer(k, (int)rd8(types, (size_t)k), n->side[k]);
	}
	g->player = slots[0];
	g->race = n->side[slots[0]];
	g->roster = players;
	for (int k = 0; k < NET_PLAYERS; k++) g->nation[k] = n->side[k] & 1;
	populate(f, players, n->side, x, y);
}

// everybody has joined or the match is started again, the host hands out the slots and the map
static void net_begin_match(void) {
	auto n = &state.net;
	const blob_t f = host_map();
	int x[NET_PLAYERS], y[NET_PLAYERS];
	const int starts = start_positions(f, x, y);
	const blob_t sides = pud_chunk(f, "SIDE");
	uint64_t seed = SDL_GetTicksNS();
	const uint64_t match = seed;
	int slots[NET_PLAYERS], count = 0;
	for (int k = 0; k < NET_PLAYERS; k++) if (starts >> k & 1) slots[count++] = k;
	for (int i = count - 1; n->rules.position && i > 0; i--) { // the players do not know where they are
		const int k = SDL_rand_r(&seed, i + 1), t = slots[i];
		slots[i] = slots[k]; slots[k] = t;
	}
	n->humans = n->computers = 0;
	for (int k = 0; k < NET_PLAYERS; k++) n->side[k] = 0;
	SDL_zero(n->names);
	int next = 0;
	for (int s = 0; s < NET_PLAYERS && next < count; s++) {
		if (n->seats[s].state != SEAT_TAKEN && n->seats[s].state != SEAT_COMPUTER) continue;
		const int slot = slots[next++];
		n->side[slot] = n->seats[s].side ? n->seats[s].side - 1 : (int)rd8(sides, (size_t)slot) & 1;
		if (n->seats[s].state == SEAT_COMPUTER) { n->computers |= 1 << slot; continue; }
		n->humans |= 1 << slot;
		SDL_strlcpy(n->names[slot], n->seats[s].name, NET_NAME);
		if (s == n->seat) n->slot = slot;
		for (int i = 0; i < n->peers; i++) if (n->peer[i].seat == s) n->peer[i].slot = slot;
	}
	n->round++;
	writer_t w = { .data = SDL_malloc(5 + START_HEADER + f.size), .max = 5 + START_HEADER + f.size };
	if (!w.data) fail("Out of memory");
	for (int i = 0; i < n->peers; i++) {
		w.size = 5;
		put(&w, (uint64_t)n->peer[i].slot, 1); put(&w, (uint64_t)n->humans, 1); put(&w, (uint64_t)n->speed, 1);
		put(&w, n->rules.fog, 1); put(&w, n->rules.resources, 1); put(&w, n->rules.era, 1); put(&w, n->rules.units, 1); put(&w, (uint64_t)n->computers, 1);
		put(&w, match, 8);
		for (int k = 0; k < NET_PLAYERS; k++) put(&w, (uint64_t)n->side[k], 1);
		for (int k = 0; k < NET_PLAYERS; k++) put_name(&w, n->names[k]);
		put(&w, n->round, 1); put(&w, n->cheats, 1);
		memcpy(w.data + w.size, f.data, f.size); w.size += f.size;
		net_send(&n->peer[i], MSG_START, &w);
	}
	SDL_free(w.data);
	if (n->lan) { NET_DestroyDatagramSocket(n->lan); n->lan = nullptr; } // nobody can join anymore
	start_match(f, match);
}

// keep the orders of one player for a turn, the host sends the turn when everybody has sent
static void host_collect(const int slot, const int turn, const uint64_t hash, const action_t *actions, const int count) {
	auto n = &state.net;
	auto p = &n->pending[turn % NET_RING];
	if (p->number != turn) { p->number = turn; p->mask = 0; }
	p->mask |= 1 << slot;
	p->hash[slot] = hash;
	p->count[slot] = count;
	for (int i = 0; i < count; i++) {
		p->action[slot][i] = actions[i];
		// only the host announces that somebody else has left
		if (slot != n->slot || actions[i].kind != DO_QUIT) p->action[slot][i].player = (uint8_t)slot;
	}
}

static void host_finish(const int turn) {
	auto n = &state.net;
	auto p = &n->pending[turn % NET_RING];
	auto t = &n->turn[turn % NET_RING];
	if (p->number != turn || (p->mask & n->humans) != n->humans || (t->ready && t->number == turn)) return;
	for (int k = 0; k < NET_PLAYERS; k++) {
		if ((n->humans >> k & 1) && p->hash[k] != p->hash[n->slot]) {
			uint8_t data[5];
			writer_t w = { .data = data, .size = 5, .max = sizeof(data) };
			net_broadcast(MSG_DESYNC, &w);
			net_abort(phrase(PHRASE_DESYNC));
			return;
		}
	}
	t->number = turn; t->ready = true; t->count = 0;
	for (int k = 0; k < NET_PLAYERS; k++) for (int i = 0; (n->humans >> k & 1) && i < p->count[k]; i++) t->action[t->count++] = p->action[k][i];
	static uint8_t data[5 + 6 + NET_PLAYERS * NET_ACTIONS * ACTION_SIZE];
	writer_t w = { .data = data, .size = 5, .max = sizeof(data) };
	put(&w, (uint64_t)turn, 4); put(&w, (uint64_t)t->count, 2);
	for (int i = 0; i < t->count; i++) put_action(&w, &t->action[i]);
	net_broadcast(MSG_TURN, &w);
}

// The messages of the players are shown one below the other, each one replaces the oldest line.
static void show_chat(const int from, const char *text) {
	auto c = &state.chat;
	SDL_snprintf(c->line[c->next].text, sizeof(c->line[0].text), "%s - %s", state.game.names[from], text);
	c->line[c->next].until = SDL_GetTicks() + CHAT_TIME;
	c->next = (c->next + 1) % CHAT_LINES;
}

static void put_chat(const peer_t *p, const int from, const int mask, const char *text) {
	uint8_t data[5 + 2 + CHAT_TEXT];
	writer_t w = { .data = data, .size = 5, .max = sizeof(data) };
	put(&w, (uint64_t)from, 1); put(&w, (uint64_t)mask, 1); put_text(&w, text, CHAT_TEXT);
	net_send(p, MSG_CHAT, &w);
}

// the host passes a message on to those who shall read it
static void relay_chat(const int from, const int mask, const char *text) {
	const auto n = &state.net;
	if (from != n->slot && (mask >> n->slot & 1)) show_chat(from, text);
	for (int i = 0; i < n->peers; i++) if (n->peer[i].joined && n->peer[i].slot != from && (mask >> n->peer[i].slot & 1)) put_chat(&n->peer[i], from, mask, text);
}

static void send_chat(const char *text) {
	const auto n = &state.net;
	const int mask = state.chat.mask & state.game.people & ~(1 << n->slot);
	if (!text[0] || !mask || !n->started) return;
	if (n->host) relay_chat(n->slot, mask, text);
	else put_chat(&n->peer[0], n->slot, mask, text);
	message(localized(STR_MESSAGES, 63, "* Message sent *"));
}

// handle one message of another computer
static bool resume_match(const uint8_t *data, size_t size, int slot);
static bool pick_save(int slot);
static void open_screen(int screen);
static void type_name(bool on);

// The match ends without a winner and its players are in the lobby again. Those who have left keep their place closed.
static void leave_match(void) {
	auto n = &state.net;
	n->started = n->watching = false;
	n->outgoing = 0; n->waiting = 0;
	n->automatic = 0;
	state.game.dialog = DIALOG_NONE;
	state.game.typing = false;
	type_name(false);
	hush();
	open_screen(SCREEN_SETUP);
}

static void return_to_lobby(void) {
	auto n = &state.net;
	writer_t w = { .data = (uint8_t[5]){}, .size = 5, .max = 5 };
	for (int i = 0; i < n->peers; i++) if (n->peer[i].joined) net_send(&n->peer[i], MSG_RETURN, &w);
	leave_match();
	for (int s = 1; s < NET_PLAYERS; s++) n->seats[s].ready = false;
	if (n->loaded && !pick_save(n->saved - 1)) { n->loaded = false; read_map(); } // the file is gone meanwhile
	if (n->open) n->lan = NET_CreateDatagramSocket(nullptr, NET_PORT, 0);
	send_lobby();
}

// the host brings everybody back, its only opponent may ask for it
static void ask_lobby(void) {
	if (state.net.host) { return_to_lobby(); return; }
	writer_t w = { .data = (uint8_t[6]){}, .size = 5, .max = 6 };
	put(&w, state.net.round, 1);
	net_send(&state.net.peer[0], MSG_RETURN, &w);
	menu_action(ACT_RESUME);
}


static void net_message(peer_t *p, const int type, const blob_t b) {
	auto n = &state.net;
	if (n->host && type == MSG_HELLO && !n->started && !p->joined) {
		if (rd8(b, 0) != NET_VERSION || rd8(b, 1) != (uint32_t)ids->full) { send_bye(p, BYE_VERSION); p->rejected = true; return; }
		int seat = 1;
		while (seat < NET_PLAYERS && n->seats[seat].state != SEAT_OPEN) seat++;
		if (seat == NET_PLAYERS || seats_used() >= n->starts) { send_bye(p, BYE_FULL); p->rejected = true; return; }
		p->joined = true;
		p->seat = seat;
		n->seats[seat] = (seat_t){ .state = SEAT_TAKEN, .side = (uint8_t)(rd8(b, 2) % 3) };
		get_name(b, 3, n->seats[seat].name);
		send_lobby();
		return;
	}
	if (n->host && type == MSG_CHOICE && !n->started && p->joined) {
		n->seats[p->seat].side = (uint8_t)(rd8(b, 0) % 3);
		n->seats[p->seat].ready = rd8(b, 1) != 0;
		send_lobby();
		return;
	}
	if (!n->host && type == MSG_LOBBY && !n->started) {
		n->seat = (int)rd8(b, 0) % NET_PLAYERS; n->starts = (int)SDL_min(rd8(b, 1), NET_PLAYERS);
		n->rules = (rules_t){ (uint8_t)rd8(b, 2), (uint8_t)rd8(b, 3), (uint8_t)rd8(b, 4), (uint8_t)rd8(b, 5), (uint8_t)rd8(b, 6), 0 };
		n->width = (int)rd16(b, 7); n->scenario = (int)rd8(b, 9) - 1; n->loaded = rd8(b, 10) != 0; n->cheats = rd8(b, 11) != 0; get_text(b, 12, n->map, MAP_NAME);
		for (int k = 0; k < NET_PLAYERS; k++) {
			const size_t at = 12 + MAP_NAME + (size_t)k * (3 + NET_NAME);
			n->seats[k] = (seat_t){ .state = (uint8_t)(rd8(b, at) % 4), .side = (uint8_t)(rd8(b, at + 1) % 3), .ready = rd8(b, at + 2) != 0 };
			get_name(b, at + 3, n->seats[k].name);
		}
		n->answered = true;
		return;
	}
	if (!n->host && type == MSG_BYE) {
		static const char *const reasons[] = { "The game is full.", "",
			"You have been removed from the game.", "The host has closed the game." };
		static const int texts[] = { 5, 0, 7, 4 }; // of the full version
		const int reason = (int)rd8(b, 0) % 4;
		net_abort(reason == BYE_VERSION ? phrase(PHRASE_VERSIONS) : localized(STR_MESSAGES, texts[reason], reasons[reason]));
		return;
	}
	if (n->host && type == MSG_ORDERS && n->started) {
		const int turn = (int)rd32(b, 0), count = (int)rd8(b, 12);
		if (rd8(b, 13) != n->round) return; // they belong to the match before the restart
		if (turn < n->turns || turn >= n->turns + NET_RING || count > NET_ACTIONS || b.size < 14 + (size_t)count * ACTION_SIZE) return;
		action_t actions[NET_ACTIONS];
		for (int i = 0; i < count; i++) actions[i] = get_action(b, 14 + (size_t)i * ACTION_SIZE);
		host_collect(p->slot, turn, rd32(b, 4) | (uint64_t)rd32(b, 8) << 32, actions, count);
		host_finish(turn);
		return;
	}
	if (type == MSG_CHAT && n->started && b.size >= 2 + CHAT_TEXT) {
		char text[CHAT_TEXT];
		get_text(b, 2, text, CHAT_TEXT);
		if (n->host) relay_chat(p->slot, (int)rd8(b, 1), text);
		else show_chat((int)rd8(b, 0) % NET_PLAYERS, text);
		return;
	}
	if (type == MSG_RETURN && n->started) {
		if (!n->host) leave_match();
		else if (rd8(b, 0) == n->round && count_bits(n->humans) <= 2) return_to_lobby();
		return;
	}
	if (!n->host && type == MSG_RESUME && b.size > RESUME_HEADER) {
		for (int k = 0; k < NET_PLAYERS; k++) get_name(b, 2 + (size_t)k * NET_NAME, n->names[k]);
		n->round = (uint8_t)rd8(b, 1);
		if (!resume_match(b.data + RESUME_HEADER, b.size - RESUME_HEADER, (int)rd8(b, 0) % NET_PLAYERS)) net_abort(localized(STR_MESSAGES, 22, "The game cannot be loaded."));
		return;
	}
	if (!n->host && type == MSG_START && b.size > START_HEADER) {
		n->slot = (int)rd8(b, 0) % NET_PLAYERS; n->humans = (int)rd8(b, 1); n->speed = (int)SDL_min(rd8(b, 2), SLIDER_MAX);
		n->rules = (rules_t){ .fog = (uint8_t)rd8(b, 3), .resources = (uint8_t)rd8(b, 4), .era = (uint8_t)(rd8(b, 5) % 4), .units = (uint8_t)rd8(b, 6) };
		n->computers = (int)rd8(b, 7);
		n->loaded = false;
		const uint64_t seed = rd32(b, 8) | (uint64_t)rd32(b, 12) << 32;
		for (int k = 0; k < NET_PLAYERS; k++) n->side[k] = rd8(b, 16 + (size_t)k) != 0;
		for (int k = 0; k < NET_PLAYERS; k++) get_name(b, 16 + NET_PLAYERS + (size_t)k * NET_NAME, n->names[k]);
		n->round = (uint8_t)rd8(b, START_HEADER - 2); n->cheats = rd8(b, START_HEADER - 1) != 0;
		const blob_t map = { b.data + START_HEADER, b.size - START_HEADER };
		if (!check_map(map)) { net_abort(localized(STR_MESSAGES, 11, "The map is damaged.")); return; }
		start_match(map, seed);
		return;
	}
	if (!n->host && type == MSG_TURN && n->started) {
		const int turn = (int)rd32(b, 0), count = (int)rd16(b, 4);
		if (turn < n->turns || turn >= n->turns + NET_RING || count > NET_PLAYERS * NET_ACTIONS || b.size < 6 + (size_t)count * ACTION_SIZE) return;
		auto t = &n->turn[turn % NET_RING];
		t->number = turn; t->ready = true; t->count = count;
		for (int i = 0; i < count; i++) t->action[i] = get_action(b, 6 + (size_t)i * ACTION_SIZE);
		return;
	}
	if (!n->host && type == MSG_DESYNC) net_abort(phrase(PHRASE_DESYNC));
}

// a client is gone: its units leave the match, the host goes on without it
static void net_drop(const int index, const bool thrown) {
	auto n = &state.net;
	peer_t *p = &n->peer[index];
	const int slot = p->slot;
	NET_DestroyStreamSocket(p->socket);
	SDL_free(p->data);
	const int seat = p->seat;
	const bool started = n->started, joined = p->joined;
	memmove(p, p + 1, (size_t)(n->peers - index - 1) * sizeof(*p));
	n->peer[--n->peers] = (peer_t){};
	if (!joined) return;
	if (!started) {
		n->seats[seat] = (seat_t){};
		send_lobby();
		return;
	}
	// the order to leave is added to the next turn of the host
	if (n->outgoing < (int)SDL_arraysize(n->out)) n->out[n->outgoing++] = (action_t){ .kind = DO_QUIT, .player = (uint8_t)slot, .arg = thrown };
	n->seats[seat] = (seat_t){ .state = SEAT_CLOSED }; // it stays away if the match is started again
	n->humans &= ~(1 << slot);
	for (int i = 0; i < NET_RING; i++) if (n->pending[i].number >= n->turns) host_finish(n->pending[i].number);
}

// the players whose orders are missing, the host knows it
static int missing_players(void) {
	const auto n = &state.net;
	const int turn = state.game.tick / NET_TICKS;
	const auto p = &n->pending[turn % NET_RING];
	return n->host ? n->humans & ~(1 << n->slot) & ~(p->number == turn ? p->mask : 0) : 0;
}

static void throw_out(const int players) {
	auto n = &state.net;
	for (int i = n->peers - 1; i >= 0; i--) {
		if (!n->peer[i].joined || !(players >> n->peer[i].slot & 1)) continue;
		send_bye(&n->peer[i], BYE_KICKED);
		net_drop(i, true);
	}
}

// answer the computers which search for games, or collect the answers to the own search
static void lan_poll(void) {
	auto n = &state.net;
	if (!n->lan) return;
	const uint64_t now = SDL_GetTicks();
	if (!n->active && now - n->searched >= NET_SEARCH_TIME) {
		const uint8_t question[] = { 'W', '2', '?', NET_VERSION, (uint8_t)ids->full };
		NET_SendDatagram(n->lan, nullptr, NET_PORT, question, sizeof(question)); // to everybody
		n->searched = now;
	}
	NET_Datagram *d = nullptr;
	for (int count = 0; count < 32 && NET_ReceiveDatagram(n->lan, &d) && d; count++, d = nullptr) {
		const blob_t b = { d->buf, (size_t)d->buflen };
		const bool fits = b.size >= 5 && !memcmp(b.data, "W2", 2) && rd8(b, 3) == NET_VERSION && rd8(b, 4) == (uint32_t)ids->full;
		if (fits && n->active && n->host && !n->started && rd8(b, 2) == '?') {
			uint8_t data[8 + NET_NAME];
			writer_t w = { .data = data, .max = sizeof(data) };
			put(&w, 'W', 1); put(&w, '2', 1); put(&w, '!', 1); put(&w, NET_VERSION, 1); put(&w, (uint64_t)ids->full, 1);
			put(&w, (uint64_t)seats_used(), 1); put(&w, (uint64_t)n->starts, 1); put(&w, (uint8_t)(n->scenario + 1), 1); put_name(&w, n->name);
			NET_SendDatagram(n->lan, d->addr, d->port, data, (int)w.size);
		} else if (fits && !n->active && rd8(b, 2) == '!') {
			int k = 0;
			while (k < n->games && NET_CompareAddresses(n->found[k].address, d->addr)) k++;
			if (k == n->games && k < NET_FOUND) { n->found[k] = (found_t){ .address = NET_RefAddress(d->addr) }; n->games++; }
			if (k < n->games) {
				found_t *f = &n->found[k];
				f->seen = now; f->taken = (int)rd8(b, 5); f->seats = (int)rd8(b, 6); f->scenario = (int)rd8(b, 7) - 1;
				get_name(b, 8, f->name);
			}
		}
		NET_DestroyDatagram(d);
	}
	for (int k = 0; !n->active && k < n->games; k++) {
		if (now - n->found[k].seen < NET_LOST_TIME) continue;
		NET_UnrefAddress(n->found[k].address);
		memmove(&n->found[k], &n->found[k + 1], (size_t)(n->games - k - 1) * sizeof(n->found[0]));
		n->games--; k--;
		state.mp.chosen = -1;
	}
}

// accept clients and read what has arrived
static void net_poll(void) {
	auto n = &state.net;
	lan_poll();
	if (n->server && !n->started) {
		NET_StreamSocket *socket = nullptr;
		if (NET_AcceptClient(n->server, &socket) && socket) {
			if (n->peers < NET_PLAYERS - 1) n->peer[n->peers++] = (peer_t){ .socket = socket, .data = SDL_malloc(NET_BUFFER) };
			else NET_DestroyStreamSocket(socket);
		}
	}
	for (int i = 0; n->active && i < n->peers; i++) {
		peer_t *p = &n->peer[i];
		bool lost = !p->data;
		while (!lost && p->size < NET_BUFFER) {
			const int got = NET_ReadFromStreamSocket(p->socket, p->data + p->size, NET_BUFFER - p->size);
			if (got <= 0) { lost = got < 0; break; }
			p->size += got;
		}
		int done = 0;
		while (n->active && p->size - done >= 5) {
			const uint32_t length = rd32((blob_t){ p->data + done, 4 }, 0);
			if (length > NET_BUFFER - 5) { lost = true; break; }
			if ((uint32_t)(p->size - done - 5) < length) break;
			const int type = p->data[done + 4];
			net_message(p, type, (blob_t){ p->data + done + 5, length });
			done += 5 + (int)length;
		}
		if (!n->active) return; // the match ended
		lost |= p->rejected;
		memmove(p->data, p->data + done, (size_t)(p->size - done)); p->size -= done;
		if (!lost) continue;
		if (!n->host) { net_abort(phrase(PHRASE_LOST)); return; }
		net_drop(i--, false);
	}
	// the host of the command line does not wait for anybody to press a button
	if (n->active && n->host && !n->started && n->automatic && seats_taken() >= n->automatic) net_begin_match();
}

// a checksum of everything which matters, all computers have to agree on it
static uint64_t game_hash(void) {
	const auto g = &state.game;
	uint64_t h = 0xcbf29ce484222325u ^ g->seed;
	const auto mix = &h;
	for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i];
		if (!u->used) continue;
		const int values[] = { i, u->type, u->owner, u->order, u->x, u->y, u->ox, u->oy, u->hp, u->train, u->research, u->mana, u->target, u->tx, u->ty, u->carry, u->mine, u->value, u->timer, u->invisible + u->armored + u->bloodlust + u->haste + u->shield };
		for (int k = 0; k < (int)SDL_arraysize(values); k++) *mix = (*mix ^ (uint32_t)values[k]) * 0x100000001b3u;
	}
	for (int k = 0; k < NET_PLAYERS; k++) *mix = (*mix ^ (uint32_t)(g->gold[k] + g->lumber[k] * 7 + g->oil[k] * 49) ^ g->researched[k] ^ (uint64_t)g->allied[k] << 32) * 0x100000001b3u;
	*mix = (*mix ^ (uint32_t)g->cheats) * 0x100000001b3u;
	*mix = (*mix ^ (uint32_t)(g->people | g->shared << 8 | g->gone << 16) ^ (uint64_t)g->fallen << 32) * 0x100000001b3u;
	for (int i = 0; i < g->width * g->height; i++) *mix = (*mix ^ g->map[i]) * 0x100000001b3u;
	for (int i = 0; i < MISSILES_MAX; i++) if (g->missile[i].used) *mix = (*mix ^ (uint32_t)g->missile[i].x ^ (uint64_t)(uint32_t)g->missile[i].y << 32) * 0x100000001b3u;
	for (int i = 0; i < EFFECTS_MAX; i++) if (g->effect[i].used) *mix = (*mix ^ (uint32_t)g->effect[i].x ^ (uint64_t)(uint32_t)g->effect[i].y << 32) * 0x100000001b3u;
	return h;
}

// at the start of a turn its orders are executed and the own ones for a later turn are sent
static bool net_turn(void) {
	auto n = &state.net;
	auto g = &state.game;
	if (!n->started) return false;
	if (g->tick % NET_TICKS) return true;
	const int turn = g->tick / NET_TICKS;
	auto t = &n->turn[turn % NET_RING];
	if (turn >= n->first + NET_DELAY && (!t->ready || t->number != turn)) {
		if (!n->waiting) n->waiting = SDL_GetTicks();
		return false;
	}
	n->waiting = 0;
	const uint64_t hash = game_hash();
	const int count = SDL_min(n->outgoing, NET_ACTIONS);
	action_t actions[NET_ACTIONS];
	memcpy(actions, n->out, (size_t)count * sizeof(actions[0]));
	n->outgoing -= count;
	memmove(n->out, n->out + count, (size_t)n->outgoing * sizeof(n->out[0]));
	if (turn >= n->first + NET_DELAY) {
		for (int i = 0; i < t->count; i++) execute(&t->action[i]);
		t->ready = false;
	}
	n->turns = turn + 1;
	if (n->host) {
		host_collect(n->slot, turn + NET_DELAY, hash, actions, count);
		host_finish(turn + NET_DELAY);
	} else {
		uint8_t data[5 + 14 + NET_ACTIONS * ACTION_SIZE];
		writer_t w = { .data = data, .size = 5, .max = sizeof(data) };
		put(&w, (uint64_t)(turn + NET_DELAY), 4); put(&w, hash, 8); put(&w, (uint64_t)count, 1); put(&w, n->round, 1);
		for (int i = 0; i < count; i++) put_action(&w, &actions[i]);
		net_send(&n->peer[0], MSG_ORDERS, &w);
	}
	return n->active;
}

static bool net_init(void) {
	auto n = &state.net;
	if (!n->initialized) n->initialized = NET_Init();
	return n->initialized;
}

// forget everything about the last match
static void net_reset(void) {
	auto n = &state.net;
	net_close();
	n->speed = state.settings.speed;
	n->scenario = -1;
	n->rules = (rules_t){ .fog = 1 };
	for (int i = 0; i < NET_RING; i++) n->pending[i].number = n->turn[i].number = -1;
}

// open a lobby with a built in map or a file, the reason is returned if this does not work
static const char *net_host(const int scenario, const char *map, const int port) {
	auto n = &state.net;
	net_reset();
	if (!net_init()) return phrase(PHRASE_NO_NETWORK);
	n->scenario = scenario;
	if (map) {
		const blob_t f = load_map(map);
		char name[MAP_NAME];
		map_name(map, name);
		set_map(f, name);
		if (f.size > MAP_FILE_MAX || !check_map(f)) return phrase(PHRASE_NO_STARTS);
	}
	if (!read_map()) return phrase(PHRASE_NO_STARTS);
	if (!(n->server = NET_CreateServer(nullptr, (Uint16)port, 0))) return phrase(PHRASE_PORT);
	n->open = port == NET_PORT;
	if (n->open) n->lan = NET_CreateDatagramSocket(nullptr, NET_PORT, 0); // without it the game is just not found
	n->active = n->host = true;
	if (!state.mp.name[0]) SDL_strlcpy(state.mp.name, phrase(PHRASE_PLAYER), NET_NAME);
	SDL_strlcpy(n->name, state.mp.name, sizeof(n->name));
	n->seats[0] = (seat_t){ .state = SEAT_TAKEN, .ready = true };
	SDL_strlcpy(n->seats[0].name, state.mp.name, NET_NAME);
	for (int k = n->starts; k < NET_PLAYERS; k++) n->seats[k].state = SEAT_CLOSED;
	set_screen(SCREEN_SETUP);
	return nullptr;
}

// connect to the lobby of a host
static const char *net_join(const char *host, const int port, const int side) {
	auto n = &state.net;
	net_reset();
	if (!net_init()) return phrase(PHRASE_NO_NETWORK);
	NET_Address *address = NET_ResolveHostname(host);
	if (!address || NET_WaitUntilResolved(address, 5000) != NET_SUCCESS) { if (address) NET_UnrefAddress(address); return phrase(PHRASE_UNKNOWN_ADDRESS); }
	NET_StreamSocket *socket = NET_CreateClient(address, (Uint16)port, 0);
	NET_UnrefAddress(address);
	if (!socket || NET_WaitUntilConnected(socket, 5000) != NET_SUCCESS) { if (socket) NET_DestroyStreamSocket(socket); return phrase(PHRASE_NO_GAME); }
	n->active = true;
	n->peers = 1;
	n->peer[0] = (peer_t){ .socket = socket, .data = SDL_malloc(NET_BUFFER) };
	uint8_t data[5 + 3 + NET_NAME];
	writer_t w = { .data = data, .size = 5, .max = sizeof(data) };
	if (!state.mp.name[0]) SDL_strlcpy(state.mp.name, phrase(PHRASE_PLAYER), NET_NAME);
	put(&w, NET_VERSION, 1); put(&w, (uint64_t)ids->full, 1); put(&w, (uint64_t)(side + 1), 1); put_name(&w, state.mp.name);
	net_send(&n->peer[0], MSG_HELLO, &w);
	set_screen(SCREEN_SETUP);
	return nullptr;
}

// texts for the windows of the system
static const char *to_utf8(const char *text) {
	static const struct { char from; const char *to; } letters[] = { { '\x81', "\u00fc" }, { '\x84', "\u00e4" }, { '\x94', "\u00f6" }, { '\x8e', "\u00c4" }, { '\x99', "\u00d6" }, { '\x9a', "\u00dc" }, { '\xe1', "\u00df" } };
	static char line[256];
	size_t n = 0;
	for (; *text && n + 3 < sizeof(line); text++) {
		const char *to = nullptr;
		for (int i = 0; i < (int)SDL_arraysize(letters); i++) if (letters[i].from == *text) to = letters[i].to;
		if (to) { line[n++] = to[0]; line[n++] = to[1]; }
		else line[n++] = *text;
	}
	line[n] = 0;
	return line;
}

// the command line opens a match without the menus
static void net_open(const char *join, const char *map, const int players, const int port, const int side) {
	const char *error = join ? net_join(join, port, side) : net_host(-1, map, port);
	if (error) fail("%s (%s)", to_utf8(error), join ? join : map);
	if (join) return;
	state.net.automatic = clampi(players ? players : 2, 1, state.net.starts);
	state.net.seats[0].side = (uint8_t)(side + 1);
}


//==[[ Multiplayer Menus ]]=============================================================================================

// The menus are drawn anew for every frame, each part which can be clicked leaves a spot behind for the mouse. The
// positions are those of the dialog layouts of REZDAT.WAR.
enum { SPOT_NONE, SPOT_NAME_OK, SPOT_BACK, SPOT_METHOD, SPOT_CONNECT, SPOT_DIAL, SPOT_LIST, SPOT_ITEM, SPOT_GAME, SPOT_JOIN,
	SPOT_CREATE, SPOT_SCENARIOS, SPOT_MAP, SPOT_SCROLL, SPOT_TRACK, SPOT_PICK, SPOT_CLOSE, SPOT_START, SPOT_CANCEL, SPOT_READY, SPOT_NOTICE,
	SPOT_SAVED, SPOT_STORE, SPOT_LOAD, SPOT_DELETE, SPOT_ABORT, SPOT_YES, SPOT_NO };
enum { LIST_CALL, LIST_SIDE, LIST_FOG, LIST_RESOURCES, LIST_ERA, LIST_UNITS, LIST_POSITION, LIST_CHEATS, LIST_TYPE, LIST_PLAYERS, LIST_SIZE, LIST_ENEMIES, LIST_SEAT };
enum { SCENARIO_ROWS = 6, GAME_ROWS = 7, ROW_H = 18, DROP_H = ROW_H + 4 };

static bool hovered(const int x, const int y, const int w, const int h) {
	return state.input.x >= x && state.input.y >= y && state.input.x < x + w && state.input.y < y + h;
}

static void add_spot(const int x, const int y, const int w, const int h, const int what, const int arg) {
	if (state.mp.spots >= SPOTS_MAX) return;
	state.mp.spot[state.mp.spots++] = (spot_t){ (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, (int16_t)arg, (uint8_t)what };
}

// the spot below the mouse, the ones which have been drawn last lie on top
static int spot_below(void) {
	for (int i = state.mp.spots - 1; i >= 0; i--) {
		const spot_t *p = &state.mp.spot[i];
		if (hovered(p->x, p->y, p->w, p->h)) return i;
	}
	return -1;
}

// the menus have the look of the orcs, inside of a game it depends on the own race
static int skin(void) { return state.ui.screen == SCREEN_GAME ? state.game.race : 1; }

static void label(const int x, const int y, const char *text, const int style) {
	draw_text(ids->font + 1, x, y, text, style == TEXT_YELLOW && state.ui.screen == SCREEN_GAME ? TEXT_GAME : style);
}

// Fields and lists have no widgets of their own, they show the inside of the wide red button without its border.
static void draw_texture(const int x, const int y, const int w, const int h) {
	enum { LEFT = 12, TOP = 7, PIECE = 96 }; // the part of the button which is repeated, as measured in a video
	for (int u = 0; u < w; u += PIECE) {
		set_clip(x + u, y, SDL_min(PIECE, w - u), h);
		draw_widget(skin(), 17, x + u - LEFT, y - TOP);
	}
	set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
}

// a text field has a light edge above and to the left, the rows of a list are dark on the other two sides too
static void draw_field(const int x, const int y, const int w, const bool row) {
	const int light = skin() ? find_color(138, 0, 0) : find_color(60, 96, 176), dark = skin() ? find_color(44, 0, 0) : find_color(8, 20, 60);
	draw_texture(x, y, w, ROW_H);
	if (row) { fill_rect(x, y + ROW_H - 2, w, 2, dark); fill_rect(x + w - 2, y, 2, ROW_H, dark); }
	fill_rect(x, y, w, 2, light);
	fill_rect(x, y, 2, ROW_H, light);
}

// lists are framed in gray, the one which is in use in yellow
static void draw_box_frame(const int x, const int y, const int w, const int h, const bool focus) {
	draw_rect(x, y, w, h, focus ? find_color(252, 232, 32) : find_color(130, 130, 130));
	draw_rect(x + 1, y + 1, w - 2, h - 2, find_color(0, 0, 0));
}

static void draw_rows(const int x, const int y, const int w, const int rows, const bool focus) {
	draw_box_frame(x, y, w, rows * ROW_H + 4, focus);
	for (int i = 0; i < rows; i++) draw_field(x + 2, y + 2 + i * ROW_H, w - 4, true);
}

// a button, its text starts with the key which is marked
static void mp_button(const int x, const int y, const int w, const char *text, const int what, const bool enabled) {
	const char *s = *text && strchr(text, 4) ? text + 1 : text; // most texts start with their key
	const bool over = enabled && hovered(x, y, w, 28);
	draw_widget(skin(), (w < 164 ? 9 : 15) + (enabled ? 1 : 0), x, y);
	if (over) draw_rect(x, y, w, 28, find_color(252, 216, 0));
	draw_text(ids->font, x + (w - text_width(ids->font, s)) / 2, y + 7, s, over || !enabled ? TEXT_WHITE : state.ui.screen == SCREEN_GAME ? TEXT_GAME : TEXT_YELLOW);
	if (enabled) add_spot(x, y, w, 28, what, 0);
}

// the values of the own side in the order of the original: humans, orcs and as the map says
static const uint8_t SIDE_ITEMS[3] = { 1, 2, 0 };

// the entries of a drop down list
static int list_items(const int list, const char *items[8]) {
	const auto n = &state.net;
	static const int values[][5] = { [LIST_SIDE] = { 19, 20, 10 }, [LIST_FOG] = { 14, 15 }, [LIST_RESOURCES] = { 10, 11, 12, 13 },
		[LIST_ERA] = { 10, 21, 22, 23 }, [LIST_UNITS] = { 10, 18 }, [LIST_POSITION] = { 17, 16 }, [LIST_CHEATS] = { 24, 25 } };
	static const int counts[] = { [LIST_SIDE] = 3, [LIST_FOG] = 2, [LIST_RESOURCES] = 4, [LIST_ERA] = 4, [LIST_UNITS] = 2, [LIST_POSITION] = 2, [LIST_CHEATS] = 2 };
	if (list == LIST_CALL) { items[0] = game_text(60, 1); items[1] = game_text(60, 0); return 2; }
	if (list == LIST_TYPE) { const int count = n->custom ? 2 : 3; for (int i = 0; i < count; i++) items[i] = game_text(STR_SCENARIOS, i); return count; } // only a lobby continues matches
	if (list == LIST_PLAYERS) { for (int i = 0; i < 3; i++) items[i] = game_text(STR_SCENARIOS, 10 + i); return 3; }
	if (list == LIST_SIZE) { for (int i = 0; i < 5; i++) items[i] = game_text(STR_SCENARIOS, 5 + i); return 5; }
	if (list == LIST_ENEMIES) { items[0] = game_text(STR_VALUES, 10); for (int i = 1; i < 8; i++) items[i] = game_text(STR_VALUES, 25 + i); return 8; }
	if (list >= LIST_SEAT) {
		if (n->seats[list - LIST_SEAT].state == SEAT_TAKEN) { items[0] = n->seats[list - LIST_SEAT].name; items[1] = game_text(STR_VALUES, 9); return 2; }
		int count = 0;
		items[count++] = game_text(STR_VALUES, 5);
		if (!n->loaded) items[count++] = game_text(STR_VALUES, 6);
		items[count++] = game_text(STR_VALUES, 7);
		return count;
	}
	for (int i = 0; i < counts[list]; i++) items[i] = game_text(STR_VALUES, values[list][i]);
	return counts[list];
}

// the entry of a list which is in use
static int list_current(const int list) {
	const auto n = &state.net;
	if (list == LIST_CALL) return state.mp.call;
	if (list == LIST_TYPE) return state.mp.type;
	if (list == LIST_PLAYERS) return state.mp.players;
	if (list == LIST_SIZE) return state.mp.size;
	if (list == LIST_ENEMIES) return n->rules.enemies % 8;
	if (list >= LIST_SEAT) {
		const int seat = n->seats[list - LIST_SEAT].state;
		return seat == SEAT_COMPUTER ? 1 : seat == SEAT_CLOSED ? 2 - n->loaded : 0;
	}
	if (list == LIST_SIDE) return (n->seats[n->seat].side + 2) % 3;
	if (list == LIST_FOG) return !n->rules.fog;
	if (list == LIST_RESOURCES) return n->rules.resources % 4;
	if (list == LIST_ERA) return n->rules.era % 4;
	if (list == LIST_UNITS) return n->rules.units != 0;
	if (list == LIST_CHEATS) return n->cheats;
	return !n->rules.position;
}

// a closed drop down list, without permission only its value is shown
static void draw_list(const int list, const int x, const int y, const int w, const char *value, const bool enabled) {
	draw_box_frame(x, y, w, DROP_H, enabled && (state.mp.open == list || hovered(x, y, w, DROP_H)));
	draw_field(x + 2, y + 2, w - 4, true);
	label(x + 4, y + 6, value, TEXT_YELLOW);
	if (!enabled) return;
	draw_widget(skin(), 32, x + w - 20, y + 1);
	add_spot(x, y, w, DROP_H, SPOT_LIST, list);
}

// a list with a single entry, it cannot be changed

// The open list lies above everything else, its entry in use covers the closed one, which is found again by its spot
static void draw_open_list(void) {
	int x = 0, y = 0, w = 0;
	for (int i = 0; i < state.mp.spots; i++) {
		const spot_t *p = &state.mp.spot[i];
		if (p->what == SPOT_LIST && p->arg == state.mp.open) { x = p->x; y = p->y; w = p->w; }
	}
	if (!w) return;
	const char *items[8];
	const int count = list_items(state.mp.open, items), h = count * ROW_H + 4;
	y = clampi(y - list_current(state.mp.open) * ROW_H, 0, VIDEO_HEIGHT - h);
	draw_rows(x, y, w, count, true);
	for (int i = 0; i < count; i++) {
		const bool over = hovered(x, y + 2 + i * ROW_H, w, ROW_H);
		label(x + 4, y + 6 + i * ROW_H, items[i], over ? TEXT_WHITE : TEXT_YELLOW);
		add_spot(x, y + 2 + i * ROW_H, w, ROW_H, SPOT_ITEM, i);
	}
}

// a field for text, the cursor shows that it is typed into
static void draw_input(const int x, const int y, const int w, const char *text) {
	char line[80];
	SDL_snprintf(line, sizeof(line), "%s%s", text, (SDL_GetTicks() / 400) & 1 ? "" : "_");
	draw_field(x, y, w, false);
	label(x + 4, y + 4, line, TEXT_YELLOW);
}

// the background of a dialog is one of the pictures of the game
static void draw_box(const int x, const int y, const int w, const int h) {
	int found = -1;
	for (int id = 0; id < state.data[ARC_REZ].count; id++) {
		const blob_t b = res(ARC_REZ, id);
		if ((int)rd16(b, 0) == w && (int)rd16(b, 2) == h && b.size == 4 + (size_t)w * (size_t)h) found = id; // the last one is for orcs
	}
	if (found >= 0) draw_image(ARC_REZ, found - !skin(), x, y); // the one for humans is right before it
}

static const char *scenario_name(const int scenario) { return scenario >= 0 ? game_text(STR_SCENARIOS, SCENARIO_TEXT + scenario % SCENARIOS) : state.net.map; }

// name, players and size of a map of the dialog, the files follow the built in ones and saved matches the files
enum { SAVED_FIRST = SCENARIOS + MAPS_MAX };
static const char *scenario_facts(const int pick, int *players, int *width) {
	if (pick >= SAVED_FIRST) {
		const auto save = &state.saves.list[pick - SAVED_FIRST];
		*players = save->players; *width = save->width;
		return save->name;
	}
	if (pick >= SCENARIOS) {
		const mapfile_t *map = &state.mp.maps[pick - SCENARIOS];
		*players = map->players; *width = map->width;
		return map->name;
	}
	const blob_t f = res(ARC_MAIN, SCENARIO_MAP + pick);
	int x[NET_PLAYERS], y[NET_PLAYERS];
	const int mask = start_positions(f, x, y);
	*players = 0;
	for (int k = 0; k < NET_PLAYERS; k++) *players += mask >> k & 1;
	*width = (int)rd16(pud_chunk(f, "DIM "), 0);
	return scenario_name(pick);
}

// the scenarios which pass the filters of the dialog
static int filtered(int list[SCENARIOS + MAPS_MAX]) {
	int count = 0;
	static const int firsts[] = { 0, SCENARIOS, SAVED_FIRST };
	const int first = firsts[state.mp.type], last = first + (state.mp.type == 2 ? state.saves.count : state.mp.type ? state.mp.map_count : SCENARIOS);
	for (int i = first; i < last; i++) {
		int players, width;
		scenario_facts(i, &players, &width);
		if (state.mp.type < 2 && players < 2) continue; // a saved match can also have one player who is left
		if ((state.mp.players == 1 && players > 4) || (state.mp.players == 2 && players < 5)) continue;
		if (state.mp.size && width != 32 * state.mp.size) continue; // 32, 64, 96 and 128
		list[count++] = i;
	}
	return count;
}

// open the dialog with the current map, the files are searched again every time
static void list_saves(void);

static void open_scenarios(void) {
	const auto n = &state.net;
	auto m = &state.mp;
	find_maps();
	if (!n->custom) list_saves();
	m->scenarios = true;
	if (n->custom) m->players = 0;
	m->scroll = 0;
	m->type = n->loaded ? 2 : n->scenario < 0;
	m->pick = n->loaded ? -1 : n->scenario;
	for (int i = 0; n->loaded && i < state.saves.count; i++) if (state.saves.list[i].slot == n->saved - 1) m->pick = SAVED_FIRST + i;
	for (int i = 0; m->type == 1 && i < m->map_count; i++) if (!SDL_strcmp(m->maps[i].name, n->map)) m->pick = SCENARIOS + i;
	int list[SCENARIOS + MAPS_MAX];
	const int count = filtered(list);
	for (int i = 0; i < count; i++) if (list[i] == m->pick) m->scroll = SDL_max(i - SCENARIO_ROWS + 1, 0); // show it
}

static bool pick_save(int slot);

// use the map of the dialog, false if its file cannot be read anymore
static bool pick_scenario(void) {
	auto m = &state.mp;
	if (m->pick < 0) return false;
	if (m->pick >= SAVED_FIRST) return pick_save(state.saves.list[m->pick - SAVED_FIRST].slot);
	state.net.loaded = false;
	if (m->pick >= SCENARIOS) {
		const mapfile_t *map = &m->maps[m->pick - SCENARIOS];
		blob_t f = {};
		f.data = SDL_LoadFile(map->path, &f.size);
		if (!f.data || f.size > MAP_FILE_MAX || !check_map(f)) { SDL_free((void *)f.data); return false; }
		set_map(f, map->name);
	}
	state.net.scenario = m->scenario = m->pick < SCENARIOS ? m->pick : -1;
	return read_map();
}

// Arrows, track and knob, everything is gray if there is nothing to scroll. The knob follows the mouse while the
// button is held, it covers the way between both arrows.
enum { KNOB_H = 17 };
static void draw_scrollbar(const int x, const int y, const int h, const int max) {
	auto bar = &state.mp.bar;
	bar->x = x; bar->y = y; bar->h = h; bar->max = max; bar->page = (h - 4) / ROW_H;
	const int way = h - 40 - KNOB_H;
	if (bar->held && max > 0) state.mp.scroll = (clampi(state.input.y - bar->grab - y - 20, 0, way) * max + way / 2) / way;
	set_clip(x, y + 20, 20, h - 40);
	draw_widget(skin(), max > 0 ? 42 : 41, x, y); // the track is moved down by the offset of its frame
	set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
	draw_widget(skin(), max > 0 ? 29 : 28, x, y);
	draw_widget(skin(), max > 0 ? 32 : 31, x, y + h - 20);
	if (max <= 0) return;
	const int knob = bar->held ? clampi(state.input.y - bar->grab, y + 20, y + 20 + way) : y + 20 + state.mp.scroll * way / max;
	draw_widget(skin(), 40, x + 1, knob);
	add_spot(x, y, 20, 20, SPOT_SCROLL, -1); add_spot(x, y + h - 20, 20, 20, SPOT_SCROLL, 1);
	add_spot(x, y + 20, 20, h - 40, SPOT_TRACK, knob);
}

static void draw_scenarios(void) {
	const int x = 144, y = 64;
	draw_box(x, y, 352, 352);
	draw_text(ids->font, x + (352 - text_width(ids->font, game_text(STR_SCENARIO_DIALOG, 9))) / 2, y + 8, game_text(STR_SCENARIO_DIALOG, 9), TEXT_YELLOW);
	for (int i = 0; i < 3; i++) {
		if (i == 1 && state.net.custom) continue; // the number of players does not matter here
		const char *s = game_text(STR_SCENARIO_DIALOG, 6 + i);
		draw_text(ids->font, x + 130 - text_width(ids->font, s), y + 40 + i * 28, s, TEXT_YELLOW);
	}
	draw_list(LIST_TYPE, x + 138, y + 38, 204, game_text(STR_SCENARIOS, state.mp.type), true);
	if (!state.net.custom) draw_list(LIST_PLAYERS, x + 138, y + 66, 204, game_text(STR_SCENARIOS, 10 + state.mp.players), true);
	draw_list(LIST_SIZE, x + 138, y + 94, 204, game_text(STR_SCENARIOS, 5 + state.mp.size), true);

	int list[SCENARIOS + MAPS_MAX];
	const int count = filtered(list);
	state.mp.scroll = clampi(state.mp.scroll, 0, SDL_max(count - SCENARIO_ROWS, 0));
	const int top = y + 122, height = SCENARIO_ROWS * ROW_H + 4;
	draw_scrollbar(x + 322, top, height, count - SCENARIO_ROWS);
	draw_rows(x + 22, top, 300, SCENARIO_ROWS, true);
	for (int i = 0; i < SCENARIO_ROWS && state.mp.scroll + i < count; i++) {
		const int scenario = list[state.mp.scroll + i];
		int seats, side;
		label(x + 28, top + 6 + i * ROW_H, scenario_facts(scenario, &seats, &side), scenario == state.mp.pick ? TEXT_WHITE : TEXT_YELLOW);
		add_spot(x + 22, top + 2 + i * ROW_H, 300, ROW_H, SPOT_MAP, scenario);
	}

	int players = 0, width;
	if (state.mp.pick >= 0) {
		char line[64];
		label(x + 8, y + 248, scenario_facts(state.mp.pick, &players, &width), TEXT_YELLOW);
		SDL_snprintf(line, sizeof(line), "%d x %d", width, width);
		label(x + 8, y + 266, line, TEXT_YELLOW);
		label(x + 8, y + 284, game_text(STR_SCENARIOS, 12 + clampi(players, 1, 8)), TEXT_YELLOW);
	} else if (state.mp.type == 1 && !state.mp.map_count) label(x + 28, top + 6, phrase(PHRASE_NO_MAPS), TEXT_WHITE);
	mp_button(x + 44, y + 318, 106, game_text(STR_SCENARIO_DIALOG, 1), SPOT_PICK, players > 0 && players >= seats_used());
	mp_button(x + 188, y + 318, 106, game_text(STR_SCENARIO_DIALOG, 2), SPOT_CLOSE, true);
}

static void draw_setup(void) {
	const auto n = &state.net;
	draw_image(ARC_REZ, REZ_SETUP, 0, 0);
	const char *title = game_text(STR_SETUP, 2);
	draw_text(ids->font, (VIDEO_WIDTH - text_width(ids->font, title)) / 2, 8, title, TEXT_WHITE);
	if (!n->host && !n->answered) { label(40, 60, game_text(STR_GAMES, 6), TEXT_WHITE); mp_button(400, 440, 224, game_text(STR_SETUP, 1), SPOT_CANCEL, true); return; }

	label(4, 26, game_text(STR_SETUP, 3), TEXT_WHITE);
	bool all_ready = true;
	for (int k = 0; k < NET_PLAYERS; k++) {
		const seat_t *seat = &n->seats[k];
		const int y = 48 + k * 24;
		if (seat->state == SEAT_TAKEN) all_ready &= seat->ready;
		const char *value = seat->state == SEAT_TAKEN ? seat->name : game_text(STR_VALUES, seat->state == SEAT_OPEN ? 5 : seat->state == SEAT_COMPUTER ? 6 : 7);
		if (k == n->seat) label(36, y + 3, value, TEXT_WHITE);
		else draw_list(LIST_SEAT + k, 36, y - 4, 156, value, n->host && k < n->starts);
		label(203, y + 3, seat->state == SEAT_COMPUTER || (seat->state == SEAT_TAKEN && seat->ready) ? game_text(STR_SETUP, 3) : seat->state == SEAT_TAKEN ? "-" : "_", TEXT_WHITE);
	}

	const seat_t *own = &n->seats[n->seat];
	const bool rules = n->host && !n->loaded; // those of a saved match cannot be changed
	static const int labels[][3] = { { 4, 40, 256 }, { 5, 40, 306 }, { 6, 40, 356 }, { 7, 220, 256 }, { 8, 220, 306 }, { 9, 220, 356 }, { 10, 400, 256 } };
	for (int i = 0; i < 7; i++) label(labels[i][1], labels[i][2], game_text(STR_SETUP, labels[i][0]), TEXT_WHITE);
	static const int sides[] = { 10, 19, 20 };
	draw_list(LIST_SIDE, 44, 274, 124, game_text(STR_VALUES, sides[own->side % 3]), !n->loaded);
	draw_list(LIST_FOG, 44, 324, 124, game_text(STR_VALUES, n->rules.fog ? 14 : 15), rules);
	draw_list(LIST_CHEATS, 44, 374, 124, game_text(STR_VALUES, n->cheats ? 25 : 24), rules);
	static const int stocks[] = { 10, 11, 12, 13 }, eras[] = { 10, 21, 22, 23 };
	draw_list(LIST_RESOURCES, 224, 274, 144, game_text(STR_VALUES, stocks[n->rules.resources % 4]), rules);
	draw_list(LIST_ERA, 224, 324, 144, game_text(STR_VALUES, eras[n->rules.era % 4]), rules);
	draw_list(LIST_POSITION, 224, 374, 144, game_text(STR_VALUES, n->rules.position ? 17 : 16), rules);
	draw_list(LIST_UNITS, 404, 274, 180, game_text(STR_VALUES, n->rules.units ? 18 : 10), rules);

	char line[96];
	int players = n->starts;
	label(16, 408, game_text(STR_SETUP, 11), TEXT_WHITE);
	label(8, 428, game_text(STR_VALUES, n->loaded ? 2 : n->scenario >= 0 ? 0 : 1), TEXT_WHITE);
	SDL_snprintf(line, sizeof(line), "%s (%d x %d, %d)", n->loaded ? n->map : scenario_name(n->scenario), n->width, n->width, players);
	label(8, 444, line, TEXT_WHITE);

	if (n->host) {
		mp_button(400, 360, 224, phrase(PHRASE_CHOOSE), SPOT_SCENARIOS, true);
		mp_button(400, 400, 224, phrase(PHRASE_START), SPOT_START, all_ready && (n->loaded || (seats_used() > 1 && seats_used() <= n->starts)));
		mp_button(400, 440, 224, phrase(PHRASE_CANCEL), SPOT_CANCEL, true);
	} else {
		mp_button(400, 400, 224, phrase(own->ready ? PHRASE_NOT_READY : PHRASE_READY), SPOT_READY, true);
		mp_button(400, 440, 224, game_text(STR_SETUP, 1), SPOT_CANCEL, true);
	}
	if (state.mp.scenarios) draw_scenarios();
}

// an own scenario against the computer
static void draw_custom(void) {
	const auto n = &state.net;
	const char *title = phrase(PHRASE_SETUP);
	draw_text(ids->font, (VIDEO_WIDTH - text_width(ids->font, title)) / 2, 220, title, TEXT_WHITE);
	label(40, 256, game_text(STR_SETUP, 4), TEXT_WHITE);
	label(220, 256, game_text(STR_SETUP, 7), TEXT_WHITE);
	label(400, 256, game_text(STR_SETUP, 10), TEXT_WHITE);
	label(40, 306, phrase(PHRASE_ENEMIES), TEXT_WHITE);
	label(220, 306, phrase(PHRASE_MAP), TEXT_WHITE);
	static const struct { int list, x, y, w; } lists[] = { { LIST_SIDE, 44, 274, 124 }, { LIST_RESOURCES, 224, 274, 144 }, { LIST_UNITS, 404, 274, 180 },
		{ LIST_ENEMIES, 44, 324, 124 }, { LIST_ERA, 224, 324, 144 } };
	for (int i = 0; i < (int)SDL_arraysize(lists); i++) {
		const char *items[8];
		list_items(lists[i].list, items);
		draw_list(lists[i].list, lists[i].x, lists[i].y, lists[i].w, items[list_current(lists[i].list)], true);
	}
	label(16, 402, game_text(STR_SETUP, 11), TEXT_WHITE);
	label(8, 424, game_text(STR_VALUES, n->scenario >= 0 ? 0 : 1), TEXT_WHITE);
	label(8, 440, scenario_name(n->scenario), TEXT_WHITE);
	mp_button(400, 368, 224, phrase(PHRASE_CHOOSE), SPOT_SCENARIOS, true);
	mp_button(400, 404, 224, phrase(PHRASE_START), SPOT_START, n->starts > 1);
	mp_button(400, 440, 224, phrase(PHRASE_CANCEL), SPOT_CANCEL, true);
	if (state.mp.scenarios) draw_scenarios();
}

// the screens in front of the lobby
static void draw_multiplayer(void) {
	const auto n = &state.net;
	const int screen = state.ui.screen;
	state.mp.spots = 0;
	set_palette(res(ARC_REZ, REZ_MENU_PAL));
	if (screen == SCREEN_SETUP) draw_setup();
	else draw_image(ARC_REZ, REZ_MENU, 0, 0);

	if (screen == SCREEN_CUSTOM) draw_custom();
	else if (screen == SCREEN_NAME) {
		draw_box(176, 256, 288, 128);
		label(184, 268, game_text(STR_NAME, 3), TEXT_YELLOW);
		draw_input(214, 294, 190, state.mp.name);
		mp_button(198, 340, 106, game_text(STR_NAME, 1), SPOT_NAME_OK, state.mp.name[0]);
		mp_button(332, 340, 106, game_text(STR_NAME, 2), SPOT_BACK, true);
	} else if (screen == SCREEN_CONNECT) {
		draw_text(ids->font, 30, 254, game_text(STR_CONNECT, 3), TEXT_WHITE);
		draw_rows(28, 274, 240, 5, true);
		const char *const methods[] = { "TCP/IP", phrase(PHRASE_LAN) }, *about = phrase(state.mp.method ? PHRASE_ABOUT_LAN : PHRASE_ABOUT_TCP);
		for (int i = 0; i < 2; i++) {
			label(34, 280 + i * ROW_H, methods[i], state.mp.method == i ? TEXT_WHITE : TEXT_YELLOW);
			add_spot(28, 276 + i * ROW_H, 240, ROW_H, SPOT_METHOD, i);
		}
		draw_wrapped(ids->font, TEXT_WHITE, 26, 376, 590, 18, about);
		mp_button(388, 292, 224, game_text(STR_CONNECT, 1), SPOT_CONNECT, true);
		mp_button(388, 328, 224, game_text(STR_CONNECT, 2), SPOT_BACK, true);
	} else if (screen == SCREEN_ADDRESS) {
		draw_text(ids->font, 306 - text_width(ids->font, "TCP/IP") / 2, 206, "TCP/IP", TEXT_WHITE);
		label(86 - text_width(ids->font + 1, phrase(PHRASE_ADDRESS)), 306, phrase(PHRASE_ADDRESS), TEXT_WHITE);
		if (state.mp.call == 0) draw_input(90, 302, 296, state.mp.address);
		else draw_field(90, 302, 296, false);
		label(86 - text_width(ids->font + 1, game_text(36, 7)), 336, game_text(36, 7), TEXT_WHITE);
		draw_list(LIST_CALL, 90, 330, 96, game_text(60, state.mp.call ? 0 : 1), true);
		mp_button(406, 336, 224, game_text(STR_CONNECT, 1), SPOT_DIAL, state.mp.call || state.mp.address[0]);
		mp_button(406, 376, 224, game_text(STR_CONNECT, 2), SPOT_BACK, true);
	} else if (screen == SCREEN_GAMES) {
		draw_text(ids->font, 38, 186, game_text(STR_GAMES, 5), TEXT_WHITE);
		draw_rows(34, 210, 240, GAME_ROWS, false);
		state.mp.scroll = clampi(state.mp.scroll, 0, SDL_max(n->games - GAME_ROWS, 0));
		draw_scrollbar(274, 210, GAME_ROWS * ROW_H + 4, n->games - GAME_ROWS);
		for (int row = 0; row < GAME_ROWS && state.mp.scroll + row < n->games; row++) {
			const int i = state.mp.scroll + row;
			const found_t *f = &n->found[i];
			char line[96];
			SDL_snprintf(line, sizeof(line), "%s (%d/%d)", f->name, f->taken, f->seats);
			label(40, 216 + row * ROW_H, line, state.mp.chosen == i ? TEXT_WHITE : TEXT_YELLOW);
			add_spot(34, 212 + row * ROW_H, 240, ROW_H, SPOT_GAME, i);
		}
		if (state.mp.chosen >= 0 && state.mp.chosen < n->games) { // the map of the chosen game below the list
			const int scenario = n->found[state.mp.chosen].scenario;
			label(34, 368, scenario >= 0 ? scenario_name(scenario) : game_text(STR_VALUES, 1), TEXT_WHITE);
		}
		const bool open = state.mp.chosen >= 0 && state.mp.chosen < n->games && n->found[state.mp.chosen].taken < n->found[state.mp.chosen].seats;
		mp_button(378, 262, 224, game_text(STR_GAMES, 1), SPOT_JOIN, open);
		mp_button(378, 294, 224, game_text(STR_GAMES, 3), SPOT_CREATE, true);
		mp_button(378, 326, 224, game_text(STR_GAMES, 4), SPOT_BACK, true);
	}
}

// a message which has to be confirmed, it lies above the menus
static void draw_notice(void) {
	if (!state.mp.notice[0]) return;
	state.mp.spots = 0; // nothing else can be clicked
	const bool game = state.ui.screen == SCREEN_GAME; // there it lies in the middle of the map
	const int x = game ? 256 : 176, y = game ? 176 : 256;
	draw_box(x, y, 288, 128);
	draw_wrapped(ids->font + 1, game ? TEXT_GAME : TEXT_YELLOW, x + 12, y + 8, 264, 16, state.mp.notice);
	mp_button(x + 92, y + 92, 106, phrase(PHRASE_OK), SPOT_NOTICE, true);
}

static void save_name(void) {
	if (!state.core.pref[0]) return;
	char path[1100];
	SDL_snprintf(path, sizeof(path), "%sname.txt", state.core.pref);
	SDL_SaveFile(path, state.mp.name, SDL_strlen(state.mp.name));
}

static void open_screen(const int screen) {
	set_screen(screen);
	state.mp.spots = 0; state.mp.open = -1; state.mp.scenarios = state.mp.bar.held = false;
}

static void open_multiplayer(void) {
	if (!state.mp.name[0] && state.core.pref[0]) {
		char path[1100];
		SDL_snprintf(path, sizeof(path), "%sname.txt", state.core.pref);
		size_t size = 0;
		char *data = SDL_LoadFile(path, &size);
		if (data) SDL_strlcpy(state.mp.name, data, NET_NAME);
		SDL_free(data);
	}
	if (!state.mp.name[0]) SDL_strlcpy(state.mp.name, phrase(PHRASE_ANONYMOUS), NET_NAME);
	open_screen(SCREEN_NAME);
}

// the settings of an own scenario, they live in the same place as those of a lobby
static void open_custom(void) {
	auto n = &state.net;
	state.game.dialog = DIALOG_NONE;
	net_reset();
	n->custom = true;
	n->scenario = state.mp.scenario;
	n->seats[0] = (seat_t){ .state = SEAT_TAKEN, .ready = true };
	read_map();
	open_screen(SCREEN_CUSTOM);
}

// the games of the local network
static void open_games(void) {
	net_reset();
	open_screen(SCREEN_GAMES);
	state.mp.chosen = -1; state.mp.scroll = 0;
	if (!net_init()) return;
	SDL_PropertiesID props = SDL_CreateProperties();
	SDL_SetBooleanProperty(props, NET_PROP_DATAGRAM_SOCKET_ALLOW_BROADCAST_BOOLEAN, true);
	state.net.lan = NET_CreateDatagramSocket(nullptr, 0, props);
	SDL_DestroyProperties(props);
}

static void host_game(void) {
	const char *error = net_host(state.mp.scenario, nullptr, NET_PORT);
	if (!error) { // as in the original nobody knows where the others are
		state.net.rules.position = 1;
		open_screen(SCREEN_SETUP);
		return;
	}
	net_close();
	SDL_strlcpy(state.mp.notice, error, sizeof(state.mp.notice));
}

static void join_game(const char *address) {
	const char *error = net_join(address, NET_PORT, -1);
	if (!error) { open_screen(SCREEN_SETUP); return; }
	net_close();
	SDL_strlcpy(state.mp.notice, error, sizeof(state.mp.notice));
}

static void leave_lobby(void) {
	auto n = &state.net;
	for (int i = 0; n->host && i < n->peers; i++) send_bye(&n->peer[i], BYE_CANCELLED);
	net_close();
	open_screen(SCREEN_CONNECT);
}

// an entry of the open drop down list has been chosen
static void choose(const int list, const int item) {
	auto n = &state.net;
	if (list == LIST_CALL) state.mp.call = item;
	else if (list == LIST_TYPE) {
		int maps[SCENARIOS + MAPS_MAX];
		if (state.mp.type != item) state.mp.pick = -1;
		state.mp.type = item; state.mp.scroll = 0;
		if (state.mp.pick < 0 && filtered(maps)) state.mp.pick = maps[0];
	} else if (list == LIST_PLAYERS) { state.mp.players = item; state.mp.scroll = 0; }
	else if (list == LIST_SIZE) { state.mp.size = item; state.mp.scroll = 0; }
	else if (list == LIST_SIDE) { n->seats[n->seat].side = SIDE_ITEMS[item % 3]; if (n->host) send_lobby(); else send_choice(); }
	else if (!n->host && !n->custom) return;
	else if (list == LIST_ENEMIES) n->rules.enemies = (uint8_t)item;
	else if (list >= LIST_SEAT) {
		seat_t *seat = &n->seats[list - LIST_SEAT];
		static const uint8_t states[] = { SEAT_OPEN, SEAT_COMPUTER, SEAT_CLOSED };
		if (seat->state != SEAT_TAKEN) seat->state = states[(item && n->loaded ? 2 : item) % 3];
		else if (item == 1) {
			for (int i = 0; i < n->peers; i++) {
				if (n->peer[i].seat != list - LIST_SEAT || !n->peer[i].joined) continue;
				send_bye(&n->peer[i], BYE_KICKED);
				NET_WaitUntilStreamSocketDrained(n->peer[i].socket, 200);
				net_drop(i, true);
				break;
			}
		}
		send_lobby();
	} else {
		if (list == LIST_FOG) n->rules.fog = !item;
		else if (list == LIST_RESOURCES) n->rules.resources = (uint8_t)item;
		else if (list == LIST_ERA) n->rules.era = (uint8_t)item;
		else if (list == LIST_UNITS) n->rules.units = (uint8_t)item;
		else if (list == LIST_POSITION) n->rules.position = !item;
		else if (list == LIST_CHEATS) n->cheats = item;
		send_lobby();
	}
}

static const char *host_resume(int slot);

static void click_spot(const spot_t p) {
	auto n = &state.net;
	const int open = state.mp.open;
	state.mp.open = -1; // every click closes the list
	switch (p.what) {
		case SPOT_NOTICE: state.mp.notice[0] = 0; break;
		case SPOT_NAME_OK: if (state.mp.name[0]) { save_name(); open_screen(SCREEN_CONNECT); } break;
		case SPOT_BACK:
			if (state.ui.screen == SCREEN_ADDRESS || state.ui.screen == SCREEN_GAMES) { net_close(); open_screen(SCREEN_CONNECT); }
			else open_menu(SCREEN_MENU);
			break;
		case SPOT_METHOD: state.mp.method = p.arg; break;
		case SPOT_CONNECT: if (state.mp.method) open_games(); else open_screen(SCREEN_ADDRESS); break;
		case SPOT_DIAL: if (state.mp.call) host_game(); else join_game(state.mp.address); break;
		case SPOT_LIST: state.mp.open = open == p.arg ? -1 : p.arg; break;
		case SPOT_ITEM: choose(open, p.arg); break;
		case SPOT_GAME: state.mp.chosen = p.arg; break;
		case SPOT_JOIN: if (state.mp.chosen >= 0 && state.mp.chosen < n->games) {
				char address[64];
				SDL_strlcpy(address, NET_GetAddressString(n->found[state.mp.chosen].address), sizeof(address));
				join_game(address);
			} break;
		case SPOT_CREATE: host_game(); break;
		case SPOT_SCENARIOS: open_scenarios(); break;
		case SPOT_MAP: state.mp.pick = p.arg; break;
		case SPOT_SCROLL: state.mp.scroll += p.arg; break;
		case SPOT_CLOSE: state.mp.scenarios = false; break;
		case SPOT_PICK:
			state.mp.scenarios = false;
			if (!pick_scenario()) { SDL_strlcpy(state.mp.notice, game_text(40, state.mp.pick >= SAVED_FIRST ? 22 : 9), sizeof(state.mp.notice)); break; }
			for (int k = 1; k < NET_PLAYERS; k++) { // rows without a start position are closed, the others open again
				seat_t *seat = &n->seats[k];
				if (seat->state != SEAT_TAKEN) seat->state = k >= n->starts ? SEAT_CLOSED : seat->state == SEAT_COMPUTER && !n->loaded ? SEAT_COMPUTER : SEAT_OPEN;
			}
			send_lobby();
			break;
		case SPOT_START: {
			if (n->custom) { start_custom(); break; }
			if (!n->loaded) { net_begin_match(); break; }
			const char *error = host_resume(n->saved - 1);
			if (error) SDL_strlcpy(state.mp.notice, error, sizeof(state.mp.notice));
			break;
		}
		case SPOT_CANCEL: if (n->custom) { net_close(); open_menu(SCREEN_SINGLE); } else leave_lobby(); break;
		case SPOT_SAVED: case SPOT_STORE: case SPOT_LOAD: case SPOT_DELETE: case SPOT_ABORT: case SPOT_YES: case SPOT_NO: click_saves(p); break;
		case SPOT_READY: n->seats[n->seat].ready = !n->seats[n->seat].ready; send_choice(); break;
	}
}

// the dialog of the scenarios and an open list catch all clicks of the screen below them
static void mp_click(const bool down) {
	const int i = spot_below();
	if (down) {
		state.mp.pressed = i;
		if (i < 0 || state.mp.spot[i].what != SPOT_TRACK || state.mp.notice[0]) return;
		// take the knob, a click beside it moves the list by a page
		const int above = state.input.y - state.mp.spot[i].arg;
		if (above < 0) state.mp.scroll -= state.mp.bar.page;
		else if (above >= KNOB_H) state.mp.scroll += state.mp.bar.page;
		else { state.mp.bar.held = true; state.mp.bar.grab = above; }
		return;
	}
	if (state.mp.bar.held) { state.mp.bar.held = false; return; }
	if (i < 0 || i != state.mp.pressed) { state.mp.open = -1; return; }
	const spot_t p = state.mp.spot[i];
	if (state.mp.scenarios && !state.mp.notice[0]) {
		const bool inside = hovered(144, 64, 352, 352) || p.what == SPOT_ITEM;
		if (!inside) return;
	}
	play_wave(1, ARC_MAIN, SFX_CLICK);
	click_spot(p);
}

// the field which text is typed into, or null
static char *input_field(size_t *size) {
	if (state.mp.notice[0]) return nullptr;
	if (state.ui.screen == SCREEN_NAME) { *size = NET_NAME; return state.mp.name; }
	if (saves_open() && state.ui.screen == SCREEN_GAME && state.game.dialog == DIALOG_SAVE && !state.saves.question) { *size = SAVE_NAME; return state.saves.name; }
	if (state.ui.screen == SCREEN_GAME && state.net.active && state.game.typing && !state.game.dialog) { *size = CHAT_TEXT; return state.game.typed; }
	if (state.ui.screen == SCREEN_ADDRESS && !state.mp.call) { *size = sizeof(state.mp.address); return state.mp.address; }
	return nullptr;
}

// typed characters in UTF-8, the fonts of the game have the code page 437
static void mp_text(const char *utf8) {
	if (saves_open() && state.saves.question && !state.mp.notice[0]) {
		const int c = SDL_tolower((uint8_t)utf8[0]);
		if (c == 'o' || c == 'a') click_saves((spot_t){ .what = c == 'o' ? SPOT_YES : SPOT_NO });
		return;
	}
	size_t size = 0;
	char *field = input_field(&size);
	if (!field) return;
	for (uint32_t c; (c = SDL_StepUTF8(&utf8, nullptr));) {
		const char typed = font_char(c);
		if (!typed) continue;
		if (field == state.saves.name) {
			if (state.saves.fresh) field[0] = 0;
			state.saves.fresh = false; state.saves.chosen = -1;
		}
		const size_t length = SDL_strlen(field);
		if (length + 1 < size) { field[length] = typed; field[length + 1] = 0; }
	}
}

static void mp_key(const SDL_Keycode key) {
	const bool enter = key == SDLK_RETURN || key == SDLK_KP_ENTER;
	if (state.mp.notice[0]) { if (enter || key == SDLK_ESCAPE) state.mp.notice[0] = 0; return; }
	size_t size = 0;
	char *field = input_field(&size);
	if (key == SDLK_BACKSPACE && field && *field) field[SDL_strlen(field) - 1] = 0;
	if (enter && state.ui.screen == SCREEN_NAME) click_spot((spot_t){ .what = SPOT_NAME_OK });
	if (enter && state.ui.screen == SCREEN_ADDRESS && (state.mp.call || state.mp.address[0])) click_spot((spot_t){ .what = SPOT_DIAL });
	if (key != SDLK_ESCAPE) return;
	if (state.mp.open >= 0) state.mp.open = -1;
	else if (state.mp.scenarios) state.mp.scenarios = false;
	else click_spot((spot_t){ .what = state.ui.screen >= SCREEN_SETUP ? SPOT_CANCEL : SPOT_BACK });
}


//==[[ Save Game Routines ]]============================================================================================

// A save game is a file with a header and the whole game, which consists of plain data only. The values of the units and
// the upgrades are not part of it, they are taken from the map again.
static const char SAVE_MAGIC[] = "ECHOWAR2";
enum { SAVED_MATCH = 2 };

static const char *save_path(const int slot, const char *extension) {
	static char path[1100];
	SDL_snprintf(path, sizeof(path), "%ssave%d.%s", state.core.pref, slot + 1, extension);
	return path;
}

// the size of the game in a save, older ones do not know the plans of the computers and the allies of a match
static size_t save_size(const save_t *h) {
	typedef typeof(state.game) game_t;
	const size_t align = alignof(game_t);
	return h->version < 3 ? offsetof(game_t, plan) : h->version < 4 ? (offsetof(game_t, allied) + align - 1) / align * align : sizeof(game_t);
}

static bool check_save(const save_t *h, const int64_t size) {
	const int64_t map = size - (int64_t)(sizeof(*h) + save_size(h)); // only an own map follows the game
	return !memcmp(h->magic, SAVE_MAGIC, sizeof(h->magic)) && h->version >= 1 && h->version <= SAVE_VERSION && h->size == save_size(h) &&
		(h->scenario < 0 ? h->custom && map > MAP_NAME && map <= MAP_NAME + MAP_FILE_MAX : !map) &&
		h->custom >= 0 && h->custom <= (h->version < 4 ? 1 : SAVED_MATCH) && h->mission >= 0 && h->mission < MISSIONS && (h->race | 1) == 1 && h->scenario >= -1 && h->scenario < SCENARIOS && h->side < 3 && !h->name[SAVE_NAME - 1];
}

// the players who are needed to go on with a match
static int needed_players(const typeof(state.game) *g) { return g->people & ~g->gone & ~g->fallen; }

// find all save games, the newest one is the first. Matches can only be continued by the host of one.
static void list_saves(void) {
	auto s = &state.saves;
	s->count = 0;
	auto g = (typeof(state.game) *)SDL_malloc(sizeof(state.game));
	if (!g) return;
	for (int slot = 0; state.core.pref[0] && slot < SAVE_SLOTS; slot++) {
		SDL_IOStream *io = SDL_IOFromFile(save_path(slot, "sav"), "rb");
		if (!io) continue;
		save_t h;
		bool ok = SDL_ReadIO(io, &h, sizeof(h)) == sizeof(h) && check_save(&h, SDL_GetIOSize(io)) && (h.custom == SAVED_MATCH) == state.net.active;
		ok = ok && (h.custom != SAVED_MATCH || SDL_ReadIO(io, g, sizeof(*g)) == sizeof(*g));
		SDL_CloseIO(io);
		if (!ok) continue;
		int i = s->count++;
		for (; i > 0 && s->list[i - 1].time < h.time; i--) s->list[i] = s->list[i - 1];
		s->list[i].slot = slot; s->list[i].time = h.time;
		s->list[i].players = h.custom == SAVED_MATCH ? count_bits(needed_players(g)) : 0;
		s->list[i].width = h.custom == SAVED_MATCH ? g->width : 0;
		SDL_strlcpy(s->list[i].name, h.name, SAVE_NAME);
	}
	SDL_free(g);
	s->chosen = s->count ? 0 : -1;
	state.mp.scroll = 0;
}

// the old file is only replaced when the new one is complete
static bool save_game(const int slot, const char *name, const int dialog) {
	if (!state.core.pref[0]) return false;
	const auto n = &state.net;
	const bool own = n->custom || n->active; // not a mission
	const blob_t map = own && n->scenario < 0 ? state.mp.file : (blob_t){};
	const size_t size = sizeof(save_t) + sizeof(state.game) + (map.data ? MAP_NAME + map.size : 0), start = offsetof(save_t, version);
	uint8_t *data = SDL_calloc(1, size);
	if (!data) return false;
	save_t *h = (save_t *)data;
	memcpy(h->magic, SAVE_MAGIC, sizeof(h->magic));
	h->version = SAVE_VERSION; h->size = sizeof(state.game);
	h->mission = state.mission; h->race = state.game.race;
	h->custom = n->active ? SAVED_MATCH : n->custom;
	if (own) { h->scenario = n->scenario; h->rules = n->rules; h->side = (uint8_t)n->seats[0].side; h->cheats = n->cheats; }
	SDL_GetCurrentTime(&h->time);
	SDL_strlcpy(h->name, name, SAVE_NAME);
	auto g = &state.game;
	const int now = g->dialog; // of the window which is open
	g->dialog = dialog;
	memcpy(data + sizeof(*h), g, sizeof(*g));
	g->dialog = now;
	if (map.data) {
		SDL_strlcpy((char *)data + sizeof(*h) + sizeof(*g), state.mp.file_name, MAP_NAME);
		memcpy(data + sizeof(*h) + sizeof(*g) + MAP_NAME, map.data, map.size);
	}
	h->check = SDL_crc32(0, data + start, size - start);
	char part[1100];
	SDL_strlcpy(part, save_path(slot, "tmp"), sizeof(part));
	const bool ok = SDL_SaveFile(part, data, size) && SDL_RenamePath(part, save_path(slot, "sav"));
	if (!ok) SDL_RemovePath(part);
	SDL_free(data);
	return ok;
}

// Saves of version 1 have floating point numbers for everything in the air, they become fixed point numbers.
static void update_save(void) {
	auto g = &state.game;
	for (int i = 0; i < MISSILES_MAX + EFFECTS_MAX; i++) {
		missile_t *m = i < MISSILES_MAX ? &g->missile[i] : nullptr;
		effect_t *e = m ? nullptr : &g->effect[i - MISSILES_MAX];
		fixed_t *values[] = { m ? &m->x : &e->x, m ? &m->y : &e->y, m ? &m->gx : &e->gx, m ? &m->gy : &e->gy, m ? &m->left : &e->left, m ? &m->way : nullptr };
		for (int k = 0; k < (int)SDL_arraysize(values); k++) {
			if (!values[k]) continue;
			float old;
			memcpy(&old, values[k], sizeof(old));
			*values[k] = old > -8192 && old < 8192 ? (fixed_t)(old * FIXED) : 0;
		}
	}
	for (int i = 0; i < UNITS_MAX; i++) g->unit[i].blocked = 0; // the byte has not been used
}

// Is this a save game? An own map which it brings along becomes the chosen one.
static bool open_save(const uint8_t *data, const size_t size, save_t *h) {
	const size_t start = offsetof(save_t, version);
	if (size < sizeof(*h)) return false;
	memcpy(h, data, sizeof(*h));
	if (!check_save(h, (int64_t)size) || h->check != SDL_crc32(0, data + start, size - start)) return false;
	if (h->scenario >= 0) return true;
	const size_t head = sizeof(*h) + save_size(h);
	const blob_t name = { data + head, MAP_NAME }, map = { data + head + MAP_NAME, size - head - MAP_NAME };
	char text[MAP_NAME];
	get_text(name, 0, text, MAP_NAME);
	void *copy = check_map(map) ? SDL_malloc(map.size) : nullptr;
	if (!copy) return false;
	set_map((blob_t){ memcpy(copy, map.data, map.size), map.size }, text);
	return true;
}

static void restore_game(const uint8_t *data, const save_t *h, const blob_t map) {
	load_unit_data(pud_chunk(map, "UDTA"));
	load_upgrade_data(pud_chunk(map, "UGRD"));
	memset(&state.game, 0, sizeof(state.game));
	memcpy(&state.game, data + sizeof(*h), save_size(h));
	if (h->version == 1) update_save();
	for (int i = 0; h->version < 5 && i < UNITS_MAX; i++) state.game.unit[i].eager = false; // neither has this one
	label_map(); // the workers of the computers ask for it before the next update
}

// continue a saved game, the current one is not touched if the file is damaged
static bool load_game(const int slot) {
	size_t size = 0;
	uint8_t *data = SDL_LoadFile(save_path(slot, "sav"), &size);
	save_t h = {};
	if (!data || !open_save(data, size, &h) || h.custom == SAVED_MATCH) { SDL_free(data); return false; }
	auto n = &state.net;
	net_reset();
	n->custom = h.custom;
	if (n->custom) {
		n->scenario = state.mp.scenario = h.scenario;
		n->rules = h.rules;
		n->seats[0] = (seat_t){ .state = SEAT_TAKEN, .ready = true, .side = h.side };
		read_map();
	} else state.mission = h.mission;
	restore_game(data, &h, n->custom ? host_map() : res(ARC_MAIN, mission_map(h.race)));
	SDL_free(data);
	if (!n->custom) state.score = state.game.score;
	reset_marks();
	hush();
	state.sound.help = 0;
	set_screen(SCREEN_GAME);
	open_dialog(state.game.dialog);
	return true;
}

// ---- Matches

// A saved match can come from another computer: whatever is used as a position in a list has to be a valid one.
static bool check_index(const int i) { return i >= -1 && i < UNITS_MAX; }
static bool check_unit(const unit_t *u) {
	const bool inside = on_map(u->x, u->y) && u->owner < PLAYERS && u->color < PLAYERS;
	return inside && u->type < UNIT_TYPES && u->train <= UNIT_TYPES && u->build < UNIT_TYPES && u->research <= UPGRADES && u->spell < SPELLS && check_index(u->target) && check_index(u->mine);
}

static bool check_match(void) {
	const auto g = &state.game;
	bool ok = g->width >= 32 && g->width <= MAP_MAX && g->height == g->width && g->units >= 0 && g->units <= UNITS_MAX && g->tick >= 0 && g->tick < INT32_MAX / 2 &&
		g->era >= 0 && g->era < 3 && (g->tiles == 2 || g->tiles == 10 || g->tiles == 18) && g->goal == GOAL_DESTROY;
	for (int i = 0; ok && i < g->units; i++) ok = !g->unit[i].used || check_unit(&g->unit[i]);
	for (int i = 0; ok && i < UNITS_MAX; i++) ok = check_index(g->plan[i].boat - 1);
	for (int i = 0; ok && i < MISSILES_MAX; i++) {
		const missile_t *m = &g->missile[i];
		ok = !m->used || (check_unit(&m->from) && check_index(m->source) && check_index(m->target) && m->target_type < UNIT_TYPES && m->target_owner < PLAYERS);
	}
	for (int i = 0; ok && i < EFFECTS_MAX; i++) {
		const effect_t *e = &g->effect[i];
		ok = !e->used || (check_unit(&e->from) && check_index(e->source) && check_index(e->target) && e->target_type < UNIT_TYPES && e->target_owner < PLAYERS);
	}
	for (int i = 0; ok && i < RUNES_MAX; i++) ok = !g->rune[i].left || on_map(g->rune[i].x, g->rune[i].y);
	for (int i = 0; ok && i < g->width * g->height; i++) ok = g->occupied[i] <= UNITS_MAX;
	for (int i = 0; ok && i < NET_PLAYERS; i++) ok = g->nation[i] < 2;
	return ok;
}

// Go on with a saved match in a slot, all computers do this with the same data. The names are those of the players of today.
static bool resume_match(const uint8_t *data, const size_t size, const int slot) {
	auto n = &state.net;
	auto g = &state.game;
	save_t h = {};
	if (!open_save(data, size, &h) || h.custom != SAVED_MATCH) return false;
	n->scenario = h.scenario;
	n->rules = h.rules;
	n->cheats = h.cheats;
	restore_game(data, &h, host_map());
	if (!check_match() || !(needed_players(g) >> slot & 1)) { SDL_zerop(g); return false; }
	n->loaded = true;
	n->humans = needed_players(g);
	n->computers = 0; // they are part of the game
	n->speed = SDL_min(g->speed, SLIDER_MAX);
	n->slot = slot;
	for (int k = 0; k < NET_PLAYERS; k++) {
		n->side[k] = g->nation[k];
		if (n->humans >> k & 1) SDL_strlcpy(g->names[k], n->names[k], NET_NAME);
		g->names[k][NET_NAME - 1] = 0;
	}
	// the rest belongs to the player who has saved it
	g->player = slot;
	g->race = g->nation[slot];
	for (int i = 0; i < g->width * g->height; i++) g->explored[i] = g->seen[i] >> slot & 1;
	g->selected = g->page = g->place = g->targeting = g->dialog = g->message_ticks = g->mark_ticks = g->target_ticks = 0;
	g->over = g->typing = false;
	hush();
	state.sound.help = 0;
	net_rewind();
	set_screen(SCREEN_GAME);
	move_camera(0, 0);
	for (int i = g->units - 1; i >= 0; i--) if (g->unit[i].used && !g->unit[i].dying && g->unit[i].owner == slot) show_unit(i);
	reset_marks();
	update_sight();
	return true;
}

// The host chooses a saved match for the lobby, it brings its rules.
static bool pick_save(const int slot) {
	auto n = &state.net;
	const auto s = &state.saves;
	size_t size = 0;
	uint8_t *data = SDL_LoadFile(save_path(slot, "sav"), &size);
	save_t h = {};
	const bool ok = data && size >= sizeof(h) && (memcpy(&h, data, sizeof(h)), check_save(&h, (int64_t)size)) && h.custom == SAVED_MATCH;
	SDL_free(data);
	if (!ok) return false;
	for (int i = 0; i < s->count; i++) {
		if (s->list[i].slot != slot) continue;
		n->starts = s->list[i].players; n->width = s->list[i].width;
		SDL_strlcpy(n->map, s->list[i].name, MAP_NAME);
	}
	n->rules = h.rules;
	n->cheats = h.cheats;
	n->scenario = h.scenario;
	n->saved = slot + 1;
	n->loaded = true;
	return true;
}

// The host continues a saved match from the lobby or during another one, or returns why this is not possible. Players
// get the slot which belongs to their name, all others one of the rest.
static const char *host_resume(const int slot) {
	auto n = &state.net;
	size_t size = 0;
	uint8_t *data = SDL_LoadFile(save_path(slot, "sav"), &size);
	save_t h = {};
	auto g = (typeof(state.game) *)SDL_malloc(sizeof(state.game));
	const char *error = localized(STR_MESSAGES, 22, "The game cannot be loaded.");
	if (!data || !g || size < sizeof(h) || (memcpy(&h, data, sizeof(h)), !check_save(&h, (int64_t)size)) || h.custom != SAVED_MATCH) { SDL_free(data); SDL_free(g); return error; }
	memcpy(g, data + sizeof(h), sizeof(*g));
	int need = needed_players(g), slots[NET_PLAYERS];
	const int missing = count_bits(need) - seats_taken();
	if (missing) {
		SDL_free(data); SDL_free(g);
		return missing > 0 ? localized(STR_MESSAGES, 15, "Not enough players to load the saved game.") : localized(STR_MESSAGES, 16, "Too many players to load the saved game.");
	}
	for (int pass = 0; pass < 2; pass++) for (int s = 0; s < NET_PLAYERS; s++) {
		if (!pass) slots[s] = -1;
		for (int k = 0; k < NET_PLAYERS && n->seats[s].state == SEAT_TAKEN && slots[s] < 0; k++) {
			if ((need >> k & 1) && (pass || !SDL_strncasecmp(g->names[k], n->seats[s].name, NET_NAME))) { slots[s] = k; need &= ~(1 << k); }
		}
	}
	SDL_free(g);
	SDL_zero(n->names);
	for (int s = 0; s < NET_PLAYERS; s++) if (slots[s] >= 0) SDL_strlcpy(n->names[slots[s]], n->seats[s].name, NET_NAME);
	if (!resume_match(data, size, slots[n->seat])) { // the game which was running is lost
		SDL_free(data);
		net_abort(error);
		return nullptr;
	}
	n->round++;
	n->saved = slot + 1;
	if (n->lan) { NET_DestroyDatagramSocket(n->lan); n->lan = nullptr; }
	writer_t w = { .data = SDL_malloc(5 + RESUME_HEADER + size), .max = 5 + RESUME_HEADER + size };
	if (!w.data) fail("Out of memory");
	for (int i = 0; i < n->peers; i++) {
		if (!n->peer[i].joined) continue;
		n->peer[i].slot = slots[n->peer[i].seat];
		w.size = 5;
		put(&w, (uint64_t)n->peer[i].slot, 1); put(&w, n->round, 1);
		for (int k = 0; k < NET_PLAYERS; k++) put_name(&w, n->names[k]);
		memcpy(w.data + w.size, data, size); w.size += size;
		net_send(&n->peer[i], MSG_RESUME, &w);
	}
	SDL_free(w.data);
	SDL_free(data);
	return nullptr;
}

static void type_name(const bool on) {
	if (!state.video.window) return;
	if (on) SDL_StartTextInput(state.video.window);
	else SDL_StopTextInput(state.video.window);
}

static void choose_save(const int i) {
	auto s = &state.saves;
	if (i < 0 || i >= s->count) return;
	s->chosen = i;
	SDL_strlcpy(s->name, s->list[i].name, SAVE_NAME);
	s->fresh = true;
}

static void open_saves(const bool save) {
	auto s = &state.saves;
	const bool game = state.ui.screen == SCREEN_GAME;
	s->back = game ? state.game.dialog : DIALOG_NONE;
	s->question = SPOT_NONE;
	s->name[0] = 0;
	state.mp.spots = 0; state.mp.pressed = state.mp.open = -1;
	state.mp.scenarios = state.mp.bar.held = false;
	list_saves();
	choose_save(s->chosen);
	if (!game) { set_screen(SCREEN_LOAD); return; }
	open_dialog(save ? DIALOG_SAVE : DIALOG_LOAD);
	type_name(save);
}

static void close_saves(void) {
	type_name(false);
	state.mp.spots = 0;
	if (state.ui.screen == SCREEN_LOAD) open_menu(SCREEN_SINGLE);
	else open_dialog(state.saves.back);
}

static void notice(const int text, const char *english) {
	SDL_strlcpy(state.mp.notice, localized(STR_MESSAGES, text, english), sizeof(state.mp.notice));
}

// spaces at the end do not count, upper and lower case are the same name
static int find_save(void) {
	auto s = &state.saves;
	for (size_t k = SDL_strlen(s->name); k > 0 && s->name[k - 1] == ' '; k--) s->name[k - 1] = 0;
	for (int i = 0; i < s->count; i++) if (!SDL_strcasecmp(s->list[i].name, s->name)) return i;
	return -1;
}

static void store_game(const bool confirmed) {
	auto s = &state.saves;
	const int found = find_save();
	if (!s->name[0]) return;
	if (found >= 0 && !confirmed) { s->chosen = found; s->question = SPOT_STORE; return; }
	int slot = found >= 0 ? s->list[found].slot : 0;
	SDL_PathInfo info;
	while (found < 0 && slot < SAVE_SLOTS && SDL_GetPathInfo(save_path(slot, "sav"), &info)) slot++; // files of other versions are kept
	if (slot >= SAVE_SLOTS) { notice(25, "There are too many saved games."); return; }
	const bool won = s->back == DIALOG_VICTORY;
	if (!save_game(slot, s->name, won ? DIALOG_VICTORY : DIALOG_NONE)) { notice(21, "The game cannot be saved."); return; }
	s->back = DIALOG_NONE; // the game goes on
	close_saves();
	if (won) open_stats(true); // the window for the victory is closed too
}

static void click_saves(const spot_t p) {
	auto s = &state.saves;
	const bool chosen = s->chosen >= 0 && s->chosen < s->count;
	switch (p.what) {
		case SPOT_SAVED: choose_save(p.arg); break;
		case SPOT_STORE: store_game(false); break;
		case SPOT_LOAD:
			if (!chosen) break;
			if (state.net.active) {
				const char *error = host_resume(s->list[s->chosen].slot);
				if (error) SDL_strlcpy(state.mp.notice, error, sizeof(state.mp.notice));
			} else if (load_game(s->list[s->chosen].slot)) type_name(false);
			else notice(22, "The game cannot be loaded.");
			break;
		case SPOT_DELETE: if (chosen) s->question = SPOT_DELETE; break;
		case SPOT_ABORT: close_saves(); break;
		case SPOT_NO: s->question = SPOT_NONE; break;
		case SPOT_YES: {
			const int question = s->question;
			s->question = SPOT_NONE;
			if (question == SPOT_STORE) { store_game(true); break; }
			if (!chosen) break;
			SDL_RemovePath(save_path(s->list[s->chosen].slot, "sav"));
			s->name[0] = 0;
			list_saves();
			choose_save(s->chosen);
			break;
		}
	}
}

// the visible rows of the list
static int saves_layout(void) { return state.ui.screen == SCREEN_LOAD ? REZ_LAYOUT_LOAD_MENU : state.game.dialog == DIALOG_SAVE ? REZ_LAYOUT_SAVE : REZ_LAYOUT_LOAD; }
static int saves_rows(void) { return (layout_rect(saves_layout(), saves_layout() == REZ_LAYOUT_SAVE ? 4 : 3).h - 4) / ROW_H; }

static void saves_key(const SDL_Keycode key) {
	auto s = &state.saves;
	const bool enter = key == SDLK_RETURN || key == SDLK_KP_ENTER, save = saves_layout() == REZ_LAYOUT_SAVE;
	if (s->question) {
		if (enter) click_saves((spot_t){ .what = SPOT_YES }); // letters arrive as text, otherwise they would also end up in the name
		else if (key == SDLK_ESCAPE) click_saves((spot_t){ .what = SPOT_NO });
		return;
	}
	if (key == SDLK_ESCAPE || (!save && key == SDLK_A)) close_saves();
	else if (enter || (!save && key == SDLK_L)) click_saves((spot_t){ .what = save ? SPOT_STORE : SPOT_LOAD });
	else if (key == SDLK_UP || key == SDLK_DOWN) {
		choose_save(s->chosen < 0 ? 0 : s->chosen + (key == SDLK_DOWN ? 1 : -1));
		state.mp.scroll = clampi(state.mp.scroll, s->chosen - saves_rows() + 1, SDL_max(s->chosen, 0));
	} else if (save && key == SDLK_BACKSPACE && s->name[0]) {
		s->name[SDL_strlen(s->name) - 1] = 0;
		s->fresh = false; s->chosen = -1;
	} else if (save && key == SDLK_DELETE) click_saves((spot_t){ .what = SPOT_DELETE });
}

static void layout_button(const int layout, const int record, const char *text, const int what, const bool enabled) {
	const SDL_Rect r = layout_rect(layout, record);
	mp_button(r.x, r.y, r.w, text, what, enabled);
}

// the windows of the original: saving, loading during a game and loading from the menu
static void draw_saves(void) {
	auto s = &state.saves;
	const int layout = saves_layout(), base = layout == REZ_LAYOUT_SAVE ? 4 : 3, rows = saves_rows();
	const SDL_Rect box = layout_rect(layout, 0), list = layout_rect(layout, base), bar = layout_rect(layout, base + 1);
	state.mp.spots = 0;
	if (state.ui.screen == SCREEN_GAME) draw_box(box.x, box.y, box.w, box.h);
	const char *title = base == 4 ? game_text(STR_SAVE, 4) : game_text(STR_LOAD, 3);
	const SDL_Rect head = layout_rect(layout, base == 4 ? 7 : 5);
	draw_text(ids->font, head.x + (head.w - text_width(ids->font, title)) / 2, head.y + 1, title, state.ui.screen == SCREEN_GAME ? TEXT_GAME : TEXT_WHITE);

	if (base == 4) {
		const SDL_Rect field = layout_rect(layout, 6);
		if (s->question || state.mp.notice[0]) { draw_field(field.x, field.y, field.w, false); label(field.x + 4, field.y + 4, s->name, TEXT_YELLOW); }
		else draw_input(field.x, field.y, field.w, s->name);
	}
	state.mp.scroll = clampi(state.mp.scroll, 0, SDL_max(s->count - rows, 0));
	draw_scrollbar(bar.x, list.y, rows * ROW_H + 4, s->count - rows);
	draw_rows(list.x, list.y, list.w, rows, true);
	for (int i = 0; i < rows && state.mp.scroll + i < s->count; i++) {
		const int k = state.mp.scroll + i;
		draw_text(ids->font + 1, list.x + 6, list.y + 6 + i * ROW_H, s->list[k].name, (k == s->chosen) == (skin() != 0) ? TEXT_WHITE : TEXT_YELLOW); // humans have white text
		add_spot(list.x, list.y + 2 + i * ROW_H, list.w, ROW_H, SPOT_SAVED, k);
	}
	const bool chosen = s->chosen >= 0;
	if (base == 4) {
		layout_button(layout, 1, game_text(STR_SAVE, 1), SPOT_STORE, s->name[0]);
		layout_button(layout, 2, game_text(STR_SAVE, 2), SPOT_DELETE, chosen);
		layout_button(layout, 3, game_text(STR_SAVE, 3), SPOT_ABORT, true);
	} else {
		layout_button(layout, 1, game_text(STR_LOAD, 1), SPOT_LOAD, chosen);
		layout_button(layout, 2, game_text(STR_LOAD, 2), SPOT_ABORT, true);
	}

	if (!s->question || !chosen) return;
	state.mp.spots = 0; // only the question can be answered
	const SDL_Rect ask = layout_rect(REZ_LAYOUT_QUESTION, 0), about = layout_rect(REZ_LAYOUT_QUESTION, 3);
	draw_box(ask.x, ask.y, ask.w, ask.h);
	const char *text = game_text(STR_MESSAGES, s->question == SPOT_STORE ? 23 : 24), *mark = SDL_strstr(text, "%s");
	char line[200];
	SDL_snprintf(line, sizeof(line), "%.*s%s%s", mark ? (int)(mark - text) : 0, text, s->list[s->chosen].name, mark ? mark + 2 : "?");
	draw_wrapped(ids->font + 1, state.ui.screen == SCREEN_GAME ? TEXT_GAME : TEXT_YELLOW, about.x, about.y, about.w, 16, line);
	layout_button(REZ_LAYOUT_QUESTION, 1, game_text(STR_QUESTION, 1), SPOT_YES, true);
	layout_button(REZ_LAYOUT_QUESTION, 2, game_text(STR_QUESTION, 2), SPOT_NO, true);
}



//==[[ Statistics Routines ]]===========================================================================================

// the texts of the original have spaces at the end
static void trim(char *s) { for (size_t k = SDL_strlen(s); k > 0 && s[k - 1] == ' '; k--) s[k - 1] = 0; }

// the nation of a player, in a match the name takes its place
static void stats_name(const int player, char *name, const size_t size) {
	const auto n = &state.net;
	const auto g = &state.game;
	static const uint8_t nations[NET_PLAYERS] = { 47, 43, 49, 53, 55, 51, 45, 57 }; // of the humans, the clan of the orcs follows
	const bool own = player == g->player;
	char relation[32];
	SDL_strlcpy(name, n->active ? g->names[player] : "", size);
	if (*name && own) return;
	if (!*name) SDL_strlcpy(name, game_text(STR_NATIONS, nations[player] + g->nation[player]), size);
	trim(name);
	SDL_strlcpy(relation, game_text(STR_NATIONS, own ? 31 : (n->active ? g->allied[g->player] >> player & 1 : g->ally[player]) ? 33 : 32), sizeof(relation));
	trim(relation);
	SDL_strlcat(name, " - ", size); SDL_strlcat(name, relation, size);
}

static int stats_kind(void) { return SDL_max(state.stats.players - 1, 0) / 2; }

// find a record of a layout by its number, 0 if there is none
static int find_record(const int layout, const int number) {
	const blob_t b = res(ARC_REZ, layout);
	for (size_t p = 72; p + 72 <= b.size; p += 72) if (rds16(b, p + 26) == number) return (int)(p / 72);
	return 0;
}

// The game is over. The numbers are copied because the connection to the other players ends here.
static void open_stats(const bool won) {
	auto g = &state.game;
	auto s = &state.stats;
	SDL_zerop(s);
	s->won = won; s->cheated = g->cheated;
	s->campaign = !state.net.active && !state.net.custom;
	s->score = (s->campaign ? g->score : 0) + g->points[g->player] + (won ? VICTORY_POINTS : 0);
	if (s->campaign && won) state.score = s->score; // a lost mission starts again with the old one
	int number[STATS][PLAYERS] = {};
	for (int i = 0; i < PLAYERS; i++) for (int k = 0; k < STATS; k++) number[k][i] = g->stat[i][k];
	for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i];
		if (u->used && !u->dying && !u->built) number[is_building(u->type) ? STAT_BUILDINGS : STAT_UNITS][u->owner]++;
	}
	for (int n = -1; n < NET_PLAYERS; n++) {
		const int i = n < 0 ? g->player : n;
		if (i >= NET_PLAYERS || (n >= 0 && (i == g->player || !(g->roster >> i & 1)))) continue;
		auto p = &s->player[s->players++];
		p->number = i;
		stats_name(i, p->name, sizeof(p->name));
		for (int k = 0; k < STATS; k++) { p->value[k] = number[k][i]; s->most[k] = SDL_max(s->most[k], number[k][i]); }
	}
	if (state.net.active) net_close();
	if (!ids->full || (state.secrets & SECRET_SKIP)) { close_stats(); return; } // the shareware has no pictures for it
	set_screen(SCREEN_STATS);
	const int layout = REZ_LAYOUT_STATS + stats_kind(), button = find_record(layout, -2);
	static char text[32];
	SDL_snprintf(text, sizeof(text), "w\x04W\x01%s", game_text(STR_STATS, 1) + 1);
	if (button) add_layout_button(layout, button, text, ACT_CONTINUE, true);
}

// Texts which move upwards: start one, its height tells when it is gone.
static void start_scroll(const int layout, const int record, const int pitch, const char *text) {
	set_clip(0, 0, 0, 0); // only measured
	state.ui.scroll = draw_wrapped(ids->font, TEXT_BOOK, 0, 0, layout_rect(layout, record).w, pitch, text);
	set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
	state.ui.scrolled = state.ui.ticks;
}

static int scroll_way(void) { return (state.ui.ticks - state.ui.scrolled) * 3 / 5; }
static bool scroll_done(const int layout, const int record) { return scroll_way() > layout_rect(layout, record).h + state.ui.scroll; }

static void draw_scroll(const int layout, const int record, const int pitch, const char *text) {
	const SDL_Rect r = layout_rect(layout, record);
	set_clip(r.x, r.y, r.w, r.h);
	draw_wrapped(ids->font, TEXT_BOOK, r.x, r.y + r.h - scroll_way(), r.w, pitch, text);
	set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
}

enum { ENDING_PITCH = 29, CREDITS_PITCH = 25 };

static void open_ending(void) { play_video(VIDEO_ENDING + state.game.race); }

static void open_last_words(void) {
	set_screen(SCREEN_ENDING);
	state.ui.credits = false;
	start_scroll(REZ_LAYOUT_ENDING, 1, ENDING_PITCH, game_text(STR_ENDING, state.game.race));
	read_aloud(SPEECH_ENDING + state.game.race, SPEECH_ENDING + state.game.race + 1);
}

// is the narrator still speaking
static bool is_reading(void) { return state.audio.voices[0] && SDL_GetAudioStreamQueued(state.audio.voices[0]) > 0; }

// the last words are followed by the credits on the same picture and these by the main menu
static void skip_ending(void) {
	if (state.ui.credits) { open_menu(SCREEN_MENU); return; }
	hush();
	state.ui.credits = true;
	start_scroll(REZ_LAYOUT_ENDING, 1, CREDITS_PITCH, game_text(STR_CREDITS + 1, 0));
}

static void open_credits(void) {
	static char text[32];
	set_screen(SCREEN_CREDITS);
	SDL_snprintf(text, sizeof(text), "w\x04W\x01%s", game_text(STR_CREDITS, 1) + 1);
	add_layout_button(REZ_LAYOUT_CREDITS, 1, text, ACT_BACK, true);
	start_scroll(REZ_LAYOUT_CREDITS, 2, CREDITS_PITCH, game_text(STR_CREDITS + 1, 0));
}

static void draw_credits(void) {
	set_palette(res(ARC_REZ, ids->book_pal));
	draw_image(ARC_REZ, ids->book, 0, 0);
	draw_scroll(REZ_LAYOUT_CREDITS, 2, CREDITS_PITCH, game_text(STR_CREDITS + 1, 0));
	draw_stone_button();
}

// the campaign goes on with the next mission after a victory and with the same one after a defeat
static void close_stats(void) {
	const int race = state.game.race;
	if (!state.stats.campaign) { state.net.custom = false; open_menu(SCREEN_MENU); return; }
	if (state.stats.won) {
		const int next = mission_map(race) + 2;
		if (state.mission + 1 >= MISSIONS || next >= state.data[ARC_MAIN].count || !pud_chunk(res(ARC_MAIN, next), "DIM ").size) {
			if (ids->full) open_ending();
			else open_menu(SCREEN_MENU);
			return;
		}
		state.mission++;
	}
	open_mission(race);
}

// The numbers appear one after the other and count up. Returns what is visible of one at a step, -1 for nothing yet.
static int stats_count(const int step, const int start, const int value, const int most, const int steps) {
	if (step < start) return -1;
	return (int)SDL_min((int64_t)value, (int64_t)(step - start) * SDL_max(most / steps, 1));
}

static int stats_column(const int step, const int k, const int value) { return stats_count(step, (4 + k) * STATS_PAUSE, value, state.stats.most[k], STATS_STEPS); }
static int stats_score(const int step) { return stats_count(step, 3 * STATS_PAUSE, state.stats.score, state.stats.score, 10); }

static void stats_sound(void) {
	if (state.ui.ticks % STATS_TICKS) return;
	const auto s = &state.stats;
	const int step = state.ui.ticks / STATS_TICKS;
	if (step % STATS_PAUSE == 0 && step >= STATS_PAUSE && step < (4 + STATS) * STATS_PAUSE) play_wave(2, ARC_MAIN, SFX_STATS + 1);
	bool counting = step > 3 * STATS_PAUSE && stats_score(step) != stats_score(step - 1);
	for (int k = 0; k < STATS; k++) counting |= step > (4 + k) * STATS_PAUSE && stats_column(step, k, s->most[k]) != stats_column(step - 1, k, s->most[k]);
	if (counting) play_wave(1, ARC_MAIN, SFX_STATS);
}

static void stats_text(const int layout, const int number, const char *text, const int style) {
	const int record = find_record(layout, number);
	if (!record) return;
	const bool large = rd16(res(ARC_REZ, layout), (size_t)record * 72 + 24) & 0x800;
	const int font = ids->font + !large;
	const SDL_Rect r = layout_rect(layout, record);
	draw_text(font, r.x + (r.w - text_width(font, text)) / 2, r.y + (r.h - (int)rd8(res(ARC_MAIN, font), 7)) / 2, text, style);
}

static void draw_stats(void) {
	enum { BLACK = 5, FRAME = 0xfb };
	static const uint8_t colors[NET_PLAYERS] = { 0xf0, 0xf1, 0xf7, 0xf4, 0xf3, 0xf6, 0xf2, 0xf5 };
	static const int limits[RANKS] = { 2000, 5000, 8000, 18000, 28000, 40000, 55000, 70000, 85000, 105000, 125000, 145000, 165000, 185000, 205000, 230000, 255000, 280000, 300000 };
	const auto s = &state.stats;
	const int race = state.game.race, step = state.ui.ticks / STATS_TICKS, image = (s->won ? 0 : 2) + race;
	const int layout = REZ_LAYOUT_STATS + stats_kind(), table = STR_STATS + stats_kind(), first = find_record(layout, -2) ? 2 : 1; // the text of the button comes before the others
	set_palette(res(ARC_MAIN, RES_STATS_PAL + image));
	draw_image(ARC_MAIN, RES_STATS + image, 0, 0);
	char text[32];
	int rank = 0;
	while (rank < RANKS - 1 && s->score >= limits[rank]) rank++;
	for (int i = 0; i < 3; i++) if (step >= (i + 1) * STATS_PAUSE) stats_text(layout, 68 + i, game_text(table, first + i), TEXT_YELLOW);
	if (step >= STATS_PAUSE) stats_text(layout, 1, game_text(STR_RANKS, s->won ? 40 : 39), TEXT_WHITE);
	if (step >= 2 * STATS_PAUSE) stats_text(layout, 2, game_text(STR_RANKS, s->cheated ? 38 : rank * 2 + race), TEXT_WHITE);
	if (step >= 3 * STATS_PAUSE) {
		SDL_snprintf(text, sizeof(text), "%d", stats_score(step));
		stats_text(layout, 3, text, TEXT_WHITE);
	}
	for (int i = 0; i < s->players; i++) stats_text(layout, 4 + i, s->player[i].name, TEXT_WHITE);
	for (int k = 0; k < STATS; k++) {
		if (step < (4 + k) * STATS_PAUSE) break;
		stats_text(layout, 71 + k, game_text(table, first + 3 + k), TEXT_YELLOW);
		for (int i = 0; i < s->players; i++) {
			const int value = stats_column(step, k, s->player[i].value[k]);
			const SDL_Rect r = layout_rect(layout, find_record(layout, 12 + k * 8 + i));
			fill_rect(r.x, r.y, r.w, r.h, BLACK);
			draw_rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, FRAME);
			if (value > 0) fill_rect(r.x + 3, r.y + 3, SDL_max((int)((int64_t)value * (r.w - 6) / s->most[k]), 1), r.h - 6, colors[s->player[i].number]);
			SDL_snprintf(text, sizeof(text), "%d", value);
			stats_text(layout, 12 + k * 8 + i, text, TEXT_WHITE);
		}
	}
	draw_stone_button();
}

static void draw_ending(void) {
	const int race = state.game.race;
	set_palette(res(ARC_REZ, REZ_ENDING_PAL + race));
	draw_image(ARC_REZ, REZ_ENDING + race, 0, 0);
	if (state.ui.credits) draw_scroll(REZ_LAYOUT_ENDING, 1, CREDITS_PITCH, game_text(STR_CREDITS + 1, 0));
	else draw_scroll(REZ_LAYOUT_ENDING, 1, ENDING_PITCH, game_text(STR_ENDING, race));
}

// one step of the game, the map is scrolled with the arrow keys or the borders of the screen
static void update_game(void) {
	if (state.ui.fade < FADE_TICKS) state.ui.fade++;
	state.ui.ticks++;
	if (state.ui.screen == SCREEN_TITLE && state.ui.ticks >= TITLE_TICKS) open_menu(SCREEN_MENU);
	if (state.ui.screen == SCREEN_ACT && state.ui.ticks >= ACT_END) end_act();
	if (state.ui.screen == SCREEN_STATS) stats_sound();
	if (state.ui.screen == SCREEN_CREDITS && scroll_done(REZ_LAYOUT_CREDITS, 2)) open_menu(SCREEN_MENU);
	if (state.ui.screen == SCREEN_ENDING && scroll_done(REZ_LAYOUT_ENDING, 1) && (state.ui.credits || !is_reading())) skip_ending();
	if (state.ui.screen == SCREEN_MENU && ids->full && !state.mp.notice[0] && ++state.demo.idle >= DEMO_WAIT) start_demo();
	if (state.demo.active && state.ui.screen == SCREEN_GAME && state.ui.ticks >= DEMO_TICKS) start_demo();
	drag_slider();
	auto g = &state.game;
	net_poll();
	if (state.ui.screen != SCREEN_GAME || (g->dialog && !state.net.active)) return;
	if (state.net.active && !net_turn()) return; // wait for the others
	const int dialog = g->dialog;
	g->tick++;
	if (g->message_ticks) g->message_ticks--;
	if (g->mark_ticks) g->mark_ticks--;
	update_missiles();
	update_blasts();
	update_effects();
	update_runes();
	if (g->target_ticks) g->target_ticks--;
	for (int i = 0; i < g->units; i++) if (g->unit[i].used) update_unit(i);
	update_computer();
	update_sight();
	if (state.demo.active) return; // nobody wins and nothing scrolls
	if (g->tick % TICK_RATE == 0) check_goal();
	if (g->dialog != dialog) open_dialog(g->dialog);

	if (state.input.minimap || state.input.dragging) return;
	// keys and mouse have their own scroll speed
	const int keys = 2 + SCROLL_STEP * state.settings.key_scroll / SLIDER_MAX, mouse = 2 + SCROLL_STEP * state.settings.mouse_scroll / SLIDER_MAX;
	int dx = (state.input.east - state.input.west) * keys, dy = (state.input.down - state.input.up) * keys;
	if (!dx && state.input.inside) dx = ((state.input.x >= VIDEO_WIDTH - 2) - (state.input.x <= 1)) * mouse;
	if (!dy && state.input.inside) dy = ((state.input.y >= VIDEO_HEIGHT - 2) - (state.input.y <= 1)) * mouse;
	if (dx || dy) move_camera(g->cam_x + SDL_min(dx, SCROLL_STEP), g->cam_y + SDL_min(dy, SCROLL_STEP));
}


//==[[ SDL Lifecycle Routines ]]========================================================================================

// run the game logic with a fixed rate
static void update_ticks(void) {
	const uint64_t now = SDL_GetTicks(), passed = now - state.time.last;
	state.time.last = now;
	if (state.core.paused && !state.net.active) return; // a match does not wait
	state.time.accumulator += passed < TICK_LIMIT ? passed : TICK_LIMIT;
	// the game speed changes the length of a tick, the menus stay as they are
	const uint64_t tick = state.ui.screen == SCREEN_GAME ? TICK_TIME * 10 / (4 + (state.demo.active ? DEMO_SPEED : state.net.active ? state.net.speed : state.settings.speed)) : TICK_TIME;
	for (; state.time.accumulator >= tick; state.time.accumulator -= tick) {
		state.time.tick++;
		update_game();
	}
}

// initialize the whole engine
SDL_AppResult SDL_AppInit(void **appstate, int argc, char **argv) {
	(void)appstate;

	// core system
	state = (struct state_t){ .core.running = true, .music.track = -1 };
	if (setjmp(state.core.error)) return SDL_APP_FAILURE;
	if (!SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_EVENTS)) fail("SDL_Init() error: %s", SDL_GetError());

	// original data
	const char *data = nullptr, *map = nullptr, *join = nullptr;
	int players = 0, port = NET_PORT, side = -1;
	for (int i = 1; i < argc; i++) {
		const char *next = i + 1 < argc ? argv[i + 1] : nullptr;
		if (next && !SDL_strcmp(argv[i], "--host")) map = argv[++i];
		else if (next && !SDL_strcmp(argv[i], "--join")) join = argv[++i];
		else if (next && !SDL_strcmp(argv[i], "--players")) players = SDL_atoi(argv[++i]);
		else if (next && !SDL_strcmp(argv[i], "--port")) port = SDL_atoi(argv[++i]);
		else if (next && !SDL_strcmp(argv[i], "--race")) side = !SDL_strcasecmp(argv[++i], "orc");
		else data = argv[i];
	}
	open_archives(data);
	load_instruments();
	char *pref = SDL_GetPrefPath("echoes", "war2");
	if (pref) SDL_strlcpy(state.core.pref, pref, sizeof(state.core.pref));
	SDL_free(pref);
	load_settings();

	// initialize audio system, the game works without it
	const SDL_AudioSpec have = { .format = SDL_AUDIO_S16, .freq = AUDIO_RATE, .channels = 1 };
	if ((state.audio.device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr))) {
		state.audio.stream = SDL_CreateAudioStream(&have, nullptr);
		if (state.audio.stream && !SDL_BindAudioStream(state.audio.device, state.audio.stream)) fail("SDL_BindAudioStream() error: %s", SDL_GetError());
		state.audio.music_stream = SDL_CreateAudioStream(&have, nullptr);
		if (state.audio.music_stream && !SDL_BindAudioStream(state.audio.device, state.audio.music_stream)) fail("SDL_BindAudioStream() error: %s", SDL_GetError());
		for (int i = 0; i < VOICES; i++) {
			state.audio.voices[i] = SDL_CreateAudioStream(&have, nullptr);
			if (state.audio.voices[i] && !SDL_BindAudioStream(state.audio.device, state.audio.voices[i])) fail("SDL_BindAudioStream() error: %s", SDL_GetError());
		}
	}

	apply_settings();

	// determine best window resolution for this computer
	const SDL_DisplayMode *dm = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
	int w = VIDEO_WIDTH, h = VIDEO_HEIGHT;
	if (dm) {
		// no whole multiple is needed, the pixel art scaling takes care of it
		const float factor = SDL_max(SDL_min((dm->w * 0.8f) / VIDEO_WIDTH, (dm->h * 0.8f) / VIDEO_HEIGHT), 1.0f);
		w = (int)(VIDEO_WIDTH * factor); h = (int)(VIDEO_HEIGHT * factor);
	}

	// initialize the video system
	if (!(state.video.window = SDL_CreateWindow("Warcraft II - Tides of Darkness", w, h, SDL_WINDOW_RESIZABLE))) fail("SDL_CreateWindow() error: %s", SDL_GetError());
	if (!(state.video.renderer = SDL_CreateRenderer(state.video.window, nullptr))) fail("SDL_CreateRenderer() error: %s", SDL_GetError());
	if (!(state.video.texture = SDL_CreateTexture(state.video.renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, VIDEO_WIDTH, VIDEO_HEIGHT))) fail("SDL_CreateTexture() error: %s", SDL_GetError());
	SDL_SetRenderVSync(state.video.renderer, 1);
	if (!SDL_SetRenderLogicalPresentation(state.video.renderer, VIDEO_WIDTH, VIDEO_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX)) fail("SDL_SetRenderLogicalPresentation() error: %s", SDL_GetError());
	if (!SDL_SetTextureScaleMode(state.video.texture, SDL_SCALEMODE_PIXELART)) fail("SDL_SetTextureScaleMode() error: %s", SDL_GetError());
	SDL_HideCursor();
	if (map || join) net_open(join, map, players, port, side);
	else play_video(VIDEO_LOGO);

	state.time.last = SDL_GetTicks();
	return SDL_APP_CONTINUE;
}

// shutdown the whole engine
void SDL_AppQuit(void *appstate, SDL_AppResult result) {
	(void)appstate;
	if ((result == SDL_APP_FAILURE) && state.core.message[0]) {
		fprintf(stderr, "%s\n", state.core.message);
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Error!", state.core.message, state.video.window);
	}
	net_close();
	stop_video();
	if (state.audio.stream) SDL_DestroyAudioStream(state.audio.stream);
	if (state.audio.music_stream) SDL_DestroyAudioStream(state.audio.music_stream);
	for (int i = 0; i < VOICES; i++) if (state.audio.voices[i]) SDL_DestroyAudioStream(state.audio.voices[i]);
	if (state.audio.device) SDL_CloseAudioDevice(state.audio.device);
	if (state.video.texture) SDL_DestroyTexture(state.video.texture);
	if (state.video.renderer) SDL_DestroyRenderer(state.video.renderer);
	if (state.video.window) SDL_DestroyWindow(state.video.window);
	close_archives();
	SDL_Quit();
}

// handle all SDL events
SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event) {
	(void)appstate;
	if (setjmp(state.core.error)) return SDL_APP_FAILURE;
	SDL_ConvertEventToRenderCoordinates(state.video.renderer, event);
	switch (event->type) {
		case SDL_EVENT_QUIT:
			return SDL_APP_SUCCESS;
		case SDL_EVENT_WINDOW_FOCUS_LOST:
			state.core.paused = true;
			state.input.inside = state.input.minimap = state.input.dragging = false;
			state.input.up = state.input.down = state.input.west = state.input.east = false;
			if (state.audio.device) SDL_PauseAudioDevice(state.audio.device);
			SDL_SetTextureColorMod(state.video.texture, 127, 127, 127);
			break;
		case SDL_EVENT_WINDOW_FOCUS_GAINED:
			state.core.paused = false;
			state.smk.next = SDL_GetTicksNS();
			if (state.audio.device) SDL_ResumeAudioDevice(state.audio.device);
			SDL_SetTextureColorMod(state.video.texture, 255, 255, 255);
			break;
		case SDL_EVENT_WINDOW_MOUSE_LEAVE:
			state.input.inside = false;
			break;
		case SDL_EVENT_MOUSE_MOTION:
			if (SDL_GetWindowRelativeMouseMode(state.video.window)) set_mouse(state.input.fx + event->motion.xrel, state.input.fy + event->motion.yrel);
			else set_mouse(event->motion.x, event->motion.y);
			break;
		case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP:
			if (!SDL_GetWindowRelativeMouseMode(state.video.window)) set_mouse(event->button.x, event->button.y);
			handle_button(event->button.button == SDL_BUTTON_LEFT, event->type == SDL_EVENT_MOUSE_BUTTON_DOWN);
			break;
		case SDL_EVENT_TEXT_INPUT:
			mp_text(event->text.text);
			break;
		case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: {
			const bool down = event->type == SDL_EVENT_KEY_DOWN;
			if (event->key.key == SDLK_PRINTSCREEN || (event->key.key == SDLK_P && (event->key.mod & SDL_KMOD_GUI))) { // many keyboards have no such key
				if (down && !event->key.repeat) save_screen();
				break;
			}
			if (down && ((event->key.key == SDLK_F11 && !can_save_game()) || (event->key.key == SDLK_RETURN && (event->key.mod & SDL_KMOD_ALT)))) {
				SDL_SetWindowFullscreen(state.video.window, !(SDL_GetWindowFlags(state.video.window) & SDL_WINDOW_FULLSCREEN));
				break;
			}
			handle_key(event->key.key, down, event->key.repeat);
			break;
		}
	}
	return SDL_APP_CONTINUE;
}

// handle a single frame
SDL_AppResult SDL_AppIterate(void *appstate) {
	(void)appstate;
	if (state.core.message[0]) return SDL_APP_FAILURE;
	if (!state.core.running) return SDL_APP_SUCCESS;
	if (setjmp(state.core.error)) return SDL_APP_FAILURE;
	update_mouse();
	update_ticks();
	update_smk();
	update_music();
	draw_screen();
	update_video();
	return SDL_APP_CONTINUE;
}
