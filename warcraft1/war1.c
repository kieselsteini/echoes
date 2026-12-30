/*
========================================================================================================================

	war1.c - an engine for the original Warcraft data files, written by Sebastian Steinhauer <s.steinhauer@yahoo.de>

	Graphics, maps, sounds, music and mission texts are all decoded at runtime from the original DATA.WAR, which
	is searched in the current directory, ./data, next to the program and in the preferences directory.
	The other *.WAR files next to it are cutscenes, they are optional and will be skipped when they are missing.
	The unit statistics, messages and AdLib instruments of the original program are included as tables in this file.

	This is free and unencumbered software released into the public domain under the Unlicense.
	See the file UNLICENSE or <https://unlicense.org>.

========================================================================================================================
*/
//==[[ Headers / Defines / Types / State ]]=============================================================================

// standard C headers
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <setjmp.h>
#include <math.h>

// SDL3 headers
#include <SDL3/SDL.h>
#include <SDL3_net/SDL_net.h>
#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL_main.h>

// various defines for engine
enum {
	TICK_RATE = 30, // game ticks per second
	TICK_TIME = 1000 / TICK_RATE, // time for a single game tick

	VIDEO_WIDTH = 320, // video width in pixels
	VIDEO_HEIGHT = 200, // video height in pixels
	SCREEN_HEIGHT = 240, // the 200 lines were stretched to a 4:3 screen, so pixels are higher than wide
	VIDEO_SCALE = 2, // the frame buffer has this multiple of the resolution, for the map in high resolution
	SHADE_RED = 1, FOG_LEVELS = 4, SHADES = SHADE_RED + 1 + FOG_LEVELS, // behind a dialog and steps into the fog of war
	SIGHT = 5, FAR_SIGHT = 9, FAR_SIGHT_TICKS = 30 * 10, // radius of the view, the far seeing spell lasts 10 seconds

	AUDIO_RATE = 22050, // audio mixing rate
	AUDIO_BUFFER = 1024 * 2, // samples to keep queued
	AUDIO_CHUNK = 256, // samples mixed at once
	AUDIO_VOICES = 8, // number of concurrent sound effects
	MUSIC_VOICES = 18, // number of FM voices
	MUSIC_RATE = 120, // XMIDI ticks per second

	RES_MAX = 1024, // maximum entries of an archive
	MAP_SIZE = 64, // width and height of a map in tiles
	MAP_CELLS = MAP_SIZE * MAP_SIZE,
	TILE = 16, // size of a tile in pixels
	TILES_MAX = 512,

	VIEW_X = 72, VIEW_Y = 12, // position of the map viewport
	VIEW_W = 240, VIEW_H = 176,
	MINI_X = 3, MINI_Y = 6, // position of the minimap

	PLAYERS = 5, // the first one or two are humans, then up to three computer players, 4 = neutral
	NEUTRAL = 4,
	UNITS_MAX = 600,
	SHOTS_MAX = 128,
	PATH_MAX_LEN = 24,
	SELECT_MAX = 4,
	DELIVER_TICKS = TICK_RATE * 3 / 2, // time inside of the town hall after delivering gold or lumber
	BUTTONS_MAX = 6,

	AI_FIRST_WAVE = TICK_RATE * 60 * 4, // time until the first attack
	AI_WAVE_TICKS = TICK_RATE * 100, // time between two attacks
	AI_WAVE_MAX = 14, // soldiers in the biggest wave
	AI_DEFENDERS = 8, // soldiers sent against an intruder every second

	SAVE_VERSION = 2,
	SAVE_SLOTS = 7, SAVE_NAME = 19, // the name is stored behind the game, including the zero
	SAVES_X = 52, SAVES_Y = 23, // position of the dialog for the save games
	COMMANDS_MAX = 32,
	MAPS_SHARED = 14, // the first custom maps have places for two players

	NET_PORT = 11994,
	NET_VERSION = 1, // has to be changed with everything that influences the game
	NET_PACKET = 1024, // maximum size of a message
	TURN_TICKS = 3, // the computers are exchanging their commands once per turn
	TURN_DELAY = 2, // commands are executed some turns later, so there is time to transfer them
	TURNS_MAX = 8,
};

// indices of resources inside of DATA.WAR
enum {
	RES_BRIEF_ORC = 432, RES_BRIEF_HUMAN = 444,
	RES_VOICE_HUMAN = 551, RES_VOICE_ORC = 563,
	RES_SCENARIO = 117, RES_CUSTOM = 168,
	RES_RACE_PAL = 210, RES_PALETTE = 217, // the upper half of the palette depends on the race
	RES_FONT_BIG = 213, RES_FONT = 214,
	RES_TOPBAR = 218, RES_RIGHTBAR = 220, RES_BOTTOMBAR = 222, RES_MINIMAP = 224, RES_PANEL = 226,
	RES_DIALOG = 233, RES_DIALOG_QUIT = 235, RES_SLOT = 237, RES_DIALOG_SAVES = 249, RES_DIALOG_WIDE = 243, RES_BUTTON = 239, RES_BUTTON_SMALL = 241, RES_ARROW_LEFT = 244, RES_ARROW_RIGHT = 246,
	RES_TXT_TITLE = 259, RES_TITLE_PAL = 260, RES_TITLE = 261,
	RES_CURSOR = 263, RES_CURSOR_NO = 265, RES_CURSOR_TARGET = 266, RES_CURSOR_ZOOM = 268, RES_CURSOR_SCROLL = 271, // eight directions, clockwise from up
	RES_SPR_UNITS = 279, RES_SPR_BUILDINGS = 307, RES_SPR_CORPSE = 326, RES_SPR_WOOD = 327, RES_SPR_GOLD = 329,
	RES_SPR_SITES = 331, RES_SPR_FIREBALL = 347, RES_SPR_ROCK = 348, RES_SPR_ARROW = 349, RES_SPR_CLOUD = 350,
	RES_SPR_BURN_SMALL = 352, RES_SPR_BURN = 353, RES_SPR_EXPLODE = 354, RES_SPR_HEAL = 355, RES_SPR_COLLAPSE = 356,
	RES_SPR_WATERBOLT = 357, RES_SPR_FIREBOLT = 358, RES_SPR_INFO = 359, RES_SPR_ICONS = 361, RES_ICON_FRAME = 364,
	RES_TXT_MENU = 368, RES_TXT_OPTIONS = 376, RES_TXT_GAME = 378, RES_TXT_CAMPAIGN = 379, RES_TXT_SETUP = 381, RES_TXT_MAPS = 382, RES_TXT_OPPONENT = 383, RES_TXT_MODEM = 384, RES_TXT_QUIT = 391, RES_TXT_LOAD = 370, RES_TXT_SAVE = 389, RES_TXT_CONNECT = 395, RES_TXT_RACE = 404,
	RES_COMPLETE = 410, RES_RESULT = 411, RES_RESULT_PAL = 413, RES_WIN = 419, RES_LOSE = 420, RES_BRIEF = 421, RES_BRIEF_PAL = 423,
	RES_SPR_HEARTH = 425, RES_SPR_CHIEF = 426, RES_SPR_WARRIOR = 427, RES_SPR_KNIGHT = 428, RES_SPR_WIZARD = 429,
	RES_SPR_TORCH_LEFT = 430, RES_SPR_TORCH_RIGHT = 431,
};

// unit types as used by the original data
enum {
	T_FOOTMAN = 0, T_PEASANT = 2, T_CATAPULT = 4, T_KNIGHT = 6, T_ARCHER = 8, T_CONJURER = 10, T_CLERIC = 12,
	T_MEDIVH = 14, T_LOTHAR = 15, T_WOUNDED = 16, T_GRISELDA = 17, T_GARONA = 18, T_OGRE = 19, T_SPIDER = 21,
	T_SLIME = 22, T_FIRE = 23, T_SCORPION = 24, T_BRIGAND = 25, T_DEAD = 26, T_SKELETON = 27, T_DAEMON = 28, T_WATER = 31,
	T_FARM = 32, T_BARRACKS = 34, T_CHURCH = 36, T_TOWER = 38, T_HALL = 40, T_MILL = 42, T_STABLE = 44, T_SMITH = 46,
	T_CASTLE = 48, T_MINE = 50, T_COUNT = 51,
};

// upgrades in the order of the scenario files
enum { UP_ARROW, UP_SWORD, UP_HORSE, UP_SCORPION, UP_RAIN, UP_ELEMENTAL, UP_HEAL, UP_SIGHT, UP_INVISIBLE, UP_SHIELD, UP_COUNT };

// slots of the sound table
enum {
	SND_BUILD = 1, SND_SELECT = 2, SND_EXPLODE = 10, SND_ACK = 11, SND_DONE = 15, SND_READY = 16, SND_HELP = 17,
	SND_TOWN_HELP = 19, SND_DEAD = 21, SND_COLLAPSE = 23, SND_ROCK_HIT = 26, SND_CHOP = 27, SND_CLICK = 32,
	SND_CANCEL = 33, SND_SWORD = 34, SND_FIST = 37, SND_CATAPULT = 38, SND_FIREBALL = 39, SND_ARROW = 40, SND_COUNT = 47,
};

enum { FLAG_WALL = 0x0c, FLAG_NOBUILD = 0x30, FLAG_WATER = 0x40, FLAG_TREE = 0x80, FLAG_ROAD = 0x100 };
enum { GOAL_BUILD = 0x01, GOAL_DESTROY = 0x02, GOAL_RESCUE = 0x04, GOAL_SPARE = 0x10 }; // spare: the enemy tower has to survive
static const int SPEEDS[] = { 40, 60, 80, 100, 130, 170, 220 }; // game speeds in percent, from slowest to fastest
static const int SCROLLS[] = { 3, 5, 8, 12, 18 }; // scroll speeds in pixels per tick, from slowest to fastest
enum { SPEED_NORMAL = 3, SCROLL_NORMAL = 2, VOLUME_STEP = 10 };
enum { OPT_SPEED, OPT_MUSIC, OPT_SOUND, OPT_MOUSE, OPT_KEYS, OPT_COUNT, OPT_OK = OPT_COUNT * 2, OPT_CANCEL, OPT_HIRES, OPT_FOG }; // rows and buttons of the options
enum { MODEM_MODE, MODEM_RACE, MODEM_MAP, MODEM_ROWS, MODEM_OK = MODEM_ROWS * 2, MODEM_CANCEL, MODEM_PHONE }; // rows and buttons of the connection dialog
enum { INK_BLACK, INK_WHITE, INK_YELLOW, INK_RED, INK_GREEN, INK_GREY, INK_COUNT };
enum { SAVES_CLOSED, SAVES_SAVE, SAVES_LOAD }; // dialog for the save games
enum { SCREEN_FLIC, SCREEN_TITLE, SCREEN_TYPE, SCREEN_CAMPAIGN, SCREEN_CUSTOM, SCREEN_MODEM, SCREEN_BRIEFING, SCREEN_GAME, SCREEN_RESULT };
enum { ORDER_STOP, ORDER_MOVE, ORDER_ATTACK, ORDER_ADVANCE, ORDER_BREACH, ORDER_HARVEST, ORDER_BUILD, ORDER_REPAIR, ORDER_CAST };
enum { JOB_NONE, JOB_SITE, JOB_TRAIN, JOB_RESEARCH };
enum { CARRY_NONE, CARRY_WOOD, CARRY_GOLD };
enum {
	ACT_NONE, ACT_MOVE, ACT_STOP, ACT_ATTACK, ACT_HARVEST, ACT_RETURN, ACT_REPAIR, ACT_BASIC, ACT_ADVANCED, ACT_BUILD,
	ACT_ROAD, ACT_WALL, ACT_TRAIN, ACT_RESEARCH, ACT_SPELL, ACT_CANCEL,
};

// a chunk of memory
typedef struct blob_t { const uint8_t *data; size_t size; } blob_t;

// everything on the map is a unit
typedef struct unit_t {
	uint8_t used, type, owner, x, y, dir;
	uint8_t order, tx, ty, arg; // current order with target position
	uint8_t moving, hidden, dying, carry;
	uint8_t job, job_type;
	uint8_t path_len, path_pos, path[PATH_MAX_LEN];
	uint16_t gen, path_goal, unused;
	uint32_t target, home; // handles to other units
	int16_t hp, mana;
	int32_t ox, oy; // sub tile offset in 1/256 pixels
	int32_t timer, anim, cooldown, wait;
	int32_t progress, total;
	int32_t gold; // remaining gold of a mine
	int32_t shield, invisible, life; // spell effects in ticks
} unit_t;

// projectiles and effects
typedef struct shot_t {
	uint8_t used, owner, dir, splash;
	int16_t sprite, damage, frames, unused;
	uint32_t target;
	int32_t x, y, dx, dy; // 1/256 pixels
	int32_t timer, total, age;
} shot_t;

// sidebar button
// everything a player wants to change in the game is a command, it is executed at the start of a game tick
typedef struct command_t {
	uint8_t player, action, arg, x, y;
	uint32_t target, unit[SELECT_MAX]; // handles
} command_t;

// everything needed to start the same game on several computers
typedef struct setup_t { int scenario, humans, race[2]; uint32_t seed; } setup_t;

// all commands of a player for one turn and the checksum of the game when it was sent
typedef struct turn_t { uint32_t hash; int count; command_t command[COMMANDS_MAX]; } turn_t;

// state of the connection and the types of messages
enum { LINK_OFF, LINK_LISTEN, LINK_RESOLVE, LINK_CONNECT, LINK_HELLO, LINK_PLAY, LINK_LEAVE };
enum { MSG_HELLO = 1, MSG_START, MSG_TURN, MSG_BYE };

typedef struct button_t { uint8_t action, arg, icon, enabled; uint8_t tip; char key; } button_t;

// FM operator and voice
typedef struct fmop_t { float phase, step, level, sustain, attack, decay, release, env; uint8_t wave, stage, hold; } fmop_t;
typedef struct fmvoice_t { bool on; uint8_t channel, key, feedback, additive; int left; float base, fb[2]; fmop_t op[2]; uint32_t age; } fmvoice_t;

// all global state lives in this nested structure
static struct state_t {
	struct {
		bool running, paused;
		char message[1024];
		jmp_buf error;
		char root[1024];
	} core;
	struct {
		uint64_t tick, last, accu;
		int fraction;
	} time;
	struct {

		int scenario, ticks; // used for automated testing
		const char *shot;
		bool autoplay;
	} test;
	struct {
		int x, y; // mouse position in video pixels
		bool left, right, shift, ctrl;
		bool scroll[4];
	} input;
	struct {
		SDL_AudioDeviceID device;
		SDL_AudioStream *stream;
		struct { const uint8_t *data; size_t size; uint32_t pos, step; bool speech; } voice[AUDIO_VOICES];
	} audio;
	struct options_t {
		int value[OPT_COUNT]; // game speed as index into SPEEDS, volumes in percent, scroll speeds as index into SCROLLS
		bool mute_music, mute_sound; // switched with Ctrl+M and Ctrl+S
		char address[64]; // the other computer of the last game
		int hires; // the map is shown in high resolution
		int fog; // fog of war: only the surrounding of the own units and buildings is visible
	} options, old_options; // the old ones are restored by the cancel button
	struct {
		blob_t song;
		size_t start, pos;
		int track, delay;
		float clock;
		uint32_t age;
		struct { uint8_t program, volume, expression; float bend; } channel[16];
		fmvoice_t voice[MUSIC_VOICES];
	} music;
	struct {
		SDL_Window *window;
		SDL_Renderer *renderer;
		SDL_Texture *texture;
		uint8_t pixels[VIDEO_WIDTH * VIDEO_HEIGHT * VIDEO_SCALE * VIDEO_SCALE]; // 8 bit frame buffer
		uint8_t shade[VIDEO_WIDTH * VIDEO_HEIGHT * VIDEO_SCALE * VIDEO_SCALE]; // 0 = normal, SHADE_RED behind a dialog, above: darkened by the fog of war
		uint32_t output[VIDEO_WIDTH * VIDEO_HEIGHT * VIDEO_SCALE * VIDEO_SCALE];
		uint8_t rgb[256][3];
		uint8_t ink[INK_COUNT];
		SDL_Rect clip;
		int zoom; // size of a drawn pixel in the frame buffer
	} video;
	struct {
		blob_t file;
		int count;
		blob_t entry[RES_MAX];
	} data;
	struct {
		uint8_t pixels[TILES_MAX][TILE * TILE];
		int count, loaded;
	} tiles;
	struct {
		blob_t file;
		size_t pos;
		int frame, frames, delay, wait, x, y, w, h;
		uint8_t pixels[VIDEO_WIDTH * VIDEO_HEIGHT];
		char queue[8][16];
		int count, index, after;
	} flic;
	struct {
		bool ready; // the memory is filled
		bool visible[MAP_CELLS];
		uint32_t glimpse[MAP_CELLS]; // far seeing: visible until this tick
		uint16_t tile[MAP_CELLS]; // last seen terrain
		unit_t memory[UNITS_MAX]; // last seen buildings, at the same index as the units
	} fog;
	struct {
		command_t queue[COMMANDS_MAX];
		int count;
	} command;
	struct {
		int status, port;
		bool ready, left, lost; // left: the other player has finished the game, lost: the connection is broken
		NET_Server *server;
		NET_Address *address;
		NET_StreamSocket *socket;
		int scenario, race, speed;
		bool answer; // selected in the dialog: wait for a player or connect to one
		int map; // MAPS_SHARED is a random one
		char local[64]; // addresses of this computer
		uint8_t in[NET_PACKET * 8];
		int size;
		uint64_t heard; // time of the last sign of life
		turn_t turn[2][TURNS_MAX];
		uint32_t hash[TURNS_MAX];
		int sent, received; // number of the next turn to send and to receive
		char message[128];
	} net;
	struct {
		int player; // the player in front of this computer
		int screen, scroll, race;
		bool menu, options, quit, won; // quit: the menu is asking where to go
		button_t button[BUTTONS_MAX];
		int page, action, arg; // sub menu of the sidebar and the command waiting for a target
		bool dragging, mini;
		int drag_x, drag_y;
		char status[96];
		int status_time, help_time;
		int gold, wood; // displayed values, they are counting up or down to the real ones
		uint32_t select[SELECT_MAX];
		bool typing; // the message line is open
		int saves, slot; // dialog for the save games and the slot getting a name (or -1)
		bool saves_menu, loading; // saves_menu: opened by the game menu, loading: "load existing game" was chosen
		char names[SAVE_SLOTS][SAVE_NAME]; // empty for unused slots
		char message[48];
	} ui;
	struct {
		bool enabled, invincible, hurry;
	} cheat;
	struct {
		uint32_t cost[MAP_CELLS];
		uint8_t from[MAP_CELLS], closed[MAP_CELLS];
		struct { uint32_t f; uint16_t cell; } heap[MAP_CELLS * 8];
		int count;
	} path;
	struct game_t {
		// plain data only, this is what gets written to a save game
		uint32_t version;
		int cam_x, cam_y;
		// from here on everything is the same for all players
		uint32_t rng, clock;
		int scenario, tileset, goals, need_farms, need_barracks, next, humans;
		uint32_t allowed;
		int race[PLAYERS], gold[PLAYERS], wood[PLAYERS];
		uint8_t upgrade[PLAYERS][UP_COUNT], unused[2];
		int killed[PLAYERS], razed[PLAYERS], mined[PLAYERS], chopped[PLAYERS], trained[PLAYERS], built[PLAYERS];
		uint16_t tile[MAP_CELLS], ground[MAP_CELLS], flag[MAP_CELLS], occupied[MAP_CELLS];
		uint8_t wall[MAP_CELLS], seen[MAP_CELLS]; // seen: one bit for every human player
		struct { int wave, next_wave; } ai[PLAYERS];
		unit_t unit[UNITS_MAX];
		shot_t shot[SHOTS_MAX];
	} game;
} state;

#define G state.game
#define ME state.ui.player


//==[[ Helper Routines ]]===============================================================================================

// return the minimum integer
static inline int mini(const int a, const int b) {
	return a < b ? a : b;
}

// return maximum integer
static inline int maxi(const int a, const int b) {
	return a > b ? a : b;
}

// limit an integer to a range
static inline int clampi(const int v, const int lo, const int hi) {
	return maxi(lo, mini(v, hi));
}

// set the error message and invoke the error handler
[[noreturn]] static void fail(const char *fmt, ...) {
	va_list va;
	va_start(va, fmt);
	vsnprintf(state.core.message, sizeof(state.core.message), fmt, va);
	va_end(va);
	longjmp(state.core.error, 1);
}

// format string printf-style
static const char *strf(const char *fmt, ...) {
	static char buffer[1024];
	va_list va;
	va_start(va, fmt);
	vsnprintf(buffer, sizeof(buffer), fmt, va);
	va_end(va);
	return buffer;
}

// deterministic random number between 0 and n - 1
static int rnd(const int n) {
	G.rng = G.rng * 1664525 + 1013904223;
	return n > 0 ? (int)((G.rng >> 16) % (uint32_t)n) : 0;
}

// read little endian values with bounds checking
static uint32_t rd8(const blob_t b, const size_t o) { return o < b.size ? b.data[o] : 0; }
static uint32_t rd16(const blob_t b, const size_t o) { return rd8(b, o) | (rd8(b, o + 1) << 8); }
static uint32_t rd32(const blob_t b, const size_t o) { return rd16(b, o) | (rd16(b, o + 2) << 16); }

// find a byte sequence, returns the size of the blob when missing
static size_t blob_find(const blob_t b, const void *what, const size_t size) {
	for (size_t i = 0; i + size <= b.size; i++) if (!memcmp(b.data + i, what, size)) return i;
	return b.size;
}


//==[[ Resource Routines ]]=============================================================================================

// load a file from the directory of the game data
static blob_t load_file(const char *name) {
	char path[2048]; size_t size = 0; // strf() can't be used here, the name could be inside of its buffer
	SDL_snprintf(path, sizeof(path), "%s/%s", state.core.root, name);
	void *data = SDL_LoadFile(path, &size);
	return (blob_t){ data, data ? size : 0 };
}

// locate the game data and open the main archive
static void open_archive(void) {
	const char *base = SDL_GetBasePath();
	char *pref = SDL_GetPrefPath("echoes", "war1");
	const char *roots[] = { ".", "data", base, pref }; // searched in this order
	for (int i = 0; i < (int)SDL_arraysize(roots) && !state.data.file.data; i++) {
		if (!roots[i]) continue;
		SDL_strlcpy(state.core.root, roots[i], sizeof(state.core.root));
		state.data.file = load_file("DATA.WAR");
	}
	SDL_free(pref);
	const blob_t f = state.data.file;
	if (!f.data) fail("Could not find DATA.WAR in the current directory, ./data, next to the program or in the preferences directory");
	state.data.count = rd16(f, 4);
	if (rd32(f, 0) != 0x18 || state.data.count > RES_MAX) fail("DATA.WAR has an unknown format");
}

// return a resource and decompress it on the first access
static blob_t res(const int id) {
	if (id < 0 || id >= state.data.count) fail("Resource %d does not exist", id);
	if (state.data.entry[id].data) return state.data.entry[id];
	const blob_t f = state.data.file;
	size_t p = rd32(f, 8 + id * 4);
	const uint32_t head = rd32(f, p);
	const size_t size = head & 0xffffff;
	p += 4;
	if (p > f.size) fail("Resource %d is missing", id);
	if (!(head >> 24)) return state.data.entry[id] = (blob_t){ f.data + p, size < f.size - p ? size : f.size - p };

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
	return state.data.entry[id] = (blob_t){ out, size };
}

// return the n-th text of a dialog resource
static const char *dialog_text(const int id, int n) {
	const blob_t b = res(id);
	for (size_t i = 0, start = 0; i < b.size; i++) {
		if (b.data[i] >= 32 && b.data[i] < 127) continue;
		if (b.data[i] == 0 && i - start >= 3 && !n--) return (const char *)b.data + start;
		start = i + 1;
	}
	return "";
}

// statistics of all unit types, taken from the original game (version 1.12)
static const struct { const char *name; int16_t hp, gold, wood, time; uint8_t w, h, range, armor, damage, pierce; } UNITS[T_COUNT] = {
	{ "Footman", 60, 400, 0, 60, 1, 1, 1, 2, 9, 1 },
	{ "Grunt", 60, 400, 0, 60, 1, 1, 1, 2, 9, 1 },
	{ "Peasant", 40, 400, 0, 75, 1, 1, 1, 0, 0, 0 },
	{ "Peon", 40, 400, 0, 75, 1, 1, 1, 0, 0, 0 },
	{ "Catapult", 120, 900, 200, 100, 1, 1, 8, 0, 255, 0 },
	{ "Catapult", 120, 900, 200, 100, 1, 1, 8, 0, 255, 0 },
	{ "Knight", 90, 850, 0, 80, 1, 1, 1, 5, 13, 1 },
	{ "Raider", 90, 850, 0, 80, 1, 1, 1, 5, 13, 1 },
	{ "Archer", 60, 450, 50, 70, 1, 1, 5, 1, 0, 4 },
	{ "Spearman", 60, 450, 50, 70, 1, 1, 4, 1, 0, 5 },
	{ "Conjurer", 40, 900, 0, 90, 1, 1, 3, 0, 0, 6 },
	{ "Warlock", 40, 900, 0, 90, 1, 1, 2, 0, 0, 6 },
	{ "Cleric", 40, 700, 0, 80, 1, 1, 1, 0, 0, 6 },
	{ "Necrolyte", 40, 700, 0, 80, 1, 1, 2, 0, 0, 6 },
	{ "Medivh", 150, 2500, 0, 0, 1, 1, 5, 0, 0, 10 },
	{ "Lothar", 50, 2500, 0, 0, 1, 1, 1, 5, 15, 1 },
	{ "Wounded", 40, 2500, 0, 0, 1, 1, 1, 0, 0, 0 },
	{ "Griselda", 30, 2500, 0, 0, 1, 1, 1, 0, 0, 0 },
	{ "Garona", 30, 2500, 0, 0, 1, 1, 1, 0, 0, 0 },
	{ "Ogre", 60, 900, 0, 0, 1, 1, 1, 3, 12, 1 },
	{ "Dragon", 250, 0, 0, 0, 1, 1, 1, 0, 0, 0 },
	{ "Spider", 30, 200, 0, 0, 1, 1, 1, 0, 3, 1 },
	{ "Slime", 150, 200, 0, 0, 1, 1, 1, 10, 0, 1 },
	{ "Elemental", 200, 1500, 0, 0, 1, 1, 1, 0, 40, 0 },
	{ "Scorpion", 30, 200, 0, 0, 1, 1, 1, 0, 0, 3 },
	{ "Brigand", 40, 500, 0, 0, 1, 1, 1, 4, 9, 1 },
	{ "Skeleton", 40, 100, 0, 0, 1, 1, 1, 1, 4, 1 },
	{ "Skeleton", 30, 400, 0, 0, 1, 1, 1, 2, 9, 1 },
	{ "Daemon", 300, 2000, 0, 0, 1, 1, 1, 0, 65, 0 },
	{ "", 250, 0, 0, 0, 1, 1, 1, 0, 0, 0 },
	{ "", 250, 0, 0, 0, 1, 1, 1, 0, 0, 0 },
	{ "Elemental", 250, 2000, 0, 0, 1, 1, 3, 0, 0, 40 },
	{ "Farm", 400, 500, 300, 100, 2, 2, 0, 0, 0, 0 },
	{ "Farm", 400, 500, 300, 100, 2, 2, 0, 0, 0, 0 },
	{ "Barracks", 800, 600, 500, 150, 3, 3, 0, 0, 0, 0 },
	{ "Barracks", 800, 600, 500, 150, 3, 3, 0, 0, 0, 0 },
	{ "Church", 700, 800, 500, 200, 3, 3, 0, 0, 0, 0 },
	{ "Temple", 700, 800, 500, 200, 3, 3, 0, 0, 0, 0 },
	{ "Tower", 900, 1400, 300, 200, 2, 2, 0, 0, 0, 0 },
	{ "Tower", 900, 1400, 300, 200, 2, 2, 0, 0, 0, 0 },
	{ "Town Hall", 2500, 400, 400, 100, 3, 3, 0, 0, 0, 0 },
	{ "Town Hall", 2500, 400, 400, 100, 3, 3, 0, 0, 0, 0 },
	{ "Mill", 600, 600, 500, 150, 3, 3, 0, 0, 0, 0 },
	{ "Mill", 600, 600, 500, 150, 3, 3, 0, 0, 0, 0 },
	{ "Stables", 500, 1000, 400, 150, 3, 3, 0, 0, 0, 0 },
	{ "Kennel", 500, 1000, 400, 150, 3, 2, 0, 0, 0, 0 },
	{ "Blacksmith", 800, 900, 400, 150, 2, 2, 0, 0, 0, 0 },
	{ "Blacksmith", 800, 900, 400, 150, 2, 2, 0, 0, 0, 0 },
	{ "Stormwind", 5000, 2500, 2000, 200, 4, 4, 0, 0, 0, 0 },
	{ "Black Rock", 5000, 2500, 2000, 200, 4, 4, 0, 0, 0, 0 },
	{ "Gold Mine", 25500, 0, 100, 150, 3, 3, 0, 0, 0, 0 },
};

// portrait, tool tip of the button creating it and the building which trains it, for all unit types
static const struct { uint8_t icon, tip, trainer; } TYPES[T_COUNT] = {
	{ 0, 48, T_BARRACKS }, { 1, 47, T_BARRACKS }, // Footman, Grunt
	{ 4, 38, T_HALL }, { 5, 37, T_HALL }, // Peasant, Peon
	{ 6, 36, T_BARRACKS }, { 7, 36, T_BARRACKS }, // Catapult, Catapult
	{ 8, 41, T_BARRACKS }, { 9, 42, T_BARRACKS }, // Knight, Raider
	{ 10, 40, T_BARRACKS }, { 11, 39, T_BARRACKS }, // Archer, Spearman
	{ 2, 46, T_TOWER }, { 3, 43, T_TOWER }, // Conjurer, Warlock
	{ 12, 44, T_CHURCH }, { 13, 45, T_CHURCH }, // Cleric, Necrolyte
	{ 54, 0, 0 }, { 53, 0, 0 }, // Medivh, Lothar
	{ 57, 0, 0 }, { 55, 0, 0 }, // Wounded, Griselda
	{ 56, 0, 0 }, { 44, 0, 0 }, // Garona, Ogre
	{ 44, 0, 0 }, { 45, 0, 0 }, // Dragon, Spider
	{ 46, 0, 0 }, { 47, 0, 0 }, // Slime, Elemental
	{ 48, 0, 0 }, { 49, 0, 0 }, // Scorpion, Brigand
	{ 50, 0, 0 }, { 50, 0, 0 }, // Skeleton, Skeleton
	{ 51, 0, 0 }, { 52, 0, 0 }, // Daemon, -
	{ 52, 0, 0 }, { 52, 0, 0 }, // -, Elemental
	{ 14, 21, 0 }, { 15, 21, 0 }, // Farm, Farm
	{ 16, 22, 0 }, { 17, 22, 0 }, // Barracks, Barracks
	{ 28, 19, 0 }, { 29, 20, 0 }, // Church, Temple
	{ 18, 17, 0 }, { 19, 17, 0 }, // Tower, Tower
	{ 20, 23, 0 }, { 21, 23, 0 }, // Town Hall, Town Hall
	{ 22, 14, 0 }, { 23, 14, 0 }, // Mill, Mill
	{ 24, 16, 0 }, { 25, 15, 0 }, // Stables, Kennel
	{ 26, 18, 0 }, { 27, 18, 0 }, // Blacksmith, Blacksmith
	{ 31, 0, 0 }, { 32, 0, 0 }, // Stormwind, Black Rock
	{ 30, 0, 0 }, // Gold Mine
};

// sound resources of humans and orcs for every slot
static const int16_t SOUNDS[2][SND_COUNT] = {
	{
		533, 474, 520, 521, 522, 523, 524, 528, 529, 530, 475, 513, 514, 513, 514, 502, 508, 505, 506, 497, 498, 500, 499, 481,
		482, 483, 476, 477, 478, 479, 480, 484, 485, 486, 487, 488, 489, 490, 491, 492, 493, 494, 531, 532, 538, 535, 537
	},
	{
		533, 474, 515, 516, 517, 518, 519, 525, 526, 527, 475, 509, 510, 511, 512, 501, 507, 503, 504, 495, 496, 500, 499, 481,
		482, 483, 476, 477, 478, 479, 480, 484, 485, 486, 487, 488, 489, 490, 491, 492, 493, 494, 531, 532, 538, 534, 536
	},
};

// tool tips of the buttons, the highlighted character is the hotkey
static const char *const TIPS[] = {
	"@1ESC@2 - cancel", "cancel construction", "cancel unit training", "cancel upgrade",
	"@1a@2ttack", "@1m@2ove", "@1s@2top", "@1r@2epair",
	"@1h@2arvest lumber/mine gold", "build @1b@2asic structure", "build @1a@2dvanced structure", "return goods to @1t@2own hall",
	"build @1w@2all", "build @1r@2oad", "build @1l@2umber mill", "build @1k@2ennel",
	"build @1s@2table", "build @1t@2ower", "build @1b@2lacksmith", "build ch@1u@2rch",
	"build t@1e@2mple", "build @1f@2arm", "build @1b@2arracks", "rebuild the town @1h@2all",
	"summon sc@1o@2rpions", "@1r@2ain of fire", "summon @1w@2ater elemental", "summon spide@1r@2s",
	"cloud of @1p@2oison", "summon @1d@2aemon", "@1h@2ealing", "@1f@2ar seeing",
	"@1i@2nvisibility", "@1r@2aise dead", "@1d@2ark vision", "@1u@2nholy armor",
	"build ca@1t@2apult", "train @1p@2eon", "train @1p@2easant", "train @1s@2pearman",
	"train @1a@2rcher", "train @1k@2night", "train @1r@2aider", "@1t@2rain warlock",
	"@1t@2rain cleric", "@1t@2rain necrolyte", "@1t@2rain conjurer", "train gr@1u@2nt",
	"train @1f@2ootman", "@1b@2reed faster horses", "@1b@2reed faster wolves", "upgrade s@1w@2ord strength",
	"@1u@2pgrade spear strength", "upgrade @1a@2xe strength", "@1u@2pgrade arrow strength", "upgrade s@1h@2ield strength",
	"upgrade @1s@2hield strength", "research @1m@2inor summoning", "research cloud of @1p@2oison", "research @1r@2ain of fire",
	"research m@1a@2jor summoning", "research @1r@2aising dead", "research @1d@2ark vision", "research @1u@2nholy armor",
	"research @1h@2ealing", "research @1f@2ar seeing", "research @1i@2nvisibility",
};


//==[[ Audio Routines ]]================================================================================================

// play a WAV or VOC resource
static void play_resource(const int id, const bool speech) {
	if (id < 0 || state.options.mute_sound) return;
	const blob_t b = res(id);
	size_t p, size; uint32_t rate;
	if (b.size > 44 && !memcmp(b.data, "RIFF", 4)) {
		rate = rd32(b, 24); p = 12;
		while (p + 8 < b.size && memcmp(b.data + p, "data", 4)) p += 8 + rd32(b, p + 4);
		size = rd32(b, p + 4); p += 8;
	} else if (b.size > 32 && !memcmp(b.data, "Creative", 8)) {
		p = rd16(b, 20);
		if (rd8(b, p) != 1) return;
		size = (rd32(b, p + 1) & 0xffffff) - 2; rate = 1000000 / (256 - rd8(b, p + 4)); p += 6;
	} else return;
	if (p >= b.size) return;
	int slot = 0;
	for (int i = 0; i < AUDIO_VOICES; i++) {
		if (speech && state.audio.voice[i].speech) { slot = i; break; }
		if (!state.audio.voice[i].data) slot = i;
	}
	state.audio.voice[slot].data = b.data + p;
	state.audio.voice[slot].size = size < b.size - p ? size : b.size - p;
	state.audio.voice[slot].pos = 0;
	state.audio.voice[slot].step = (rate << 12) / AUDIO_RATE;
	state.audio.voice[slot].speech = speech;
}

// play a sound from the sound table
static void play_sound(const int race, const int slot) {
	play_resource(SOUNDS[race & 1][slot], false);
}

// stop all sound effects
static void stop_sounds(void) {
	for (int i = 0; i < AUDIO_VOICES; i++) state.audio.voice[i].data = nullptr;
}

// instruments for the FM synthesizer, taken from the AdLib bank of the original game (DRIVERS/WARCRAFT.AD)
// registers: 0x20, 0x40, 0x60, 0x80 and 0xe0 of the modulator, 0xc0, then the same five registers of the carrier
typedef struct timbre_t { uint8_t patch, bank; int8_t transpose; uint8_t reg[11]; } timbre_t;
static const timbre_t TIMBRES[] = { // bank 0: melodic instruments, bank 127: percussion with the key as patch
	{ 0, 0, 0, { 0x01, 0x4f, 0xb1, 0x53, 0x00, 0x06, 0x11, 0x00, 0xc2, 0x74, 0x00 } }, { 1, 0, 0, { 0x01, 0x4f, 0xf1, 0x53, 0x00, 0x06, 0x11, 0x00, 0xd2, 0x74, 0x00 } },
	{ 2, 0, 0, { 0x23, 0x66, 0xf1, 0x54, 0x00, 0x06, 0x31, 0x00, 0xf2, 0x73, 0x01 } }, { 3, 0, 0, { 0x01, 0x4d, 0xf1, 0x60, 0x00, 0x08, 0x11, 0x00, 0xd2, 0x7b, 0x00 } },
	{ 4, 0, 0, { 0x81, 0x63, 0xf3, 0x58, 0x00, 0x00, 0x01, 0x80, 0xf2, 0x58, 0x00 } }, { 5, 0, 0, { 0x01, 0x4f, 0xf1, 0x50, 0x00, 0x06, 0x01, 0x04, 0xd2, 0x7c, 0x00 } },
	{ 6, 0, 0, { 0x32, 0x87, 0xa1, 0x10, 0x00, 0x08, 0x16, 0x80, 0x7d, 0x33, 0x00 } }, { 7, 0, 0, { 0x23, 0x0e, 0xf5, 0x43, 0x01, 0x00, 0x11, 0x00, 0xf8, 0x04, 0x02 } },
	{ 8, 0, 0, { 0x33, 0x87, 0x01, 0x10, 0x00, 0x08, 0x14, 0x80, 0x7d, 0x02, 0x00 } }, { 14, 0, 0, { 0x64, 0xdb, 0xaf, 0x01, 0x00, 0x04, 0x3f, 0xc0, 0xa3, 0x62, 0x00 } },
	{ 26, 0, 0, { 0x71, 0x8b, 0x81, 0x11, 0x00, 0x06, 0x61, 0x40, 0x62, 0x15, 0x01 } }, { 27, 0, 0, { 0x71, 0x8b, 0x71, 0x12, 0x00, 0x06, 0xe1, 0x40, 0x52, 0x16, 0x01 } },
	{ 28, 0, 0, { 0x23, 0x0e, 0xf5, 0x43, 0x01, 0x00, 0x31, 0x00, 0xf8, 0x08, 0x02 } }, { 32, 0, 0, { 0x01, 0x58, 0xf3, 0xe7, 0x00, 0x0a, 0x01, 0x00, 0xf2, 0x78, 0x00 } },
	{ 33, 0, 0, { 0x01, 0x58, 0xf3, 0xe7, 0x00, 0x0a, 0x01, 0x00, 0xf2, 0x78, 0x00 } }, { 34, 0, 0, { 0x01, 0x1d, 0xf2, 0xef, 0x00, 0x0a, 0x01, 0x00, 0xf5, 0x78, 0x00 } },
	{ 35, 0, 0, { 0x01, 0x4d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } }, { 36, 0, 0, { 0x01, 0x4d, 0xc7, 0x54, 0x01, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } },
	{ 37, 0, 0, { 0x21, 0x16, 0x86, 0xc2, 0x00, 0x02, 0x21, 0x00, 0xf2, 0xbd, 0x00 } }, { 38, 0, 12, { 0x20, 0x49, 0xf5, 0x8d, 0x00, 0x0a, 0x11, 0x00, 0xf3, 0x8c, 0x00 } },
	{ 39, 0, 12, { 0x20, 0x90, 0xf5, 0x9e, 0x00, 0x0c, 0x11, 0x00, 0xf4, 0x5b, 0x00 } }, { 40, 0, 0, { 0x61, 0x87, 0x42, 0x14, 0x05, 0x01, 0x61, 0x82, 0x42, 0x34, 0x03 } },
	{ 41, 0, 0, { 0xa0, 0x9b, 0x51, 0x13, 0x02, 0x0e, 0x60, 0x01, 0x53, 0x27, 0x02 } }, { 42, 0, 0, { 0xa1, 0x4f, 0x71, 0x23, 0x00, 0x06, 0x71, 0x02, 0x63, 0x28, 0x01 } },
	{ 43, 0, 0, { 0xf0, 0xc5, 0x52, 0x11, 0x01, 0x00, 0xf1, 0x80, 0x32, 0x2e, 0x01 } }, { 44, 0, 0, { 0xf1, 0x8b, 0x71, 0x11, 0x00, 0x06, 0xe1, 0x40, 0x42, 0x15, 0x01 } },
	{ 45, 0, 0, { 0x01, 0x17, 0xf2, 0x1f, 0x00, 0x0a, 0x01, 0x00, 0xf7, 0x88, 0x00 } }, { 46, 0, 0, { 0x02, 0x29, 0xf5, 0x75, 0x00, 0x00, 0x01, 0x83, 0xf2, 0xf3, 0x00 } },
	{ 47, 0, -24, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } }, { 48, 0, 0, { 0x71, 0x8b, 0x71, 0x11, 0x00, 0x06, 0xe1, 0x40, 0x42, 0x15, 0x01 } },
	{ 49, 0, 0, { 0xf1, 0x95, 0xf0, 0x11, 0x01, 0x00, 0x21, 0x00, 0x11, 0x13, 0x01 } }, { 50, 0, 0, { 0x21, 0x4f, 0xf1, 0x53, 0x00, 0x06, 0x32, 0x00, 0x32, 0x74, 0x01 } },
	{ 51, 0, 0, { 0x71, 0x8b, 0x71, 0x11, 0x00, 0x06, 0x61, 0x40, 0x42, 0x15, 0x01 } }, { 52, 0, 0, { 0xb1, 0x8b, 0x71, 0x12, 0x00, 0x06, 0x61, 0x40, 0x62, 0x16, 0x01 } },
	{ 53, 0, 0, { 0xb1, 0x8b, 0xa1, 0x11, 0x00, 0x06, 0x61, 0x40, 0x92, 0x15, 0x01 } }, { 54, 0, 0, { 0x61, 0x80, 0x62, 0x17, 0x05, 0x05, 0x61, 0x82, 0x62, 0x17, 0x03 } },
	{ 55, 0, 0, { 0x61, 0x80, 0x52, 0x15, 0x05, 0x05, 0x62, 0x83, 0x63, 0x16, 0x03 } }, { 56, 0, 0, { 0x31, 0x1c, 0x51, 0x06, 0x00, 0x0e, 0x61, 0x80, 0x92, 0x3b, 0x00 } },
	{ 57, 0, 0, { 0xb1, 0x1c, 0x61, 0x1f, 0x00, 0x0e, 0x61, 0x80, 0x92, 0x3b, 0x00 } }, { 58, 0, 0, { 0x00, 0x1c, 0x63, 0x64, 0x00, 0x0e, 0x11, 0x00, 0x72, 0x75, 0x00 } },
	{ 59, 0, 0, { 0x61, 0x83, 0x65, 0x27, 0x00, 0x0b, 0x70, 0x03, 0x55, 0x27, 0x02 } }, { 60, 0, 0, { 0x21, 0x9f, 0x53, 0x5a, 0x00, 0x0c, 0x21, 0x80, 0xaa, 0x1a, 0x00 } },
	{ 61, 0, 0, { 0x21, 0x19, 0x73, 0xbc, 0x00, 0x0e, 0x21, 0x00, 0x81, 0xbc, 0x00 } }, { 62, 0, 0, { 0x21, 0x16, 0x71, 0xae, 0x00, 0x0e, 0x21, 0x00, 0x81, 0x9e, 0x00 } },
	{ 63, 0, 0, { 0x20, 0x19, 0x73, 0x3c, 0x02, 0x0e, 0x21, 0x00, 0x81, 0xbc, 0x00 } }, { 65, 0, 0, { 0x01, 0x4e, 0x71, 0x53, 0x00, 0x0a, 0x12, 0x00, 0x62, 0x7c, 0x00 } },
	{ 66, 0, 0, { 0x81, 0x93, 0x81, 0x65, 0x00, 0x0a, 0xb2, 0x00, 0x52, 0x7c, 0x00 } }, { 67, 0, 12, { 0xb0, 0x96, 0x61, 0x26, 0x00, 0x0e, 0x71, 0x00, 0x52, 0x37, 0x00 } },
	{ 68, 0, 0, { 0xb1, 0xc5, 0x6e, 0x17, 0x00, 0x02, 0x22, 0x05, 0x8b, 0x0e, 0x00 } }, { 69, 0, 0, { 0x20, 0x22, 0x73, 0x19, 0x02, 0x0e, 0x63, 0x02, 0x75, 0x29, 0x00 } },
	{ 70, 0, 0, { 0x30, 0xc8, 0xd5, 0x19, 0x00, 0x0c, 0x71, 0x80, 0x61, 0x1b, 0x00 } }, { 71, 0, 0, { 0x32, 0x9a, 0x51, 0x1b, 0x00, 0x0c, 0x61, 0x82, 0xa2, 0x3b, 0x00 } },
	{ 72, 0, 0, { 0x21, 0x83, 0x74, 0x17, 0x00, 0x07, 0xa2, 0x8d, 0x65, 0x17, 0x00 } }, { 73, 0, 0, { 0xa1, 0x27, 0x74, 0x8f, 0x00, 0x02, 0xa1, 0x80, 0x65, 0x2a, 0x00 } },
	{ 74, 0, 0, { 0x24, 0x5b, 0x77, 0xaa, 0x00, 0x0e, 0x31, 0x00, 0x34, 0x17, 0x00 } }, { 75, 0, 0, { 0x64, 0x8a, 0xff, 0xa6, 0x00, 0x0e, 0xb1, 0x00, 0x24, 0x14, 0x00 } },
	{ 76, 0, 0, { 0x24, 0x5b, 0xf7, 0xa4, 0x00, 0x0e, 0x31, 0x00, 0x24, 0x13, 0x00 } }, { 78, 0, 0, { 0xe0, 0xec, 0x6e, 0x8f, 0x00, 0x0e, 0x61, 0x00, 0x65, 0x2a, 0x00 } },
	{ 80, 0, 0, { 0x22, 0x59, 0xff, 0x03, 0x02, 0x00, 0x21, 0x00, 0xff, 0x0f, 0x00 } }, { 83, 0, 0, { 0x61, 0x97, 0x41, 0x38, 0x00, 0x06, 0xa1, 0x00, 0xe1, 0x28, 0x00 } },
	{ 84, 0, 0, { 0xf1, 0x06, 0x97, 0x17, 0x00, 0x08, 0x21, 0x0d, 0xf3, 0x48, 0x00 } }, { 88, 0, 0, { 0x06, 0x73, 0xf4, 0x54, 0x00, 0x00, 0x81, 0x03, 0xf2, 0x53, 0x00 } },
	{ 92, 0, 0, { 0x21, 0x97, 0x21, 0x43, 0x00, 0x08, 0xa2, 0x00, 0x42, 0x35, 0x00 } }, { 93, 0, 0, { 0x11, 0x09, 0x11, 0xe3, 0x01, 0x06, 0x01, 0x05, 0x21, 0xd4, 0x00 } },
	{ 94, 0, 0, { 0xb1, 0x29, 0x17, 0x02, 0x03, 0x06, 0x21, 0x03, 0x73, 0x05, 0x00 } }, { 95, 0, 0, { 0xa1, 0x15, 0x11, 0x47, 0x01, 0x00, 0x21, 0x00, 0xcf, 0x07, 0x00 } },
	{ 101, 0, 0, { 0xe6, 0x11, 0x11, 0x83, 0x00, 0x00, 0x20, 0x00, 0x11, 0x54, 0x00 } }, { 110, 0, 0, { 0xb1, 0x1f, 0x61, 0x03, 0x00, 0x0e, 0x61, 0x01, 0x54, 0x17, 0x00 } },
	{ 116, 0, 0, { 0x01, 0x15, 0xe9, 0xf6, 0x00, 0x0e, 0x00, 0x00, 0xd6, 0x06, 0x00 } }, { 122, 0, 0, { 0x00, 0x02, 0x00, 0xf0, 0x00, 0x0e, 0x14, 0x80, 0x1b, 0xa2, 0x00 } },
	{ 7, 127, 30, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 8, 127, 31, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } },
	{ 9, 127, 32, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 10, 127, 33, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } },
	{ 11, 127, 34, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 12, 127, 35, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } },
	{ 13, 127, 36, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 14, 127, 37, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } },
	{ 15, 127, 38, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 16, 127, 39, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } },
	{ 17, 127, 40, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 18, 127, 41, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } },
	{ 19, 127, 42, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 20, 127, 43, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } },
	{ 21, 127, 44, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 22, 127, 45, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } },
	{ 23, 127, 46, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 24, 127, 47, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } },
	{ 25, 127, 48, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 26, 127, 49, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } },
	{ 27, 127, 50, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 28, 127, 84, { 0xa4, 0x02, 0xb2, 0xa2, 0x02, 0x0e, 0x03, 0x80, 0x97, 0xd4, 0x01 } },
	{ 30, 127, 84, { 0xa4, 0x02, 0xb2, 0xa0, 0x00, 0x0e, 0x03, 0x80, 0x96, 0xd6, 0x01 } }, { 33, 127, 55, { 0x00, 0x80, 0xb3, 0x3f, 0x00, 0x0a, 0x08, 0x00, 0xab, 0xf0, 0x00 } },
	{ 36, 127, 36, { 0x10, 0x11, 0x95, 0xb2, 0x01, 0x08, 0x10, 0x00, 0x95, 0x06, 0x00 } }, { 37, 127, 55, { 0x00, 0x80, 0xb3, 0x3f, 0x00, 0x0a, 0x08, 0x00, 0xab, 0xf0, 0x00 } },
	{ 38, 127, 38, { 0x00, 0x00, 0xf0, 0xf0, 0x00, 0x0e, 0x00, 0x08, 0x98, 0xb6, 0x00 } }, { 39, 127, 60, { 0x09, 0x0e, 0xf0, 0xf0, 0x00, 0x0e, 0x20, 0x0a, 0xb7, 0xf7, 0x00 } },
	{ 40, 127, 38, { 0x00, 0x00, 0xf4, 0x1a, 0x02, 0x0c, 0x00, 0x08, 0xf8, 0x08, 0x00 } }, { 41, 127, 17, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } },
	{ 42, 127, 18, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } }, { 43, 127, 19, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } },
	{ 44, 127, 20, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } }, { 45, 127, 21, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } },
	{ 46, 127, 22, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } }, { 47, 127, 23, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } },
	{ 48, 127, 24, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } }, { 49, 127, 25, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } },
	{ 50, 127, 26, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } }, { 51, 127, 27, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } },
	{ 52, 127, 28, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } }, { 53, 127, 29, { 0x01, 0x8d, 0xc7, 0x54, 0x00, 0x04, 0x01, 0x00, 0xa2, 0x96, 0x00 } },
	{ 54, 127, 84, { 0x4f, 0x00, 0xff, 0x02, 0x02, 0x08, 0x01, 0x0f, 0xf6, 0xf6, 0x03 } }, { 56, 127, 48, { 0x9e, 0x80, 0xef, 0x00, 0x03, 0x0c, 0x05, 0x00, 0xa7, 0xd8, 0x00 } },
	{ 57, 127, 65, { 0x06, 0x00, 0xf0, 0xf0, 0x00, 0x0e, 0xc4, 0x03, 0xc4, 0x35, 0x00 } }, { 59, 127, 65, { 0x2f, 0x0e, 0xba, 0x10, 0x02, 0x0e, 0x0f, 0x00, 0xb4, 0xf4, 0x02 } },
	{ 60, 127, 55, { 0x01, 0x7f, 0xf1, 0x53, 0x00, 0x06, 0x00, 0x00, 0xf7, 0xb5, 0x00 } }, { 61, 127, 41, { 0x01, 0x7f, 0xf1, 0x53, 0x00, 0x06, 0x00, 0x00, 0xf7, 0xb5, 0x00 } },
	{ 62, 127, 63, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 63, 127, 55, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } },
	{ 64, 127, 48, { 0x32, 0x44, 0xf8, 0xff, 0x00, 0x0e, 0x11, 0x00, 0xf5, 0x7f, 0x00 } }, { 65, 127, 55, { 0x43, 0xd6, 0xfa, 0x13, 0x00, 0x0a, 0x42, 0x80, 0xf3, 0x96, 0x00 } },
	{ 66, 127, 53, { 0x43, 0xd6, 0xfa, 0x13, 0x00, 0x0a, 0x42, 0x80, 0xf3, 0x96, 0x00 } }, { 67, 127, 50, { 0x9e, 0x80, 0xef, 0x00, 0x03, 0x0c, 0x05, 0x00, 0xa7, 0xd8, 0x00 } },
	{ 68, 127, 48, { 0x9e, 0x80, 0xef, 0x00, 0x03, 0x0c, 0x05, 0x00, 0xa7, 0xd8, 0x00 } }, { 69, 127, 84, { 0x06, 0x00, 0xf0, 0xf0, 0x00, 0x0e, 0x00, 0x00, 0xf6, 0xb4, 0x00 } },
	{ 70, 127, 74, { 0x06, 0x00, 0xf0, 0xf0, 0x00, 0x0e, 0x00, 0x00, 0xf6, 0xb4, 0x00 } }, { 71, 127, 84, { 0x06, 0x00, 0xf0, 0xf0, 0x00, 0x0e, 0xc4, 0x03, 0xc4, 0x34, 0x00 } },
	{ 72, 127, 74, { 0x06, 0x00, 0xf0, 0xf0, 0x00, 0x0e, 0xc4, 0x03, 0xc4, 0x34, 0x00 } }, { 73, 127, 84, { 0x30, 0x01, 0xf9, 0x30, 0x00, 0x0e, 0x00, 0x00, 0xf6, 0xfe, 0x00 } },
	{ 75, 127, 74, { 0x06, 0x3f, 0x00, 0xff, 0x00, 0x00, 0x15, 0x0d, 0xf7, 0xfd, 0x00 } }, { 86, 127, 48, { 0x01, 0x15, 0xe9, 0xf6, 0x00, 0x0e, 0x00, 0x00, 0xd6, 0x06, 0x00 } },
	{ 87, 127, 36, { 0x01, 0x15, 0xe9, 0xf6, 0x00, 0x0e, 0x00, 0x00, 0xd6, 0x06, 0x00 } }, { 88, 127, 74, { 0x06, 0x00, 0xf0, 0xf0, 0x00, 0x0e, 0x00, 0x20, 0xf6, 0xb4, 0x00 } },
};

// find an instrument, returns nullptr when missing
static const timbre_t *find_timbre(const int patch, const int bank) {
	for (size_t i = 0; i < SDL_arraysize(TIMBRES); i++) if (TIMBRES[i].patch == patch && TIMBRES[i].bank == bank) return &TIMBRES[i];
	return nullptr;
}

// start a song, every song exists in several versions for different sound cards
static void play_music(const int track) {
	if (state.music.track == track) return;
	state.music.track = track;
	state.music.song = (blob_t){};
	memset(state.music.voice, 0, sizeof(state.music.voice));
	if (track < 0 || track >= 15) return;
	int best = 1 << 30;
	for (int version = 0; version < 3; version++) {
		const blob_t b = res(version * 15 + track);
		const size_t t = blob_find(b, "TIMB", 4), e = blob_find(b, "EVNT", 4);
		if (e == b.size) continue;
		int missing = 0;
		if (t < b.size) for (uint32_t i = 0; i < rd16(b, t + 8); i++) if (!find_timbre(rd8(b, t + 10 + i * 2), rd8(b, t + 11 + i * 2))) missing++;
		if (missing < best) { best = missing; state.music.song = b; state.music.start = e + 8; }
	}
	state.music.pos = state.music.start;
	state.music.delay = 0;
	for (int i = 0; i < 16; i++) {
		state.music.channel[i].program = 0; state.music.channel[i].volume = 100;
		state.music.channel[i].expression = 127; state.music.channel[i].bend = 1.0f;
	}
}

// start a note on a free FM voice
static void note_on(const int channel, const int key, const int velocity, const int duration) {
	const timbre_t *t = channel == 9 ? find_timbre(key, 127) : find_timbre(state.music.channel[channel].program, 0);
	if (!t || !velocity) return;
	fmvoice_t *v = &state.music.voice[0];
	for (int i = 0; i < MUSIC_VOICES; i++) {
		fmvoice_t *o = &state.music.voice[i];
		if (!o->on) { v = o; break; }
		if (o->age < v->age) v = o;
	}
	*v = (fmvoice_t){ .on = true, .channel = (uint8_t)channel, .key = (uint8_t)key, .left = duration, .age = ++state.music.age };
	const int transpose = t->transpose, note = channel == 9 ? transpose : key + transpose;
	v->base = 440.0f * powf(2.0f, (note - 69) / 12.0f);
	const uint32_t fb = t->reg[5];
	v->feedback = (fb >> 1) & 7; v->additive = fb & 1;
	const float gain = (velocity / 127.0f) * (state.music.channel[channel].volume / 127.0f) * (state.music.channel[channel].expression / 127.0f);
	for (int i = 0; i < 2; i++) {
		fmop_t *o = &v->op[i];
		const uint8_t *r = t->reg + i * 6;
		const uint32_t am = r[0], tl = r[1], ad = r[2], sr = r[3];
		static const float multiple[16] = { 0.5f, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 12, 12, 15, 15 };
		o->step = v->base * multiple[am & 15] / AUDIO_RATE;
		o->wave = r[4] & 3;
		o->hold = (am >> 5) & 1;
		o->level = (tl & 63) * 0.75f;
		if (i == 1 || v->additive) o->level += -20.0f * log10f(maxi((int)(gain * 1000), 1) / 1000.0f);
		o->sustain = (sr >> 4) == 15 ? 93.0f : (sr >> 4) * 3.0f;
		const float scale = (am & 16) ? clampi(note / 12 - 1, 0, 7) * 0.5f : clampi(note / 12 - 1, 0, 7) * 0.125f;
		const int rates[3] = { ad >> 4, ad & 15, sr & 15 };
		float speed[3];
		for (int k = 0; k < 3; k++) speed[k] = rates[k] ? powf(2.0f, rates[k] - 1 + scale) / AUDIO_RATE : 0;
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

// process one tick of the XMIDI sequence
static void music_tick(void) {
	const blob_t s = state.music.song;
	for (int i = 0; i < MUSIC_VOICES; i++) {
		fmvoice_t *v = &state.music.voice[i];
		if (v->on && v->left > 0 && !--v->left) v->op[0].stage = v->op[1].stage = 3;
	}
	if (state.music.delay > 0) { state.music.delay--; return; }
	while (state.music.pos < s.size) {
		const uint32_t c = rd8(s, state.music.pos);
		if (c < 0x80) {
			int d = 0;
			while (state.music.pos < s.size && rd8(s, state.music.pos) < 0x80) d += rd8(s, state.music.pos++);
			if (d) { state.music.delay = d - 1; return; }
			continue;
		}
		state.music.pos++;
		const int ch = c & 15;
		const uint32_t a = rd8(s, state.music.pos), b = rd8(s, state.music.pos + 1);
		switch (c >> 4) {
			case 0x9: state.music.pos += 2; note_on(ch, a, b, maxi(read_varlen(), 1)); break;
			case 0xb:
				state.music.pos += 2;
				if (a == 7) state.music.channel[ch].volume = b;
				if (a == 11) state.music.channel[ch].expression = b;
				break;
			case 0xc: state.music.pos++; state.music.channel[ch].program = a; break;
			case 0xe: state.music.pos += 2; state.music.channel[ch].bend = powf(2.0f, ((int)((b << 7) | a) - 8192) / 8192.0f * 2.0f / 12.0f); break;
			case 0xd: state.music.pos++; break;
			case 0xf:
				if (ch == 15) state.music.pos++;
				if (ch == 15 && a == 0x2f) { state.music.pos = state.music.start; state.music.delay = MUSIC_RATE; return; }
				state.music.pos += read_varlen();
				break;
			default: state.music.pos += 2; break;
		}
	}
	state.music.pos = state.music.start; state.music.delay = MUSIC_RATE;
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
	o->phase -= floorf(o->phase);
	float p = o->phase + modulation;
	p -= floorf(p);
	float v = sinf(p * 6.2831853f);
	if (o->wave == 1) v = v > 0 ? v : 0;
	if (o->wave == 2) v = fabsf(v);
	if (o->wave == 3) v = (p < 0.25f || (p >= 0.5f && p < 0.75f)) ? fabsf(v) : 0;
	return v * exp2f((o->env + o->level) * -0.16609640f);
}

// render music and sound effects
static void mix_audio(int16_t *out, const int count) {
	// the loudness is perceived logarithmic, a square is close enough
	const float m = (float)state.options.value[OPT_MUSIC] / 100.0f, s = (float)state.options.value[OPT_SOUND] / 100.0f, music = m * m, sound = s * s;
	for (int i = 0; i < count; i++) {
		float sum = 0;
		if (!state.options.mute_music && state.music.song.data) {
			state.music.clock += (float)MUSIC_RATE / AUDIO_RATE;
			if (state.music.clock >= 1.0f) { state.music.clock -= 1.0f; music_tick(); }
			for (int k = 0; k < MUSIC_VOICES; k++) {
				fmvoice_t *v = &state.music.voice[k];
				if (!v->on) continue;
				const float bend = state.music.channel[v->channel].bend;
				const float fb = v->feedback ? (v->fb[0] + v->fb[1]) * 0.5f * exp2f(v->feedback - 6.0f) : 0;
				const float m = fm_sample(&v->op[0], bend, fb);
				v->fb[1] = v->fb[0]; v->fb[0] = m;
				const float c = fm_sample(&v->op[1], bend, v->additive ? 0 : m * 4.0f);
				sum += (v->additive ? m + c : c) * 3500.0f * music;
				if (v->op[1].env >= 96.0f && v->op[1].stage) v->on = false;
			}
		}
		for (int k = 0; k < AUDIO_VOICES; k++) {
			if (!state.audio.voice[k].data) continue;
			const size_t p = state.audio.voice[k].pos >> 12;
			if (p >= state.audio.voice[k].size) { state.audio.voice[k].data = nullptr; continue; }
			sum += (state.audio.voice[k].data[p] - 128) * 90.0f * sound;
			state.audio.voice[k].pos += state.audio.voice[k].step;
		}
		out[i] = (int16_t)clampi((int)sum, -32768, 32767);
	}
}


//==[[ Drawing Routines ]]==============================================================================================

// return the palette index next to a color
static uint8_t nearest_color(const int r, const int g, const int b) {
	int best = 0, distance = 1 << 30;
	for (int i = 0; i < 256; i++) {
		const int dr = state.video.rgb[i][0] - r, dg = state.video.rgb[i][1] - g, db = state.video.rgb[i][2] - b;
		const int d = dr * dr + dg * dg + db * db;
		if (d < distance) { distance = d; best = i; }
	}
	return (uint8_t)best;
}

// load palette colors from a resource with 6 bit color components
static void load_palette(const int id, const int first, const int count) {
	const blob_t b = res(id);
	for (int i = 0; i < count * 3; i++) state.video.rgb[first + i / 3][i % 3] = (uint8_t)mini(rd8(b, i) * 255 / 63, 255);
}

// find the best colors for drawing texts
static void setup_inks(void) {
	static const uint8_t ink[INK_COUNT][3] = { { 0, 0, 0 }, { 255, 255, 255 }, { 255, 230, 60 }, { 250, 20, 20 }, { 30, 230, 30 }, { 150, 150, 150 } };
	for (int i = 0; i < INK_COUNT; i++) state.video.ink[i] = nearest_color(ink[i][0], ink[i][1], ink[i][2]);
}

// setup the palette for a full screen image
static void set_palette(const int id) {
	load_palette(id, 0, 256);
	setup_inks();
}

// setup the palette for the game screen: common colors, map tiles and the interface with the units of a race
static void set_game_palette(const int tileset) {
	load_palette(RES_PALETTE, 0, 256);
	load_palette(tileset + 2, 0, 128);
	load_palette(RES_RACE_PAL + G.race[ME], 128, 128);
	memset(state.video.rgb[0], 0, 3);
	setup_inks();
}

// check if the mouse is inside of an area
static bool mouse_in(const int x, const int y, const int w, const int h) {
	return state.input.x >= x && state.input.y >= y && state.input.x < x + w && state.input.y < y + h;
}

// limit drawing to a part of the screen
static void set_clip(const int x, const int y, const int w, const int h) {
	state.video.clip = (SDL_Rect){ x, y, w, h };
}

// draw single pixel
static inline void pset(const int x, const int y, const uint8_t color) {
	const SDL_Rect *c = &state.video.clip;
	if ((x < c->x) || (x >= c->x + c->w) || (y < c->y) || (y >= c->y + c->h)) return;
	const int zoom = state.video.zoom, stride = VIDEO_WIDTH * VIDEO_SCALE;
	for (int v = 0, pos = (y * stride + x) * zoom; v < zoom; v++, pos += stride) for (int u = 0; u < zoom; u++) {
		state.video.pixels[pos + u] = color;
		state.video.shade[pos + u] = 0;
	}
}

// draw a filled rectangle
static void fill_rect(const int x, const int y, const int w, const int h, const uint8_t color) {
	for (int i = 0; i < h; i++) for (int k = 0; k < w; k++) pset(x + k, y + i, color);
}

// draw the outline of a rectangle
static void draw_rect(const int x, const int y, const int w, const int h, const uint8_t color) {
	fill_rect(x, y, w, 1, color); fill_rect(x, y + h - 1, w, 1, color);
	fill_rect(x, y, 1, h, color); fill_rect(x + w - 1, y, 1, h, color);
}

// draw an image resource
static void draw_image(const int id, const int x, const int y, const bool transparent) {
	const blob_t b = res(id);
	const int w = rd16(b, 0), h = rd16(b, 2);
	for (int i = 0; i < h; i++) for (int k = 0; k < w; k++) {
		const uint8_t c = rd8(b, 4 + i * w + k);
		if (c || !transparent) pset(x + k, y + i, c);
	}
}

// draw a mouse cursor
static void draw_cursor(const int id) {
	const blob_t b = res(id);
	const int x = state.input.x - rd16(b, 0), y = state.input.y - rd16(b, 2), w = rd16(b, 4), h = rd16(b, 6);
	for (int i = 0; i < h; i++) for (int k = 0; k < w; k++) if (rd8(b, 8 + i * w + k)) pset(x + k, y + i, rd8(b, 8 + i * w + k));
}

// return the number of frames of a sprite
static int sprite_frames(const int id) { return rd16(res(id), 0); }

// draw a frame of a sprite centered at the given position, optionally mirrored and with swapped player colors
static void draw_sprite(const int id, const int frame, const int cx, const int cy, const bool flip, const bool recolor, const bool ghost) {
	const blob_t b = res(id);
	if (frame < 0 || frame >= (int)rd16(b, 0)) return;
	const int sw = rd8(b, 2), sh = rd8(b, 3), p = 4 + frame * 8;
	const int fx = rd8(b, p), fy = rd8(b, p + 1), fh = rd8(b, p + 3);
	const uint32_t offset = rd32(b, p + 4);
	const int fw = rd8(b, p + 2) + (offset >> 31 ? 256 : 0);
	const size_t data = offset & 0x7fffffff;
	const int left = cx - sw / 2, top = cy - sh / 2;
	for (int y = 0; y < fh; y++) for (int x = 0; x < fw; x++) {
		uint8_t c = rd8(b, data + (size_t)y * fw + x);
		if (!c || (ghost && ((x + y) & 1))) continue;
		if (recolor) {
			if (c >= 200 && c <= 207) c -= 24; else if (c >= 176 && c <= 183) c += 24;
		}
		pset(left + (flip ? sw - 1 - fx - x : fx + x), top + fy + y, c);
	}
}

// return the width of a character
static int char_width(const int font, const int c) {
	return c >= 32 && c < 128 ? (int)rd8(res(font), 4 + (c - 32) * 3 + 2) : 0;
}

// return the width of a text in pixels
static int text_width(const int font, const char *s) {
	int w = 0;
	for (; *s && *s != '\n' && *s != '\r'; s++) {
		if (*s == '@' && s[1]) { s++; continue; }
		w += char_width(font, *s);
	}
	return w;
}

// draw a text, "@1" and "@2" are switching between highlighted and normal color
static void draw_text(const int font, int x, const int y, const int ink, const char *s) {
	const blob_t b = res(font);
	const int h = rd8(b, 2);
	uint8_t color = state.video.ink[ink];
	for (; *s && *s != '\n' && *s != '\r'; s++) {
		if (*s == '@' && s[1]) { color = state.video.ink[*++s == '1' ? INK_YELLOW : ink]; continue; }
		if (*s < 32) continue;
		const int w = char_width(font, *s), stride = (w + 3) / 4;
		const size_t data = 4 + rd16(b, 4 + (*s - 32) * 3);
		for (int i = 0; i < h; i++) for (int k = 0; k < w; k++) {
			const int v = (rd8(b, data + i * stride + k / 4) >> ((k & 3) * 2)) & 3;
			if (v) pset(x + k, y + i, v == 1 ? color : state.video.ink[INK_BLACK]);
		}
		x += w;
	}
}

// draw a horizontally centered text
static void draw_text_center(const int font, const int x, const int y, const int ink, const char *s) {
	draw_text(font, x - text_width(font, s) / 2, y, ink, s);
}

// draw a text which ends at the given position
static void draw_text_right(const int font, const int x, const int y, const int ink, const char *s) {
	draw_text(font, x - text_width(font, s), y, ink, s);
}

// draw a text with word wrapping, returns the used height
static int draw_text_block(const int font, const int x, int y, const int w, const int ink, const char *s, const size_t size) {
	const int top = y, h = rd8(res(font), 2) + 2;
	char line[128]; size_t i = 0;
	while (i < size && s[i]) {
		size_t n = 0, last = 0; bool newline = false;
		while (i + n < size && s[i + n] && n < sizeof(line) - 1) {
			if (s[i + n] == '\n' || s[i + n] == '\r') { newline = true; break; }
			line[n] = s[i + n]; line[n + 1] = 0;
			if (text_width(font, line) > w) break;
			n++;
			if (s[i + n - 1] == ' ') last = n;
		}
		const bool wrapped = !newline && i + n < size && s[i + n];
		if (wrapped && last) n = last;
		if (wrapped && !n) n = 1;
		line[n] = 0;
		draw_text(font, x, y, ink, line);
		y += h; i += n;
		if (newline) i += (s[i] == '\r' && i + 1 < size && s[i + 1] == '\n') ? 2 : 1;
	}
	return y - top;
}

//==[[ Map Routines ]]==================================================================================================

static const int8_t DIR_X[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
static const int8_t DIR_Y[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };

// check if a position is inside of the map
static inline bool on_map(const int x, const int y) {
	return x >= 0 && y >= 0 && x < MAP_SIZE && y < MAP_SIZE;
}

// return the map cell of a position
static inline int cell_at(const int x, const int y) {
	return y * MAP_SIZE + x;
}

// return the direction for a vector
static int direction(const int dx, const int dy) {
	const int ax = abs(dx), ay = abs(dy);
	const int sx = ax * 2 < ay ? 0 : (dx > 0) - (dx < 0), sy = ay * 2 < ax ? 0 : (dy > 0) - (dy < 0);
	for (int i = 0; i < 8; i++) if (DIR_X[i] == sx && DIR_Y[i] == sy) return i;
	return 4;
}

// check for dungeon maps, they don't have trees, roads or walls
static bool is_dungeon(void) { return G.tileset == 195; }
static bool is_swamp(void) { return G.tileset == 192; }

// build all map tiles from the small 8x8 tiles
static void load_tiles(const int tileset) {
	if (state.tiles.loaded == tileset) return;
	const blob_t mega = res(tileset), mini = res(tileset + 1);
	state.tiles.count = mini.size ? mega.size / 8 < TILES_MAX ? (int)(mega.size / 8) : TILES_MAX : 0;
	for (int t = 0; t < state.tiles.count; t++) for (int part = 0; part < 4; part++) {
		const uint32_t w = rd16(mega, t * 8 + part * 2);
		const size_t data = (size_t)(w & 0xfffc) * 2;
		for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
			const int sx = w & 2 ? 7 - x : x, sy = w & 1 ? 7 - y : y;
			state.tiles.pixels[t][((part >> 1) * 8 + y) * TILE + (part & 1) * 8 + x] = (uint8_t)rd8(mini, data + sy * 8 + sx);
		}
	}
	state.tiles.loaded = tileset;
}

// choose the right tiles for a road or a wall and its neighbours
static void connect_tiles(const int x, const int y) {
	static const uint8_t roads[16] = { 10, 3, 0, 4, 1, 5, 11, 7, 2, 6, 12, 8, 14, 9, 13, 10 };
	static const uint8_t walls[16] = { 11, 1, 8, 0, 11, 11, 7, 3, 8, 2, 8, 4, 10, 5, 9, 6 };
	static const uint8_t broken[16] = { 23, 40, 30, 22, 23, 23, 29, 25, 30, 24, 30, 26, 32, 27, 31, 28 };
	if (is_dungeon()) return;
	for (int i = 0; i < 5; i++) {
		const int cx = x + (i ? DIR_X[(i - 1) * 2] : 0), cy = y + (i ? DIR_Y[(i - 1) * 2] : 0);
		if (!on_map(cx, cy)) continue;
		const int c = cell_at(cx, cy);
		const bool wall = G.wall[c], road = !wall && (G.flag[c] & FLAG_ROAD);
		if (!wall && !road) continue;
		int mask = 0;
		for (int k = 0; k < 4; k++) {
			const int nx = cx + DIR_X[k * 2], ny = cy + DIR_Y[k * 2];
			if (!on_map(nx, ny)) continue;
			const int n = cell_at(nx, ny);
			if (wall ? G.wall[n] > 0 : (G.flag[n] & FLAG_ROAD) != 0) mask |= 1 << k;
		}
		if (road) G.tile[c] = 56 + is_swamp() + roads[mask];
		else G.tile[c] = G.wall[c] > 60 ? 10 + walls[mask] : broken[mask];
	}
}

// place a road or a wall
static void place_road(const int x, const int y) {
	if (!on_map(x, y) || is_dungeon()) return;
	G.flag[cell_at(x, y)] |= FLAG_ROAD;
	connect_tiles(x, y);
}
static void place_wall(const int x, const int y) {
	if (!on_map(x, y) || is_dungeon()) return;
	G.wall[cell_at(x, y)] = 120;
	connect_tiles(x, y);
}

// damage a wall or a door
static void damage_wall(const int x, const int y, const int damage) {
	if (!on_map(x, y)) return;
	const int c = cell_at(x, y);
	if (!G.wall[c]) return;
	G.wall[c] = (uint8_t)maxi(G.wall[c] - damage, 0);
	if (!G.wall[c]) {
		G.flag[c] &= ~FLAG_WALL;
		if (is_dungeon()) G.tile[c] = G.tile[c] == 40 || G.tile[c] == 43 ? G.tile[c] + 1 : G.tile[c] < 20 ? G.tile[c] + 10 : G.tile[c];
		else G.tile[c] = G.ground[c];
	}
	connect_tiles(x, y);
}

// return the unit on a cell or nullptr
static inline unit_t *unit_on(const int c) {
	return G.occupied[c] ? &G.unit[G.occupied[c] - 1] : nullptr;
}

// check if the terrain is blocking
static inline bool terrain_blocked(const int c) {
	return (G.flag[c] & (FLAG_TREE | FLAG_WATER)) || G.wall[c];
}

// check for a tree which could be harvested
static bool is_tree(const int x, const int y) {
	return on_map(x, y) && !is_dungeon() && (G.flag[cell_at(x, y)] & FLAG_TREE);
}

// check if a player is controlled by a human
static bool is_human(const int owner) { return owner < G.humans; }

// check if a human player has already explored a cell
static bool is_seen(const int owner, const int c) { return G.seen[c] & (1 << owner); }

// check if a cell is inside of the sight radius around an area
static bool in_radius(const int cx, const int cy, const int x, const int y, const int w, const int h, const int radius) {
	const int dx = cx < x ? x - cx : maxi(cx - x - w + 1, 0), dy = cy < y ? y - cy : maxi(cy - y - h + 1, 0);
	return dx * dx + dy * dy <= radius * radius + 1;
}

// explore the map around a position, computer players know everything
static void reveal(const int owner, const int x, const int y, const int w, const int h, const int radius) {
	if (!is_human(owner)) return;
	for (int cy = maxi(y - radius, 0); cy < mini(y + h + radius, MAP_SIZE); cy++) for (int cx = maxi(x - radius, 0); cx < mini(x + w + radius, MAP_SIZE); cx++) {
		if (in_radius(cx, cy, x, y, w, h, radius)) G.seen[cell_at(cx, cy)] |= (uint8_t)(1 << owner);
	}
}


//==[[ Unit Routines ]]=================================================================================================

static bool is_building(const unit_t *u) { return u->type >= T_FARM; }
static bool is_worker(const unit_t *u) { return (u->type & ~1) == T_PEASANT; }
static bool is_caster(const int type) { return (type & ~1) == T_CONJURER || (type & ~1) == T_CLERIC || type == T_MEDIVH; }
static bool is_alive(const unit_t *u) { return u->used && !u->dying; }
static bool can_fight(const unit_t *u) { return !is_building(u) && (UNITS[u->type].damage || UNITS[u->type].pierce || u->type == T_WATER); }
static bool are_enemies(const int a, const int b) { return a != b && a != NEUTRAL && b != NEUTRAL && (is_human(a) || is_human(b)); }

// convert between units and handles, a handle becomes invalid when the unit is removed
static uint32_t handle_of(const unit_t *u) { return ((uint32_t)u->gen << 16) | (uint32_t)(u - G.unit + 1); }
static unit_t *unit_of(const uint32_t handle) {
	const uint32_t i = handle & 0xffff;
	if (!i || i > UNITS_MAX) return nullptr;
	unit_t *u = &G.unit[i - 1];
	return u->used && !u->dying && u->gen == handle >> 16 ? u : nullptr;
}

// return the maximum hit points of a unit
static int max_hp(const unit_t *u) { return u->type == T_MINE ? 1000 : UNITS[u->type].hp; }

// return the sprite resource of a unit
static int unit_sprite(const unit_t *u) {
	const int t = u->type;
	if (t >= T_FARM) return u->job == JOB_SITE ? RES_SPR_SITES + mini(t - T_FARM, 15) : RES_SPR_BUILDINGS + t - T_FARM;
	if (is_worker(u) && u->carry) return (u->carry == CARRY_WOOD ? RES_SPR_WOOD : RES_SPR_GOLD) + (t & 1);
	if (t == T_WATER) return 306;
	if (t >= T_SPIDER) return 277 + t;
	if (t >= T_GARONA) return 278 + t;
	return RES_SPR_UNITS + t;
}

// mark or clear the map cells below a unit
static void occupy(const unit_t *u, const bool set) {
	const uint16_t id = (uint16_t)(u - G.unit + 1);
	for (int y = u->y; y < u->y + UNITS[u->type].h; y++) for (int x = u->x; x < u->x + UNITS[u->type].w; x++) {
		if (!on_map(x, y)) continue;
		uint16_t *o = &G.occupied[cell_at(x, y)];
		if (set) *o = id; else if (*o == id) *o = 0;
	}
}

// check if a unit could stand on a cell
static bool cell_free(const int x, const int y) {
	return on_map(x, y) && !terrain_blocked(cell_at(x, y)) && !G.occupied[cell_at(x, y)];
}

// create a new unit
static unit_t *spawn_unit(const int type, const int owner, const int x, const int y) {
	if (type >= T_COUNT || owner >= PLAYERS || !on_map(x, y)) return nullptr;
	for (int i = 0; i < UNITS_MAX; i++) {
		unit_t *u = &G.unit[i];
		if (u->used) continue;
		const uint16_t gen = (uint16_t)((u->gen + 1) & 0x7fff);
		*u = (unit_t){ .used = 1, .type = (uint8_t)type, .owner = (uint8_t)owner, .x = (uint8_t)x, .y = (uint8_t)y, .gen = gen, .dir = (uint8_t)(rnd(5) + 2) };
		u->hp = (int16_t)max_hp(u);
		u->mana = is_caster(type) ? 100 : 0;
		if (type == T_MINE) u->gold = 25500;
		occupy(u, true);
		return u;
	}
	return nullptr;
}

// find a free cell around a unit, nearest to the preferred position
static bool find_exit(const unit_t *u, const int px, const int py, int *ex, int *ey) {
	for (int r = 1; r < 8; r++) {
		int best = 1 << 30;
		for (int y = u->y - r; y < u->y + UNITS[u->type].h + r; y++) for (int x = u->x - r; x < u->x + UNITS[u->type].w + r; x++) {
			if (!cell_free(x, y)) continue;
			const int d = (x - px) * (x - px) + (y - py) * (y - py);
			if (d < best) { best = d; *ex = x; *ey = y; }
		}
		if (best < 1 << 30) return true;
	}
	return false;
}

// distance in tiles between two areas
static int area_distance(const int ax, const int ay, const int aw, const int ah, const int bx, const int by, const int bw, const int bh) {
	const int dx = maxi(maxi(bx - (ax + aw - 1), ax - (bx + bw - 1)), 0), dy = maxi(maxi(by - (ay + ah - 1), ay - (by + bh - 1)), 0);
	return maxi(dx, dy);
}
static int unit_distance(const unit_t *a, const unit_t *b) {
	return area_distance(a->x, a->y, UNITS[a->type].w, UNITS[a->type].h, b->x, b->y, UNITS[b->type].w, UNITS[b->type].h);
}

// let a unit leave the building where it is hidden
static bool unhide(unit_t *u, const unit_t *building, const int px, const int py) {
	int x, y;
	if (!find_exit(building, px, py, &x, &y)) return false;
	u->x = (uint8_t)x; u->y = (uint8_t)y; u->hidden = 0; u->ox = u->oy = 0; u->path_len = 0;
	occupy(u, true);
	return true;
}

// find the nearest unit accepted by the conditions
static unit_t *find_unit(const unit_t *from, const int owner, const int type, const int range) {
	unit_t *best = nullptr; int distance = range + 1;
	for (int i = 0; i < UNITS_MAX; i++) {
		unit_t *u = &G.unit[i];
		if (!is_alive(u) || u->hidden || u->owner != owner || (u->type != type && (u->type & ~1) != type) || u->job == JOB_SITE) continue;
		const int d = unit_distance(from, u);
		if (d < distance) { distance = d; best = u; }
	}
	return best;
}

// find the best enemy in range, prefers units which are able to fight
static unit_t *find_enemy(const unit_t *from, const int range) {
	unit_t *best = nullptr; int score = 1 << 30;
	for (int i = 0; i < UNITS_MAX; i++) {
		unit_t *u = &G.unit[i];
		if (!is_alive(u) || u->hidden || u->type == T_MINE || !are_enemies(from->owner, u->owner)) continue;
		if (u->invisible > 0 || (is_human(from->owner) && !is_seen(from->owner, cell_at(u->x, u->y)))) continue;
		const int d = unit_distance(from, u);
		if (d > range) continue;
		const int s = d * 4 + (can_fight(u) ? 0 : is_building(u) ? 60 : 20);
		if (s < score) { score = s; best = u; }
	}
	return best;
}

// count units of a player, includes units which are currently trained when asked for
static int count_units(const int owner, const int type, const bool pending) {
	int n = 0;
	for (int i = 0; i < UNITS_MAX; i++) {
		const unit_t *u = &G.unit[i];
		if (!is_alive(u) || u->owner != owner) continue;
		if ((u->type & ~1) == type && (pending || u->job != JOB_SITE)) n++;
		if (pending && u->job == JOB_TRAIN && (u->job_type & ~1) == type) n++;
	}
	return n;
}

// calculate food supply and usage
static int food_supply(const int owner) {
	return count_units(owner, T_FARM, false) * 4 + count_units(owner, T_HALL, false) + count_units(owner, T_CASTLE, false) * 4;
}
static int food_usage(const int owner) {
	int n = 0;
	for (int i = 0; i < UNITS_MAX; i++) {
		const unit_t *u = &G.unit[i];
		if (is_alive(u) && u->owner == owner) n += (!is_building(u) && u->type < T_MEDIVH) + (u->job == JOB_TRAIN);
	}
	return n;
}

// show a message in the status line
static void show_status(const char *text) {
	SDL_strlcpy(state.ui.status, text, sizeof(state.ui.status));
	state.ui.status_time = TICK_RATE * 3;
}

// tell the player about something which happened to one of the own units or buildings
static void notify(const int owner, const int sound, const char *text) {
	if (owner == ME) { play_sound(G.race[ME], sound); show_status(text); }
}

// tell the player about problems
static bool deny(const int owner, const char *text) {
	notify(owner, SND_CANCEL, text);
	return false;
}

// the map has twice the detail in high resolution, this is the visible part of it
static inline int detail(void) { return state.options.hires ? VIDEO_SCALE : 1; }
static inline int view_w(void) { return VIEW_W * detail(); }
static inline int view_h(void) { return VIEW_H * detail(); }

// move the camera and keep it inside of the map
static void move_camera(const int x, const int y) {
	G.cam_x = clampi(x, 0, MAP_SIZE * TILE - view_w()); G.cam_y = clampi(y, 0, MAP_SIZE * TILE - view_h());
}

// check if a cell can be seen right now
static bool is_visible(const int c) { return state.options.fog ? state.fog.visible[c] : is_seen(ME, c); }

// return the pixels of a tile as the player knows it
static const uint8_t *shown_tile(const int c) { return state.tiles.pixels[mini(state.options.fog ? state.fog.tile[c] : G.tile[c], TILES_MAX - 1)]; }

// return the color which marks the units of a player
static uint8_t owner_ink(const int owner) { return state.video.ink[owner == ME ? INK_GREEN : owner == NEUTRAL ? INK_YELLOW : INK_RED]; }

// check if a unit or building can be seen right now
static bool is_shown(const unit_t *u) {
	if (!state.options.fog || u->owner == ME) return true;
	for (int y = u->y; y < u->y + UNITS[u->type].h; y++) for (int x = u->x; x < u->x + UNITS[u->type].w; x++) if (on_map(x, y) && state.fog.visible[cell_at(x, y)]) return true;
	return false;
}

// check if the remembered building is still standing
static bool is_standing(const int i) {
	const unit_t *u = &G.unit[i], *m = &state.fog.memory[i];
	return m->used && is_alive(u) && u->gen == m->gen;
}

// return the index of the remembered building on a cell or -1
static int remembered_at(const int x, const int y) {
	for (int i = 0; i < UNITS_MAX; i++) {
		const unit_t *m = &state.fog.memory[i];
		if (m->used && x >= m->x && y >= m->y && x < m->x + UNITS[m->type].w && y < m->y + UNITS[m->type].h) return i;
	}
	return -1;
}

// the far seeing spell shows an area for some time
static void fog_glimpse(const int x, const int y) {
	for (int cy = 0; cy < MAP_SIZE; cy++) for (int cx = 0; cx < MAP_SIZE; cx++)
		if (in_radius(cx, cy, x, y, 1, 1, FAR_SIGHT)) state.fog.glimpse[cell_at(cx, cy)] = G.clock + FAR_SIGHT_TICKS;
}

// calculate the visible cells and remember what is there
static void update_fog(void) {
	if (!state.options.fog) return;
	for (int c = 0; c < MAP_CELLS; c++) state.fog.visible[c] = state.fog.glimpse[c] > G.clock;
	for (int i = 0; i < UNITS_MAX; i++) {
		const unit_t *u = &G.unit[i];
		if (!is_alive(u) || u->hidden || u->owner != ME) continue;
		const int w = UNITS[u->type].w, h = UNITS[u->type].h;
		for (int y = maxi(u->y - SIGHT, 0); y < mini(u->y + h + SIGHT, MAP_SIZE); y++) for (int x = maxi(u->x - SIGHT, 0); x < mini(u->x + w + SIGHT, MAP_SIZE); x++)
			if (in_radius(x, y, u->x, u->y, w, h, SIGHT)) state.fog.visible[cell_at(x, y)] = true;
	}

	// explored parts are remembered with their current state when the fog starts
	const bool start = !state.fog.ready;
	for (int c = 0; c < MAP_CELLS; c++) if (start || state.fog.visible[c]) state.fog.tile[c] = G.tile[c];
	for (int i = 0; i < UNITS_MAX; i++) {
		const unit_t *u = &G.unit[i];
		unit_t *m = &state.fog.memory[i];
		if (start) m->used = 0;
		if (is_alive(u) && is_building(u)) {
			bool see = is_shown(u);
			if (start) for (int y = u->y; y < u->y + UNITS[u->type].h; y++) for (int x = u->x; x < u->x + UNITS[u->type].w; x++) see |= on_map(x, y) && is_seen(ME, cell_at(x, y));
			if (see) { *m = *u; continue; }
		}
		// forget destroyed buildings as soon as their place is visible
		if (m->used && !is_standing(i)) for (int y = m->y; y < m->y + UNITS[m->type].h; y++) for (int x = m->x; x < m->x + UNITS[m->type].w; x++)
			if (on_map(x, y) && state.fog.visible[cell_at(x, y)]) m->used = 0;
	}
	state.fog.ready = true;

	// units which have disappeared are not selected anymore
	for (int i = 0; i < SELECT_MAX; i++) {
		const unit_t *u = unit_of(state.ui.select[i]);
		if (u && !is_shown(u)) state.ui.select[i] = 0;
	}
}

// check if a sound or effect would be noticed by the player
static bool on_screen(const int x, const int y) {
	const int px = x * TILE - G.cam_x, py = y * TILE - G.cam_y;
	return px > -48 && py > -48 && px < view_w() + 16 && py < view_h() + 16 && on_map(x, y) && is_visible(cell_at(x, y));
}
static void sound_at(const int x, const int y, const int slot) {
	if (on_screen(x, y)) play_sound(G.race[ME], slot);
}

// clear the current order of a unit
static void unit_stop(unit_t *u) {
	u->order = ORDER_STOP; u->target = 0; u->path_len = u->path_pos = 0; u->timer = 0; u->wait = 0;
}

// give a unit a new order
static void unit_order(unit_t *u, const int order, const int x, const int y, const unit_t *target, const int arg) {
	if (is_building(u) || u->hidden) return;
	unit_stop(u);
	u->order = (uint8_t)order; u->tx = (uint8_t)clampi(x, 0, MAP_SIZE - 1); u->ty = (uint8_t)clampi(y, 0, MAP_SIZE - 1);
	u->target = target ? handle_of(target) : 0; u->arg = (uint8_t)arg;
}

// remove a unit from the map
static void remove_unit(unit_t *u) {
	occupy(u, false);
	u->used = 0;
}


//==[[ Pathfinding ]]===================================================================================================

// binary heap for the open list
static void heap_push(const uint32_t f, const int cell) {
	if (state.path.count >= (int)SDL_arraysize(state.path.heap)) return;
	int i = state.path.count++;
	while (i && state.path.heap[(i - 1) / 2].f > f) { state.path.heap[i] = state.path.heap[(i - 1) / 2]; i = (i - 1) / 2; }
	state.path.heap[i].f = f; state.path.heap[i].cell = (uint16_t)cell;
}
static int heap_pop(void) {
	const int cell = state.path.heap[0].cell;
	const typeof(state.path.heap[0]) last = state.path.heap[--state.path.count];
	int i = 0;
	for (int k = 1; k < state.path.count; k = i * 2 + 1) {
		if (k + 1 < state.path.count && state.path.heap[k + 1].f < state.path.heap[k].f) k++;
		if (state.path.heap[k].f >= last.f) break;
		state.path.heap[i] = state.path.heap[k]; i = k;
	}
	state.path.heap[i] = last;
	return cell;
}

// check if a tree is next to a position
static bool near_tree(const int x, const int y, int *tx, int *ty) {
	for (int d = 0; d < 8; d++) if (is_tree(x + DIR_X[d], y + DIR_Y[d])) { *tx = x + DIR_X[d]; *ty = y + DIR_Y[d]; return true; }
	return false;
}

// computer units can change places with waiting friends, this prevents a crowd from blocking its own base
static bool can_swap(const unit_t *u, const unit_t *other) {
	return !is_human(u->owner) && u->owner < NEUTRAL && other->owner == u->owner && !is_building(other) && !other->moving && !other->hidden && other->order == ORDER_STOP;
}

// find a path to an area (or to the next tree when the width is zero), returns true when the goal is reachable
static bool find_path(unit_t *u, const int gx, const int gy, const int gw, const int gh, const int range) {
	const int start = cell_at(u->x, u->y);
	int best = start, best_h = 1 << 30, found = -1, tx, ty;
	memset(state.path.cost, 0xff, sizeof(state.path.cost));
	memset(state.path.closed, 0, sizeof(state.path.closed));
	state.path.count = 0; state.path.cost[start] = 0;
	heap_push(0, start);
	while (state.path.count) {
		const int c = heap_pop(), x = c % MAP_SIZE, y = c / MAP_SIZE;
		if (state.path.closed[c]) continue;
		state.path.closed[c] = 1;
		const int h = gw ? area_distance(x, y, 1, 1, gx, gy, gw, gh) : 0;
		if (gw ? h <= range : near_tree(x, y, &tx, &ty)) { found = c; break; }
		if (gw && h < best_h) { best_h = h; best = c; }
		for (int d = 0; d < 8; d++) {
			const int nx = x + DIR_X[d], ny = y + DIR_Y[d];
			if (!on_map(nx, ny)) continue;
			const int n = cell_at(nx, ny);
			if (state.path.closed[n] || terrain_blocked(n)) continue;
			if ((d & 1) && (terrain_blocked(cell_at(nx, y)) || terrain_blocked(cell_at(x, ny)))) continue;
			uint32_t cost = state.path.cost[c] + (d & 1 ? 14 : 10);
			const unit_t *o = unit_on(n);
			if (o && o != u) {
				// moving units will be gone soon
				if (can_swap(u, o)) cost += 30;
				else if (!o->moving || abs(nx - u->x) + abs(ny - u->y) < 3) continue;
				else cost += 20;
			}
			if (cost >= state.path.cost[n]) continue;
			state.path.cost[n] = cost; state.path.from[n] = (uint8_t)d;
			heap_push(cost + (gw ? area_distance(nx, ny, 1, 1, gx, gy, gw, gh) * 10 : 0), n);
		}
	}
	int c = found >= 0 ? found : gw ? best : start, n = 0;
	for (int k = c; k != start; n++) k -= DIR_Y[state.path.from[k]] * MAP_SIZE + DIR_X[state.path.from[k]];
	u->path_len = (uint8_t)mini(n, PATH_MAX_LEN); u->path_pos = 0;
	for (; n > 0; n--) {
		const int d = state.path.from[c];
		if (n <= PATH_MAX_LEN) u->path[n - 1] = (uint8_t)d;
		c -= DIR_Y[d] * MAP_SIZE + DIR_X[d];
	}
	return found >= 0;
}

// speed of a unit in 1/256 pixels per tick
static int unit_speed(const unit_t *u) {
	switch (u->type) {
		case T_CATAPULT: case T_CATAPULT + 1: return 120;
		case T_KNIGHT: case T_KNIGHT + 1: return 270 + G.upgrade[u->owner][UP_HORSE] * 50;
		case T_SCORPION: case T_SPIDER: case T_DAEMON: return 260;
		default: return 190;
	}
}

// move a unit towards an area, returns 1 on arrival, 0 while moving and -1 when there is no way
static int unit_walk(unit_t *u, const int gx, const int gy, const int gw, const int gh, const int range) {
	if (u->moving) return 0;
	int tx, ty;
	if (gw ? area_distance(u->x, u->y, 1, 1, gx, gy, gw, gh) <= range : near_tree(u->x, u->y, &tx, &ty)) { u->path_len = 0; return 1; }
	if (u->wait > 0) { u->wait--; return 0; }
	const uint16_t goal = gw ? (uint16_t)(cell_at(gx, gy) + 1) : 0;
	if (u->path_pos >= u->path_len || u->path_goal != goal) {
		const bool reachable = find_path(u, gx, gy, gw, gh, range);
		u->path_goal = goal;
		if (!u->path_len) { u->wait = 15 + rnd(15); return reachable ? 0 : -1; }
	}
	const int d = u->path[u->path_pos], nx = u->x + DIR_X[d], ny = u->y + DIR_Y[d];
	u->dir = (uint8_t)d;
	unit_t *o = on_map(nx, ny) && !terrain_blocked(cell_at(nx, ny)) ? unit_on(cell_at(nx, ny)) : nullptr;
	unit_t *friend = o && can_swap(u, o) ? o : nullptr;
	if (!friend && !cell_free(nx, ny)) { u->path_len = 0; u->wait = 4 + rnd(8); return 0; }
	occupy(u, false);
	if (friend) {
		occupy(friend, false);
		friend->x = u->x; friend->y = u->y; friend->dir = (uint8_t)((d + 4) % 8); friend->timer = 0;
		friend->ox = DIR_X[d] * TILE * 256; friend->oy = DIR_Y[d] * TILE * 256; friend->moving = 1;
		occupy(friend, true);
	}
	u->x = (uint8_t)nx; u->y = (uint8_t)ny; u->path_pos++;
	occupy(u, true);
	u->ox = -DIR_X[d] * TILE * 256; u->oy = -DIR_Y[d] * TILE * 256; u->moving = 1;
	reveal(u->owner, nx, ny, 1, 1, 5);
	return 0;
}

// advance the movement between two tiles
static void unit_glide(unit_t *u) {
	const int s = unit_speed(u) * ((u->dir & 1) ? 181 : 256) / 256;
	u->ox = u->ox > 0 ? maxi(u->ox - s, 0) : mini(u->ox + s, 0);
	u->oy = u->oy > 0 ? maxi(u->oy - s, 0) : mini(u->oy + s, 0);
	u->anim++;
	if (!u->ox && !u->oy) u->moving = 0;
}


//==[[ Combat Routines ]]===============================================================================================

// create an effect or a projectile
static shot_t *spawn_shot(const int sprite, const int x, const int y, const int ticks) {
	for (int i = 0; i < SHOTS_MAX; i++) {
		if (G.shot[i].used) continue;
		G.shot[i] = (shot_t){ .used = 1, .sprite = (int16_t)sprite, .x = x * 256, .y = y * 256, .timer = ticks, .total = ticks, .dir = 0xff };
		return &G.shot[i];
	}
	return nullptr;
}

// kill a unit
static void kill_unit(unit_t *u, const int killer) {
	if (!is_alive(u)) return;
	unit_t *worker = unit_of(u->home);
	if (is_building(u)) {
		if (u->job == JOB_SITE && worker && worker->hidden) unhide(worker, u, u->x, u->y);
		if (killer != u->owner && killer < PLAYERS) G.razed[killer]++;
		sound_at(u->x, u->y, SND_COLLAPSE + rnd(3));
		spawn_shot(RES_SPR_COLLAPSE, (u->x * 2 + UNITS[u->type].w) * TILE / 2, (u->y * 2 + UNITS[u->type].h) * TILE / 2 - 8, 17 * 4);
		// units inside of the building are leaving
		for (int i = 0; i < UNITS_MAX; i++) {
			unit_t *o = &G.unit[i];
			if (is_alive(o) && o->hidden && o->home == handle_of(u)) { unhide(o, u, u->x, u->y); unit_stop(o); }
		}
		remove_unit(u);
		return;
	}
	if (killer != u->owner && killer < PLAYERS) G.killed[killer]++;
	occupy(u, false);
	if ((u->type & ~1) == T_CATAPULT) sound_at(u->x, u->y, SND_EXPLODE);
	else sound_at(u->x, u->y, SND_DEAD + (u->type < T_MEDIVH ? u->type & 1 : 1));
	u->dying = 1; u->timer = 0; u->hp = 0; u->moving = 0;
}

// hurt a unit
static void damage_unit(unit_t *u, const int damage, const int attacker, const unit_t *source) {
	if (!is_alive(u) || u->type == T_MINE || u->shield > 0 || damage <= 0) return;
	if (state.cheat.invincible && is_human(u->owner)) return;
	if (u->owner == ME && are_enemies(ME, attacker) && G.clock > (uint32_t)state.ui.help_time) {
		state.ui.help_time = (int)G.clock + TICK_RATE * 20;
		if (!on_screen(u->x, u->y)) {
			play_sound(G.race[ME], is_building(u) ? SND_TOWN_HELP : SND_HELP);
			show_status(is_building(u) ? "village under attack" : "we're under attack");
		}
	}
	u->hp = (int16_t)maxi(u->hp - damage, 0);
	if (!u->hp) { kill_unit(u, attacker); return; }

	// strike back
	if (source && can_fight(u) && are_enemies(u->owner, source->owner) && (u->order == ORDER_STOP || (u->order == ORDER_ADVANCE && !u->target))) {
		if (u->order == ORDER_STOP) unit_order(u, ORDER_ATTACK, source->x, source->y, source, 0);
		else u->target = handle_of(source);
	}
}

// calculate the damage of an attack
static int attack_damage(const unit_t *u, const unit_t *target) {
	const int kind = u->type & ~1, level = u->type < T_CATAPULT || kind == T_KNIGHT ? G.upgrade[u->owner][UP_SWORD] : 0;
	const int strength = UNITS[u->type].damage + level * 2, pierce = UNITS[u->type].pierce + (kind == T_ARCHER ? G.upgrade[u->owner][UP_ARROW] : 0);
	if (kind == T_CATAPULT && u->type < T_FARM) return strength;
	const int armor = target ? UNITS[target->type].armor + (target->type < T_PEASANT || (target->type & ~1) == T_KNIGHT ? G.upgrade[target->owner][UP_SHIELD] * 2 : 0) : 0;
	const int hit = strength ? maxi(strength - rnd(strength / 2 + 1) - armor, 0) : 0;
	return maxi(hit + (u->type == T_WATER ? 40 - rnd(10) : pierce), 1);
}

// hurt everything around a position
static void splash_damage(const int x, const int y, const int damage, const int owner, const bool friendly) {
	uint32_t done[25]; int n = 0;
	for (int cy = y - 1; cy <= y + 1; cy++) for (int cx = x - 1; cx <= x + 1; cx++) {
		if (!on_map(cx, cy)) continue;
		const int hit = cx == x && cy == y ? damage : damage / 4;
		damage_wall(cx, cy, hit);
		unit_t *u = unit_on(cell_at(cx, cy));
		if (!u) continue;
		bool seen = false;
		for (int i = 0; i < n; i++) seen |= done[i] == handle_of(u);
		if (seen || (!friendly && !are_enemies(owner, u->owner))) continue;
		done[n++] = handle_of(u);
		// the center decides about the damage of large buildings
		const bool center = on_map(x, y) && unit_on(cell_at(x, y)) == u;
		damage_unit(u, center ? damage : damage / 4, owner, nullptr);
	}
}

// execute an attack
static void strike(unit_t *u, unit_t *target, const int tx, const int ty) {
	const int cx = target ? target->x * 2 + UNITS[target->type].w : tx * 2 + 1, cy = target ? target->y * 2 + UNITS[target->type].h : ty * 2 + 1;
	const int damage = attack_damage(u, target);
	const bool catapult = (u->type & ~1) == T_CATAPULT;
	if (UNITS[u->type].range <= 1) {
		sound_at(u->x, u->y, is_worker(u) || u->type >= T_MEDIVH ? SND_FIST : SND_SWORD + rnd(3));
		if (target) damage_unit(target, damage, u->owner, u); else damage_wall(tx, ty, damage);
		return;
	}
	const int kind = u->type & ~1;
	const int sprite = catapult ? RES_SPR_ROCK : kind == T_ARCHER ? RES_SPR_ARROW : u->type == T_WATER ? RES_SPR_WATERBOLT : RES_SPR_FIREBOLT;
	const int sx = u->x * TILE + 8, sy = u->y * TILE + 8, ex = cx * TILE / 2, ey = cy * TILE / 2;
	const int length = maxi((int)sqrtf((float)((ex - sx) * (ex - sx) + (ey - sy) * (ey - sy))), 1), ticks = maxi(length / (catapult ? 4 : 7), 1);
	shot_t *s = spawn_shot(sprite, sx, sy, ticks);
	if (s) {
		s->owner = u->owner; s->damage = (int16_t)damage; s->target = target ? handle_of(target) : 0;
		s->dx = (ex - sx) * 256 / ticks; s->dy = (ey - sy) * 256 / ticks; s->splash = catapult ? 1 : 0;
		s->dir = (uint8_t)direction(ex - sx, ey - sy);
	}
	sound_at(u->x, u->y, catapult ? SND_CATAPULT : kind == T_ARCHER ? SND_ARROW : SND_FIREBALL);
}

// move all projectiles and effects
static void update_shots(void) {
	for (int i = 0; i < SHOTS_MAX; i++) {
		shot_t *s = &G.shot[i];
		if (!s->used) continue;
		s->x += s->dx; s->y += s->dy; s->age++;
		const int x = s->x / 256 / TILE, y = s->y / 256 / TILE;
		if (s->splash == 2 && s->age % 15 == 0) splash_damage(x, y, s->damage, s->owner, true); // poison cloud
		if (--s->timer > 0) continue;
		const shot_t hit = *s;
		s->used = 0;
		if (hit.splash == 1) {
			splash_damage(x, y, hit.damage, hit.owner, true);
			spawn_shot(RES_SPR_EXPLODE, hit.x / 256, hit.y / 256, 6 * 4);
			sound_at(x, y, SND_ROCK_HIT);
		} else if (!hit.splash && hit.damage) {
			unit_t *t = unit_of(hit.target);
			if (t) damage_unit(t, hit.damage, hit.owner, nullptr); else damage_wall(x, y, hit.damage);
		}
	}
}

// upgrades: the building which researches them, the bit of the scenario which allows a spell (those have a single level,
// all other upgrades have two), tool tips and the icons of the first level for both races
static const struct { uint8_t building, bit, tip[2], icon[2]; } UPGRADES[UP_COUNT] = {
	[UP_ARROW] = { T_MILL, 0, { 54, 52 }, { 72, 75 } },
	[UP_SWORD] = { T_SMITH, 0, { 51, 53 }, { 64, 67 } },
	[UP_HORSE] = { T_STABLE, 0, { 49, 50 }, { 77, 69 } },
	[UP_SCORPION] = { T_TOWER, 18, { 57, 57 }, { 48, 45 } },
	[UP_RAIN] = { T_TOWER, 19, { 59, 58 }, { 88, 92 } },
	[UP_ELEMENTAL] = { T_TOWER, 20, { 60, 60 }, { 52, 51 } },
	[UP_HEAL] = { T_CHURCH, 15, { 64, 61 }, { 85, 89 } },
	[UP_SIGHT] = { T_CHURCH, 16, { 65, 62 }, { 86, 90 } },
	[UP_INVISIBLE] = { T_CHURCH, 17, { 66, 63 }, { 87, 91 } },
	[UP_SHIELD] = { T_SMITH, 0, { 55, 56 }, { 80, 83 } },
};

// spells: each race has its own version of the six spells, the icons are the ones of their upgrades
static const struct { uint8_t up, tip[2], mana; } SPELLS[6] = {
	{ UP_SCORPION, { 24, 27 }, 60 }, { UP_RAIN, { 25, 28 }, 80 }, { UP_ELEMENTAL, { 26, 29 }, 200 },
	{ UP_HEAL, { 30, 33 }, 40 }, { UP_SIGHT, { 31, 34 }, 70 }, { UP_INVISIBLE, { 32, 35 }, 100 },
};

// cast a spell on a map position, returns false when nothing happened
static bool cast_spell(unit_t *u, const int spell, const int x, const int y) {
	const int orc = u->type & 1;
	unit_t *t = on_map(x, y) ? unit_on(cell_at(x, y)) : nullptr;
	if (u->mana < SPELLS[spell].mana) return deny(u->owner, "Not enough mana to cast spell");
	switch (spell) {
		case 0: case 2: {
			const int type = spell == 0 ? (orc ? T_SPIDER : T_SCORPION) : (orc ? T_DAEMON : T_WATER);
			for (int i = spell == 0 ? 2 : 1; i > 0; i--) {
				int ex, ey;
				if (!find_exit(u, x, y, &ex, &ey)) return false;
				unit_t *n = spawn_unit(type, u->owner, ex, ey);
				if (n) n->life = TICK_RATE * 60;
			}
			break;
		}
		case 1:
			if (orc) {
				shot_t *s = spawn_shot(RES_SPR_CLOUD, x * TILE + 8, y * TILE + 8, TICK_RATE * 8);
				if (s) { s->splash = 2; s->damage = 10; s->owner = u->owner; }
			} else for (int i = 0; i < 6; i++) {
				const int ticks = 20 + i * 8;
				shot_t *s = spawn_shot(RES_SPR_FIREBALL, (x + rnd(5) - 2) * TILE + 8, (y + rnd(5) - 2) * TILE + 8 - ticks * 4, ticks);
				if (s) { s->splash = 1; s->damage = 40; s->owner = u->owner; s->dy = 4 * 256; s->dir = 4; }
			}
			break;
		case 3:
			if (orc) {
				bool any = false;
				for (int i = 0; i < UNITS_MAX; i++) {
					unit_t *d = &G.unit[i];
					if (!d->used || !d->dying || d->type >= T_MEDIVH || (d->type & ~1) == T_CATAPULT || abs(d->x - x) > 2 || abs(d->y - y) > 2 || !cell_free(d->x, d->y)) continue;
					const int dx = d->x, dy = d->y;
					d->used = 0; any = true;
					unit_t *n = spawn_unit(T_SKELETON, u->owner, dx, dy);
					if (n) n->life = TICK_RATE * 90;
				}
				if (!any) return false;
			} else {
				if (!t || is_building(t)) return deny(u->owner, "Cannot cast on buildings.");
				t->hp = (int16_t)mini(t->hp + 25, max_hp(t));
				spawn_shot(RES_SPR_HEAL, x * TILE + 8, y * TILE + 8, 24);
			}
			break;
		case 4: reveal(u->owner, x, y, 1, 1, FAR_SIGHT); if (u->owner == ME) fog_glimpse(x, y); break;
		case 5:
			if (!t || is_building(t)) return deny(u->owner, "Cannot cast on buildings.");
			if (orc) { t->shield = TICK_RATE * 15; t->hp = (int16_t)maxi(t->hp / 2, 1); } else t->invisible = TICK_RATE * 40;
			break;
	}
	u->mana -= SPELLS[spell].mana;
	sound_at(u->x, u->y, SND_FIREBALL);
	return true;
}


//==[[ Economy Routines ]]==============================================================================================

// check if the scenario allows to build a type or research an upgrade
static bool type_allowed(const int owner, const int type) {
	const int bit = type >= T_FARM ? 7 + (type - T_FARM) / 2 : type / 2;
	if (!(G.allowed & (1u << bit))) return false;
	switch (type & ~1) {
		case T_CATAPULT: return count_units(owner, T_SMITH, false) && count_units(owner, T_MILL, false);
		case T_KNIGHT: return count_units(owner, T_STABLE, false) > 0;
		case T_ARCHER: return count_units(owner, T_MILL, false) > 0;
		case T_CHURCH: case T_SMITH: return count_units(owner, T_BARRACKS, false) && count_units(owner, T_MILL, false);
		case T_STABLE: case T_TOWER: return count_units(owner, T_SMITH, false) > 0;
		default: return true;
	}
}
static bool upgrade_allowed(const int owner, const int up) {
	const int level = G.upgrade[owner][up], bit = UPGRADES[up].bit;
	return bit ? !level && (G.allowed & (1u << bit)) : level < 2;
}
static int upgrade_cost(const int owner, const int up) { return 750 * (G.upgrade[owner][up] + 1); }

// check if a building trains a type of unit or researches an upgrade
static bool trains(const unit_t *u, const int type) {
	return type < T_COUNT && TYPES[type].trainer && (u->type & 1) == (type & 1) && (u->type & ~1) == TYPES[type].trainer;
}
static bool researches(const unit_t *u, const int up) {
	return up < UP_COUNT && (u->type & ~1) == UPGRADES[up].building;
}

// check if a worker is able to construct a type, the town hall can only be rebuilt
static bool constructs(const unit_t *u, const int type) {
	return is_worker(u) && type >= T_FARM && type < T_CASTLE && (u->type & 1) == (type & 1) && type_allowed(u->owner, type) && ((type & ~1) != T_HALL || !count_units(u->owner, T_HALL, true));
}

// check if a caster has learned a spell
static bool knows_spell(const unit_t *u, const int spell) {
	return is_caster(u->type) && spell < 6 && G.upgrade[u->owner][SPELLS[spell].up] && (spell < 3) == ((u->type & ~1) == T_CONJURER);
}

// spend resources
static bool pay(const int owner, const int gold, const int wood) {
	if (G.gold[owner] < gold) return deny(owner, "Not enough gold...mine more gold");
	if (G.wood[owner] < wood) return deny(owner, "Not enough lumber...chop more trees");
	G.gold[owner] -= gold; G.wood[owner] -= wood;
	return true;
}

// check if a building could be placed, human players have to build next to roads
static const char *placement_error(const int owner, const int type, const int x, const int y, const unit_t *builder) {
	const int w = UNITS[type].w, h = UNITS[type].h;
	if (!on_map(x, y) || !on_map(x + w - 1, y + h - 1)) return "You cannot build off the map";
	for (int cy = y; cy < y + h; cy++) for (int cx = x; cx < x + w; cx++) {
		const int c = cell_at(cx, cy), o = G.occupied[c];
		if (is_human(owner) && !is_seen(owner, c)) return "You must explore there first";
		if (terrain_blocked(c) || (G.flag[c] & (FLAG_NOBUILD | FLAG_ROAD)) || (o && (!builder || o != (int)(builder - G.unit) + 1))) return "You cannot build there";
	}
	// keep some space around gold mines
	for (int i = 0; i < UNITS_MAX; i++) {
		const unit_t *u = &G.unit[i];
		if (u->used && u->type == T_MINE && area_distance(x, y, w, h, u->x, u->y, UNITS[T_MINE].w, UNITS[T_MINE].h) < 3) return "You cannot build there";
	}
	if (!is_human(owner) || type / 2 == T_HALL / 2) return nullptr;
	for (int cy = y - 1; cy <= y + h; cy++) for (int cx = x - 1; cx <= x + w; cx++) {
		const bool corner = (cx < x || cx >= x + w) && (cy < y || cy >= y + h);
		if (!corner && on_map(cx, cy) && (G.flag[cell_at(cx, cy)] & FLAG_ROAD)) return nullptr;
	}
	return "You must build near cobbled road";
}

// build a road or a wall
static void build_tile(const int owner, const bool wall, const int x, const int y) {
	if (!on_map(x, y)) return;
	const int c = cell_at(x, y);
	if (!is_seen(owner, c)) { deny(owner, "You must explore there first"); return; }
	if (terrain_blocked(c) || G.occupied[c] || (G.flag[c] & FLAG_NOBUILD) || (G.flag[c] & FLAG_ROAD)) return;
	bool near = false;
	for (int d = 0; d < 8; d += 2) {
		const int nx = x + DIR_X[d], ny = y + DIR_Y[d];
		if (!on_map(nx, ny)) continue;
		const int n = cell_at(nx, ny);
		const unit_t *o = unit_on(n);
		near |= (G.flag[n] & FLAG_ROAD) || G.wall[n] || (o && o->owner == owner && is_building(o));
	}
	if (!near) { deny(owner, "You must build near your buildings"); return; }
	if (!pay(owner, wall ? 100 : 50, 0)) return;
	if (wall) place_wall(x, y); else place_road(x, y);
	if (owner == ME) play_sound(G.race[ME], SND_BUILD);
}

// start training or researching
static bool start_job(unit_t *u, const int job, const int what) {
	if (u->job) return false;
	if (job == JOB_TRAIN) {
		if (food_usage(u->owner) >= food_supply(u->owner)) return deny(u->owner, "Not enough food...build more farms");
		if (!pay(u->owner, UNITS[what].gold, UNITS[what].wood)) return false;
		u->total = maxi(UNITS[what].time, 10) * 6;
	} else {
		if (!upgrade_allowed(u->owner, what) || !pay(u->owner, upgrade_cost(u->owner, what), 0)) return false;
		u->total = 100 * 6 * (G.upgrade[u->owner][what] + 1);
	}
	u->job = (uint8_t)job; u->job_type = (uint8_t)what; u->progress = 0;
	return true;
}

// cancel training, researching or constructing
static void cancel_job(unit_t *u) {
	const int o = u->owner;
	if (u->job == JOB_TRAIN) { G.gold[o] += UNITS[u->job_type].gold; G.wood[o] += UNITS[u->job_type].wood; }
	if (u->job == JOB_RESEARCH) G.gold[o] += upgrade_cost(o, u->job_type);
	if (u->job == JOB_SITE) { G.gold[o] += UNITS[u->type].gold; G.wood[o] += UNITS[u->type].wood; kill_unit(u, o); return; }
	u->job = JOB_NONE;
}

// update a building
static void update_building(unit_t *u) {
	if (!u->job) return;
	const int step = state.cheat.hurry && is_human(u->owner) ? 20 : 1, before = u->progress;
	u->progress = mini(u->progress + step, u->total);
	if (u->job == JOB_SITE) u->hp = (int16_t)mini(u->hp + u->progress * max_hp(u) / u->total - before * max_hp(u) / u->total, max_hp(u));
	if (u->progress < u->total) return;
	const int job = u->job;
	u->job = JOB_NONE;
	if (job == JOB_SITE) {
		unit_t *worker = unit_of(u->home);
		u->home = 0; G.built[u->owner]++;
		if (worker) { unhide(worker, u, worker->tx, worker->ty); unit_stop(worker); }
		reveal(u->owner, u->x, u->y, UNITS[u->type].w, UNITS[u->type].h, 5);
		notify(u->owner, SND_DONE, "work complete");
	} else if (job == JOB_TRAIN) {
		int x, y;
		unit_t *n = find_exit(u, u->x + 1, u->y + 8, &x, &y) ? spawn_unit(u->job_type, u->owner, x, y) : nullptr;
		if (!n) { u->job = JOB_TRAIN; u->progress--; return; }
		G.trained[u->owner]++;
		reveal(u->owner, x, y, 1, 1, 5);
		notify(u->owner, SND_READY, "training complete");
	} else {
		G.upgrade[u->owner][u->job_type]++;
		notify(u->owner, SND_DONE, "work complete");
	}
}

// choose the tile for a tree by its neighbours, returns 0 when there is no tile for this shape
static int tree_tile(const int x, const int y) {
	// index: 1 = north, 2 = east, 4 = south, 8 = west is a tree
	static const uint8_t edges[16] = { 0, 92, 0, 71, 90, 91, 73, 72, 0, 79, 0, 93, 76, 78, 75, 94 };
	// index: 1 = north east, 2 = south east, 4 = south west, 8 = north west is open
	static const uint8_t corners[16] = { 94, 77, 80, 80, 81, 82, 89, 89, 74, 88, 83, 88, 81, 88, 89, 82 };
	int side = 0, open = 0;
	for (int k = 0; k < 4; k++) {
		const int sx = x + DIR_X[k * 2], sy = y + DIR_Y[k * 2], cx = x + DIR_X[k * 2 + 1], cy = y + DIR_Y[k * 2 + 1];
		if (!on_map(sx, sy) || is_tree(sx, sy)) side |= 1 << k;
		if (on_map(cx, cy) && !is_tree(cx, cy)) open |= 1 << k;
	}
	int tile = edges[side];
	if (side == 15) tile = corners[open];
	else if (side == 7 && (open & 3)) tile = open & 1 ? 84 : 86;
	else if (side == 13 && (open & 12)) tile = open & 8 ? 85 : 87;
	return tile ? tile + is_swamp() : 0;
}

// cut down a tree
static void fell_tree(const int x, const int y) {
	const int c = cell_at(x, y);
	G.flag[c] &= ~FLAG_TREE;
	G.tile[c] = G.ground[c] = 95 + is_swamp();

	// the trees around it have a new edge now, trees without a matching tile are falling too
	for (int d = 0; d < 8; d++) {
		const int nx = x + DIR_X[d], ny = y + DIR_Y[d];
		if (!is_tree(nx, ny)) continue;
		const int tile = tree_tile(nx, ny);
		if (tile) G.tile[cell_at(nx, ny)] = G.ground[cell_at(nx, ny)] = (uint16_t)tile;
		else fell_tree(nx, ny);
	}
}

// turn a unit towards an area
static void face_area(unit_t *u, const int x, const int y, const int w, const int h) {
	u->dir = (uint8_t)direction(x * 2 + w - u->x * 2 - 1, y * 2 + h - u->y * 2 - 1);
}

// walk next to another unit or a building, returns like unit_walk()
static int walk_to_unit(unit_t *u, const unit_t *t) {
	return unit_walk(u, t->x, t->y, UNITS[t->type].w, UNITS[t->type].h, 1);
}

// harvest gold or lumber
static void update_harvest(unit_t *u) {
	const bool gold = u->arg == CARRY_GOLD;
	unit_t *inside = u->hidden ? unit_of(u->home) : nullptr;
	if (inside && (inside->type & ~1) == T_HALL) {
		// everything is delivered, leave the town hall on the side of the mine or the trees
		if (--u->timer > 0) return;
		const unit_t *mine = gold ? unit_of(u->target) : nullptr;
		if (gold && !mine) mine = find_unit(inside, NEUTRAL, T_MINE, 24);
		if (!unhide(u, inside, mine ? mine->x + 1 : u->tx, mine ? mine->y + 1 : u->ty)) { u->timer = 10; return; }
		u->timer = 0; u->home = 0;
		return;
	}
	if (u->carry) {
		// bring everything back
		unit_t *hall = find_unit(u, u->owner, T_HALL, MAP_SIZE * 2);
		if (!hall) { deny(u->owner, "Town hall destroyed...cannot return"); unit_stop(u); return; }
		const int r = walk_to_unit(u, hall);
		if (r < 0 && ++u->cooldown > 20) { u->cooldown = 0; unit_stop(u); }
		if (r <= 0) return;
		u->path_len = 0; u->cooldown = 0;
		if (u->carry == CARRY_GOLD) { G.gold[u->owner] += 100; G.mined[u->owner] += 100; }
		else { G.wood[u->owner] += 100; G.chopped[u->owner] += 100; }
		u->carry = CARRY_NONE;
		occupy(u, false);
		u->hidden = 1; u->timer = DELIVER_TICKS; u->home = handle_of(hall);
		return;
	}
	if (gold) {
		unit_t *mine = unit_of(u->target);
		if (!mine || mine->gold <= 0) {
			mine = find_unit(u, NEUTRAL, T_MINE, 24);
			if (!mine) { unit_stop(u); return; }
			u->target = handle_of(mine);
		}
		if (u->hidden) {
			if (--u->timer > 0) return;
			if (!unhide(u, mine, u->tx, u->ty)) { u->timer = 10; return; }
			const unit_t *hall = find_unit(u, u->owner, T_HALL, MAP_SIZE * 2);
			if (hall) { occupy(u, false); u->hidden = 1; if (!unhide(u, mine, hall->x + 1, hall->y + 1)) unhide(u, mine, u->tx, u->ty); }
			mine->gold -= 100; u->carry = CARRY_GOLD; u->home = 0;
			if (mine->gold <= 0) kill_unit(mine, NEUTRAL);
			return;
		}
		const int r = walk_to_unit(u, mine);
		if (r < 0 && ++u->cooldown > 20) { u->cooldown = 0; unit_stop(u); }
		if (r <= 0) return;
		occupy(u, false);
		u->hidden = 1; u->timer = 75; u->home = handle_of(mine); u->tx = u->x; u->ty = u->y; u->cooldown = 0;
		return;
	}

	// chopping lumber: walk to the wanted tree first, after that use the nearest one
	if (u->moving) return;
	int x = u->tx, y = u->ty;
	if (is_tree(x, y)) {
		const int r = unit_walk(u, x, y, 1, 1, 1);
		if (r < 0) { u->tx = u->x; u->ty = u->y; }
		if (r <= 0) return;
	} else {
		const int r = unit_walk(u, 0, 0, 0, 0, 0);
		if (r < 0) unit_stop(u);
		if (r <= 0) return;
		if (near_tree(u->x, u->y, &x, &y)) { u->tx = (uint8_t)x; u->ty = (uint8_t)y; }
	}
	u->dir = (uint8_t)direction(x - u->x, y - u->y);
	u->anim++;
	if (++u->timer % 24 == 0) sound_at(u->x, u->y, SND_CHOP + rnd(4));
	if (u->timer < TICK_RATE * 9) return;
	fell_tree(x, y);
	u->carry = CARRY_WOOD; u->timer = 0;
}

// walk to a site and start the construction
static void update_build(unit_t *u) {
	if (u->hidden) return;
	const int type = u->arg;
	const int r = unit_walk(u, u->tx, u->ty, UNITS[type].w, UNITS[type].h, 1);
	if (r < 0) unit_stop(u);
	if (r <= 0) return;
	const char *error = placement_error(u->owner, type, u->tx, u->ty, u);
	if (error) { deny(u->owner, error); unit_stop(u); return; }
	if (!pay(u->owner, UNITS[type].gold, UNITS[type].wood)) { unit_stop(u); return; }
	occupy(u, false);
	unit_t *b = spawn_unit(type, u->owner, u->tx, u->ty);
	if (!b) { occupy(u, true); unit_stop(u); return; }
	b->job = JOB_SITE; b->hp = 1; b->home = handle_of(u); b->total = maxi(UNITS[type].time, 10) * 6;
	u->hidden = 1; u->home = handle_of(b); u->order = ORDER_STOP;
	sound_at(b->x, b->y, SND_BUILD);
}

// repair a building
static void update_repair(unit_t *u) {
	unit_t *t = unit_of(u->target);
	if (!t || !is_building(t) || t->hp >= max_hp(t) || t->job == JOB_SITE) { unit_stop(u); return; }
	const int r = walk_to_unit(u, t);
	if (r < 0) unit_stop(u);
	if (r <= 0) return;
	face_area(u, t->x, t->y, UNITS[t->type].w, UNITS[t->type].h);
	u->anim++;
	if (++u->timer % 10) return;
	if (u->timer % 40 == 0) {
		if (!pay(u->owner, 2, 2)) { unit_stop(u); return; }
		sound_at(u->x, u->y, SND_BUILD);
	}
	t->hp = (int16_t)mini(t->hp + 4, max_hp(t));
}


//==[[ Unit Behaviour ]]================================================================================================

// attack a unit or a wall, returns false when the target is gone or not reachable
static bool update_attack(unit_t *u, unit_t *target, const int tx, const int ty) {
	if (!target && !(on_map(tx, ty) && G.wall[cell_at(tx, ty)])) return false;
	if (target && (target->hidden || target->type == T_MINE)) return false;
	const int x = target ? target->x : tx, y = target ? target->y : ty, w = target ? UNITS[target->type].w : 1, h = target ? UNITS[target->type].h : 1;
	const int r = u->timer > 0 ? 1 : unit_walk(u, x, y, w, h, UNITS[u->type].range);
	if (r < 0) return ++u->arg < 10;
	if (r == 0) return true;
	u->arg = 0;
	face_area(u, x, y, w, h);
	if (u->cooldown > 0) { u->cooldown--; return true; }
	if (++u->timer == 12) strike(u, target, tx, ty);
	if (u->timer >= 20) {
		u->timer = 0;
		u->cooldown = (u->type & ~1) == T_CATAPULT ? 90 : UNITS[u->type].range > 1 ? 24 : 12;
	}
	return true;
}

// look for something to do
static void update_idle(unit_t *u) {
	if (!can_fight(u) || u->owner == NEUTRAL || (G.clock + (uint32_t)(u - G.unit)) % 12) return;
	unit_t *e = find_enemy(u, maxi(UNITS[u->type].range + 1, is_human(u->owner) ? 5 : 6));
	if (!e) return;
	unit_order(u, ORDER_ATTACK, e->x, e->y, e, 0);
}

// update a single unit
static void update_unit(unit_t *u) {
	if (u->dying) {
		if (++u->timer > (u->type < T_MEDIVH ? TICK_RATE * 25 : 5 * 6)) u->used = 0;
		return;
	}
	if (u->shield > 0) u->shield--;
	if (u->invisible > 0) u->invisible--;
	if (u->life > 0 && !--u->life) { kill_unit(u, u->owner); return; }
	if (is_caster(u->type) && u->mana < 255 && G.clock % 20 == 0) u->mana++;
	if (is_building(u)) { update_building(u); return; }
	if (u->moving) { unit_glide(u); if (u->moving) return; }
	switch (u->order) {
		default: update_idle(u); break;
		case ORDER_MOVE: {
			const int r = unit_walk(u, u->tx, u->ty, 1, 1, u->arg);
			// accept being near the goal when it is occupied by someone else
			if (r == 1 || (r < 0 && (area_distance(u->x, u->y, 1, 1, u->tx, u->ty, 1, 1) <= 2 || ++u->cooldown > 6))) { u->cooldown = 0; unit_stop(u); }
			break;
		}
		case ORDER_ATTACK: {
			unit_t *t = unit_of(u->target);
			if (!t || !update_attack(u, t, 0, 0)) unit_stop(u);
			break;
		}
		case ORDER_BREACH: if (!update_attack(u, nullptr, u->tx, u->ty)) unit_stop(u); break;
		case ORDER_ADVANCE: {
			unit_t *t = unit_of(u->target);
			if (t) {
				if (!update_attack(u, t, 0, 0) || (unit_distance(u, t) > 9 && !u->timer)) { u->target = 0; u->timer = 0; u->path_len = 0; }
				break;
			}
			u->timer = 0;
			if ((G.clock + (uint32_t)(u - G.unit)) % 10 == 0 && !u->moving) {
				t = find_enemy(u, maxi(UNITS[u->type].range + 1, 5));
				if (t) { u->target = handle_of(t); u->arg = 0; break; }
			}
			const int r = unit_walk(u, u->tx, u->ty, 1, 1, 1);
			if (r == 1 || (r < 0 && ++u->cooldown > 6)) { u->cooldown = 0; unit_stop(u); }
			break;
		}
		case ORDER_HARVEST: update_harvest(u); break;
		case ORDER_BUILD: update_build(u); break;
		case ORDER_REPAIR: update_repair(u); break;
		case ORDER_CAST: {
			unit_t *t = unit_of(u->target);
			const int x = t ? t->x : u->tx, y = t ? t->y : u->ty, r = unit_walk(u, x, y, 1, 1, 6);
			if (r) { if (r > 0) cast_spell(u, u->arg, x, y); unit_stop(u); }
			break;
		}
	}
}


//==[[ Player Commands ]]===============================================================================================

// find the order a unit gets by a command, returns -1 when the unit isn't able to do this
static int command_order(const unit_t *u, const command_t *c, const unit_t **target, int *arg) {
	const unit_t *t = unit_of(c->target);
	*target = nullptr; *arg = 0;
	if (is_building(u) || u->hidden) return -1;
	switch (c->action) {
		case ACT_MOVE: return ORDER_MOVE;
		case ACT_STOP: return ORDER_STOP;
		case ACT_ATTACK:
			if (!can_fight(u)) return -1;
			if (t && t != u && t->type != T_MINE) { *target = t; return ORDER_ATTACK; }
			return G.wall[cell_at(c->x, c->y)] ? ORDER_BREACH : ORDER_ADVANCE;
		case ACT_HARVEST:
			if (!is_worker(u)) return -1;
			if (t && t->type == T_MINE) { *target = t; *arg = CARRY_GOLD; return ORDER_HARVEST; }
			*arg = CARRY_WOOD;
			return is_tree(c->x, c->y) ? ORDER_HARVEST : -1;
		case ACT_RETURN: *arg = u->carry; return u->carry ? ORDER_HARVEST : -1;
		case ACT_REPAIR:
			if (!is_worker(u) || !t || !is_building(t) || t->type == T_MINE || t->owner != u->owner) return -1;
			*target = t;
			return ORDER_REPAIR;
		case ACT_BUILD: *arg = c->arg; return constructs(u, c->arg) ? ORDER_BUILD : -1;
		case ACT_SPELL:
			if (!knows_spell(u, c->arg)) return -1;
			if (c->arg != 0 && c->arg != 2) *target = t;
			*arg = c->arg;
			return ORDER_CAST;
		default: return -1;
	}
}

// execute a command, it may come from another computer or from the past: so nothing is taken for granted
static void run_command(const command_t *c) {
	if (!is_human(c->player) || !on_map(c->x, c->y)) return;
	if (c->action == ACT_ROAD || c->action == ACT_WALL) {
		if (!is_dungeon() && (G.allowed & (1u << (c->action == ACT_ROAD ? 21 : 22)))) build_tile(c->player, c->action == ACT_WALL, c->x, c->y);
		return;
	}
	for (int i = 0; i < SELECT_MAX; i++) {
		unit_t *u = unit_of(c->unit[i]);
		if (!u || u->owner != c->player) continue;
		if (is_building(u)) {
			if (c->action == ACT_TRAIN && trains(u, c->arg) && type_allowed(u->owner, c->arg)) start_job(u, JOB_TRAIN, c->arg);
			if (c->action == ACT_RESEARCH && researches(u, c->arg)) start_job(u, JOB_RESEARCH, c->arg);
			if (c->action == ACT_CANCEL) cancel_job(u);
			continue;
		}
		const unit_t *target; int arg;
		const int order = command_order(u, c, &target, &arg);
		if (order < 0) continue;
		if (order == ORDER_STOP) unit_stop(u);
		else if (c->action == ACT_RETURN) unit_order(u, order, u->x, u->y, nullptr, arg);
		else unit_order(u, order, c->x, c->y, target, arg);
		if (order == ORDER_BUILD) break; // a single worker is enough
	}
}

// add a command for the selected units to the queue
static void send_command(const int action, const int arg, const int x, const int y, const unit_t *target) {
	if (state.command.count >= COMMANDS_MAX) return;
	command_t *c = &state.command.queue[state.command.count++];
	*c = (command_t){ .player = (uint8_t)ME, .action = (uint8_t)action, .arg = (uint8_t)arg, .x = (uint8_t)x, .y = (uint8_t)y, .target = target ? handle_of(target) : 0 };
	memcpy(c->unit, state.ui.select, sizeof(c->unit));
}


//==[[ Network Connection ]]============================================================================================

// check if the game is shared with another computer
static bool is_online(void) { return state.net.status == LINK_PLAY; }

// checksum
static uint32_t hash_data(const void *data, const size_t size) {
	uint32_t h = 2166136261u;
	for (size_t i = 0; i < size; i++) h = (h ^ ((const uint8_t *)data)[i]) * 16777619u;
	return h;
}

// append a little endian value to a message
static void put(uint8_t **p, const uint32_t value, const int bytes) {
	for (int i = 0; i < bytes; i++) *(*p)++ = (uint8_t)(value >> (i * 8));
}

// send a message: type, size and content
static void net_send(const int type, const uint8_t *data, const size_t size) {
	uint8_t buffer[NET_PACKET + 3], *p = buffer;
	put(&p, (uint32_t)type, 1); put(&p, (uint32_t)size, 2);
	if (size) memcpy(p, data, size);
	if (state.net.socket && !NET_WriteToStreamSocket(state.net.socket, buffer, (int)size + 3)) state.net.lost = true;
}

// close the connection
static void net_close(void) {
	if (state.net.socket) NET_DestroyStreamSocket(state.net.socket);
	if (state.net.server) NET_DestroyServer(state.net.server);
	if (state.net.address) NET_UnrefAddress(state.net.address);
	state.net.socket = nullptr; state.net.server = nullptr; state.net.address = nullptr;
	state.net.status = LINK_OFF;
}

// say good bye to the other player and wait for a short moment until it was received, closing the connection at once could discard it
static void net_receive(void);
static void net_leave(void) {
	if (is_online() && !state.net.left) {
		const uint64_t start = SDL_GetTicks();
		state.net.status = LINK_LEAVE;
		net_send(MSG_BYE, nullptr, 0);
		while (state.net.socket && !state.net.left && !state.net.lost && SDL_GetTicks() - start < 500) {
			net_receive();
			if (!state.net.left) SDL_Delay(1);
		}
	}
	net_close();
}

// send the commands of this turn
static void net_send_turn(const int number) {
	turn_t *t = &state.net.turn[ME][(number + TURN_DELAY) % TURNS_MAX];
	t->count = state.command.count;
	memcpy(t->command, state.command.queue, sizeof(t->command));
	state.command.count = 0;
	// the camera is the only part of the game that is different
	const size_t shared = offsetof(struct game_t, rng);
	t->hash = state.net.hash[number % TURNS_MAX] = hash_data((const uint8_t *)&G + shared, sizeof(G) - shared);

	uint8_t data[NET_PACKET], *p = data;
	static_assert(9 + COMMANDS_MAX * (8 + SELECT_MAX * 4) <= NET_PACKET);
	put(&p, (uint32_t)(number + TURN_DELAY), 4); put(&p, t->hash, 4); put(&p, (uint32_t)t->count, 1);
	for (int i = 0; i < t->count; i++) {
		const command_t *c = &t->command[i];
		put(&p, c->action, 1); put(&p, c->arg, 1); put(&p, c->x, 1); put(&p, c->y, 1); put(&p, c->target, 4);
		for (int k = 0; k < SELECT_MAX; k++) put(&p, c->unit[k], 4);
	}
	net_send(MSG_TURN, data, (size_t)(p - data));
}

// read the commands of the other player, returns false when the message is wrong
static bool net_read_turn(const blob_t b) {
	const int number = (int)rd32(b, 0), count = (int)rd8(b, 8);
	if (number != state.net.received || number >= (int)G.clock / TURN_TICKS + TURNS_MAX) return false;
	if (count > COMMANDS_MAX || b.size != 9 + (size_t)count * (8 + SELECT_MAX * 4)) return false;
	turn_t *t = &state.net.turn[!ME][number % TURNS_MAX];
	t->hash = rd32(b, 4); t->count = count;
	size_t p = 9;
	for (int i = 0; i < count; i++) {
		command_t *c = &t->command[i];
		*c = (command_t){ .player = !ME, .action = (uint8_t)rd8(b, p), .arg = (uint8_t)rd8(b, p + 1), .x = (uint8_t)rd8(b, p + 2), .y = (uint8_t)rd8(b, p + 3), .target = rd32(b, p + 4) };
		p += 8;
		for (int k = 0; k < SELECT_MAX; k++, p += 4) c->unit[k] = rd32(b, p);
	}
	state.net.received++;
	return true;
}


//==[[ Computer Player ]]===============================================================================================

// find a place for a new building around the town hall
static bool ai_find_place(const int owner, const unit_t *hall, const int type, int *px, int *py) {
	for (int r = 3; r < 16; r++) for (int i = 0; i < 24; i++) {
		const int x = hall->x + rnd(r * 2 + 1) - r, y = hall->y + rnd(r * 2 + 1) - r;
		if (placement_error(owner, type, x, y, nullptr)) continue;
		// leave some space for walking around
		bool ok = true;
		for (int cy = y - 1; cy <= y + UNITS[type].h && ok; cy++) for (int cx = x - 1; cx <= x + UNITS[type].w; cx++) {
			if (!on_map(cx, cy)) continue;
			const unit_t *o = unit_on(cell_at(cx, cy));
			if (terrain_blocked(cell_at(cx, cy)) || (o && is_building(o))) { ok = false; break; }
		}
		if (ok) { *px = x; *py = y; return true; }
	}
	return false;
}

// send a worker to build something
static bool ai_build(const int owner, const unit_t *hall, unit_t *worker, const int kind) {
	const int type = kind + G.race[owner];
	int x, y;
	if (!worker || !type_allowed(owner, type) || G.gold[owner] < UNITS[type].gold || G.wood[owner] < UNITS[type].wood) return false;
	if (!ai_find_place(owner, hall, type, &x, &y)) return false;
	unit_order(worker, ORDER_BUILD, x, y, nullptr, type);
	return true;
}

// find the best goal for an attack, buildings are preferred
static const unit_t *ai_find_goal(const int owner, const unit_t *from) {
	const unit_t *goal = nullptr; int distance = 1 << 30;
	for (int i = 0; i < UNITS_MAX; i++) {
		const unit_t *u = &G.unit[i];
		if (!is_alive(u) || u->hidden || u->invisible > 0 || !are_enemies(owner, u->owner)) continue;
		const int d = unit_distance(from, u) + (is_building(u) ? 0 : 20);
		if (d < distance) { distance = d; goal = u; }
	}
	return goal;
}

// find an enemy who is close to one of the own buildings or workers
static const unit_t *ai_find_threat(const int owner) {
	for (int i = 0; i < UNITS_MAX; i++) {
		const unit_t *e = &G.unit[i];
		if (!is_alive(e) || e->hidden || e->invisible > 0 || is_building(e) || !can_fight(e) || !are_enemies(owner, e->owner)) continue;
		for (int k = 0; k < UNITS_MAX; k++) {
			const unit_t *u = &G.unit[k];
			if (is_alive(u) && !u->hidden && u->owner == owner && (is_building(u) || is_worker(u)) && unit_distance(e, u) <= 6) return e;
		}
	}
	return nullptr;
}

// find a free place in front of the base where new soldiers are waiting for the next attack
static bool ai_find_rally(const unit_t *base, const unit_t *goal, int *px, int *py) {
	const int dx = goal->x - base->x, dy = goal->y - base->y, len = maxi(maxi(abs(dx), abs(dy)), 1);
	for (int step = mini(8, len / 2); step > 3; step--) {
		const int x = base->x + dx * step / len, y = base->y + dy * step / len;
		if (!on_map(x, y) || terrain_blocked(cell_at(x, y))) continue;
		const unit_t *o = unit_on(cell_at(x, y));
		if (o && is_building(o)) continue;
		*px = x; *py = y;
		return true;
	}
	return false;
}

// control all waiting soldiers: defend the base, gather new troops and attack in growing waves
static void ai_command(const int owner, const unit_t *base, unit_t **army, int count) {
	if (!count) return;
	const unit_t *threat = ai_find_threat(owner);
	if (threat) {
		int sent = 0;
		for (int i = 0; i < count && sent < AI_DEFENDERS; i++) {
			if (unit_distance(army[i], threat) > 24) continue;
			unit_order(army[i], ORDER_ADVANCE, threat->x, threat->y, nullptr, 0);
			army[i--] = army[--count]; sent++;
		}
	}

	// soldiers who are already at the enemy base go on with the next goal
	if (G.clock / TICK_RATE % 5 == 0) for (int i = 0; i < count; i++) {
		const unit_t *goal = ai_find_goal(owner, army[i]);
		if (!goal || !is_building(goal) || unit_distance(army[i], goal) > 12) continue;
		unit_order(army[i], ORDER_ADVANCE, goal->x, goal->y, nullptr, 0);
		army[i--] = army[--count];
	}
	if (!count) return;

	const unit_t *from = base ? base : army[0], *goal = ai_find_goal(owner, from);
	if (!goal) return;
	int x = from->x, y = from->y;
	if (base && ai_find_rally(base, goal, &x, &y)) for (int i = 0; i < count; i++) {
		if (area_distance(army[i]->x, army[i]->y, 1, 1, x, y, 1, 1) <= 4) continue;
		const unit_t *barracks = find_unit(army[i], owner, T_BARRACKS, 2);
		if (barracks) unit_order(army[i], ORDER_ADVANCE, x, y, nullptr, 0);
	}

	// a camp without buildings can't replace its soldiers and keeps half of them at home
	const int size = base ? G.ai[owner].wave : mini(G.ai[owner].wave, count / 2);
	if (G.clock < (uint32_t)G.ai[owner].next_wave || !size || count < size) return;
	for (int n = 0; n < size; n++) {
		int best = n;
		for (int i = n + 1; i < count; i++) if (area_distance(army[i]->x, army[i]->y, 1, 1, x, y, 1, 1) < area_distance(army[best]->x, army[best]->y, 1, 1, x, y, 1, 1)) best = i;
		unit_t *u = army[best]; army[best] = army[n]; army[n] = u;
		unit_order(u, ORDER_ADVANCE, goal->x, goal->y, nullptr, 0);
	}
	G.ai[owner].wave = mini(G.ai[owner].wave + 1, AI_WAVE_MAX);
	G.ai[owner].next_wave = (int)G.clock + AI_WAVE_TICKS * (base ? 1 : 2);
}

// make decisions for a computer player
static void update_ai(const int owner) {
	const int race = G.race[owner];
	unit_t *hall = nullptr, *barracks = nullptr, *worker = nullptr, *army[64];
	int workers = 0, soldiers = 0, on_wood = 0, building = 0;
	for (int i = 0; i < UNITS_MAX; i++) {
		unit_t *u = &G.unit[i];
		if (!is_alive(u) || u->owner != owner) continue;
		if ((u->type & ~1) == T_HALL && u->job != JOB_SITE) hall = u;
		if ((u->type & ~1) == T_BARRACKS && u->job != JOB_SITE) barracks = u;
		if (u->job == JOB_SITE || u->order == ORDER_BUILD) building++;
		if (is_worker(u)) {
			workers++;
			if (u->order == ORDER_HARVEST && u->arg == CARRY_WOOD) on_wood++;
			if (!u->hidden && !u->carry && u->order != ORDER_BUILD && u->order != ORDER_REPAIR) worker = u;
		} else if (can_fight(u) && soldiers < 64 && u->order == ORDER_STOP) army[soldiers++] = u;
	}
	if (is_dungeon()) return; // only guards
	ai_command(owner, hall ? hall : barracks, army, soldiers);
	if (!hall && !barracks) return;

	// workers: two of three are mining gold, more of them when there is enough lumber
	const bool rich = G.wood[owner] > 2500;
	if (rich && on_wood > 1 && worker && worker->order == ORDER_HARVEST && worker->arg == CARRY_WOOD) {
		const unit_t *mine = find_unit(worker, NEUTRAL, T_MINE, 40);
		if (mine) { unit_order(worker, ORDER_HARVEST, 0, 0, mine, CARRY_GOLD); on_wood--; }
	}
	for (int i = 0; i < UNITS_MAX; i++) {
		unit_t *u = &G.unit[i];
		if (!is_alive(u) || u->owner != owner || !is_worker(u) || u->hidden || u->order != ORDER_STOP) continue;
		const unit_t *mine = find_unit(u, NEUTRAL, T_MINE, 40);
		if (mine && (rich ? on_wood > 0 : on_wood * 2 >= workers - on_wood)) unit_order(u, ORDER_HARVEST, 0, 0, mine, CARRY_GOLD);
		else { unit_order(u, ORDER_HARVEST, u->x, u->y, nullptr, CARRY_WOOD); on_wood++; } // the own position is never a tree, so the nearest one is used
	}

	// construct buildings, one at a time
	const int supply = food_supply(owner), usage = food_usage(owner);
	bool saving = false;
	if (hall && !building) {
		static const uint8_t plan[] = { T_BARRACKS, T_MILL, T_SMITH, T_STABLE, T_CHURCH, T_TOWER };
		if (usage + 2 >= supply && supply < 60) { ai_build(owner, hall, worker, T_FARM); saving = true; }
		else for (size_t i = 0; i < SDL_arraysize(plan); i++) {
			if (count_units(owner, plan[i], true) || !type_allowed(owner, plan[i] + race)) continue;
			ai_build(owner, hall, worker, plan[i]); saving = true;
			break;
		}
	}

	// train units and research upgrades
	const int max_workers = 8;
	if (hall && !hall->job && workers < max_workers && usage < supply && G.gold[owner] >= UNITS[T_PEASANT].gold) start_job(hall, JOB_TRAIN, T_PEASANT + race);
	for (int i = 0; i < UNITS_MAX; i++) {
		unit_t *u = &G.unit[i];
		if (!is_alive(u) || u->owner != owner || !is_building(u) || u->job) continue;
		const int kind = u->type & ~1;
		int type = -1;
		if (kind == T_BARRACKS) { static const uint8_t troops[] = { T_FOOTMAN, T_ARCHER, T_KNIGHT, T_FOOTMAN, T_ARCHER, T_CATAPULT }; type = troops[rnd(6)] + race; }
		if (type >= 0 && (!saving || G.gold[owner] > 1500) && usage < supply && type_allowed(owner, type) && G.gold[owner] >= UNITS[type].gold && G.wood[owner] >= UNITS[type].wood) start_job(u, JOB_TRAIN, type);
		if (G.gold[owner] > 3000) {
			const int up = kind == T_SMITH ? (rnd(2) ? UP_SWORD : UP_SHIELD) : kind == T_MILL ? UP_ARROW : kind == T_STABLE ? UP_HORSE : -1;
			if (up >= 0 && upgrade_allowed(owner, up)) start_job(u, JOB_RESEARCH, up);
		}
	}
}


//==[[ Scenario Routines ]]=============================================================================================

// place all units, roads and walls of a scenario block
static void load_block(const blob_t b, size_t p, const int owner, const int race) {
	while (p + 4 <= b.size && rd16(b, p) != 0xffff) {
		const int x = rd8(b, p) / 2, y = rd8(b, p + 1) / 2; int type = rd8(b, p + 2);
		const int player = owner >= 0 ? owner : (int)rd8(b, p + 3);
		p += 4;
		int gold = 0;
		if (rd8(b, p) == 0xfe) { gold = rd8(b, p + 1) * 250; p += 2; }
		// custom maps contain human units only
		if (owner >= 0 && race && (type < T_MEDIVH || (type >= T_FARM && type < T_CASTLE))) type |= 1;
		unit_t *u = spawn_unit(type, player, x, y);
		if (u && gold) u->gold = gold;
	}
	for (int walls = 0; walls < 2; walls++) {
		p += 2;
		for (; p + 5 <= b.size && rd16(b, p) != 0xffff; p += 5) {
			const int x1 = rd8(b, p) / 2, y1 = rd8(b, p + 1) / 2, x2 = rd8(b, p + 2) / 2, y2 = rd8(b, p + 3) / 2;
			for (int y = mini(y1, y2); y <= maxi(y1, y2); y++) for (int x = mini(x1, x2); x <= maxi(x1, x2); x++) {
				if (walls) place_wall(x, y); else place_road(x, y);
			}
		}
	}
}

// load a scenario from the archive
static void load_setup(const setup_t *setup) {
	const int id = setup->scenario, race = setup->race[0];
	const blob_t b = res(id);
	const bool custom = id >= RES_CUSTOM;
	G = (struct game_t){ .version = SAVE_VERSION, .scenario = id, .rng = setup->seed, .humans = setup->humans };
	state.command.count = 0;
	G.allowed = rd32(b, 0);
	for (int i = 0; i < UP_COUNT; i++) for (int p = 0; p < PLAYERS; p++) G.upgrade[p][i] = (uint8_t)mini(rd8(b, 4 + i * PLAYERS + p), 2);
	for (int p = 0; p < PLAYERS; p++) { G.wood[p] = rd32(b, 0x5c + p * 4); G.gold[p] = rd32(b, 0x70 + p * 4); }
	G.goals = rd16(b, 0x8e);
	G.next = rd16(b, 0xca) == 0xffff ? -1 : (int)rd16(b, 0xca) - 2;
	G.race[0] = custom ? race : (int)rd8(b, 0x84) & 1;
	for (int p = 1; p < NEUTRAL; p++) G.race[p] = custom ? setup->race[1] : (int)rd8(b, 0x86) & 1;
	G.cam_x = rd16(b, 0xcc) * TILE / 2; G.cam_y = rd16(b, 0xce) * TILE / 2;

	// map
	const blob_t tiles = res(rd16(b, 0xd0) - 2), flags = res(rd16(b, 0xd2) - 2);
	G.tileset = rd16(b, 0xd4) - 2;
	load_tiles(G.tileset);
	set_game_palette(G.tileset);
	for (int i = 0; i < MAP_CELLS; i++) {
		G.tile[i] = G.ground[i] = (uint16_t)rd16(tiles, i * 2);
		G.flag[i] = (uint16_t)rd16(flags, i * 2);
		if ((G.flag[i] & 0xf0) == 0 && (G.flag[i] & FLAG_WALL)) G.wall[i] = 120;
	}

	// the building goal is only written down in the mission text
	const size_t text = rd16(b, 0x94);
	if (G.goals & GOAL_BUILD) for (size_t i = text, n = 0; i < b.size && b.data[i]; i++) {
		if (b.data[i] < '0' || b.data[i] > '9') continue;
		const int v = atoi((const char *)b.data + i);
		if (n++ == 0) G.need_farms = v; else G.need_barracks = v;
		while (i + 1 < b.size && b.data[i + 1] >= '0' && b.data[i + 1] <= '9') i++;
	}

	// units: skip a string and the data of the original computer player
	size_t p = 0xdd;
	while (p < b.size && b.data[p]) p++;
	for (p++; p + 4 <= b.size && rd32(b, p) != 0xffffffff; p += 2) {}
	p += 4;
	uint32_t list[2][32]; int count[2] = {};
	for (int k = 0; k < 2; k++, p += 2) for (; p + 2 <= b.size && rd16(b, p) != 0xffff; p += 2) if (count[k] < 32) list[k][count[k]++] = rd16(b, p);
	if (!custom) {
		for (int i = 0; i < count[0]; i++) load_block(b, list[0][i], -1, 0);
	} else {
		// common objects first, then one of the random variants with the start positions of both players
		for (int i = 0; i < count[0]; i++) for (size_t q = list[0][i]; q + 2 <= b.size && rd16(b, q) != 0xffff; q += 2) load_block(b, rd16(b, q), -1, 0);
		if (G.humans > 1) {
			// the first block of a variant is a small base, there are two different places for it on every map except of the dungeons
			const int first = count[1] ? rnd(count[1]) : 0; int second = 0;
			while (second < count[1] && rd16(b, rd16(b, list[1][first])) == rd16(b, rd16(b, list[1][second]))) second++;
			if (second >= count[1]) fail("Scenario %d has no place for a second player", id);
			load_block(b, rd16(b, list[1][first]), 0, G.race[0]);
			load_block(b, rd16(b, list[1][second]), 1, G.race[1]);
		} else if (count[1]) {
			size_t q = list[1][rnd(count[1])];
			for (int player = 0; player < 2 && q + 2 <= b.size && rd16(b, q) != 0xffff; player++, q += 2) load_block(b, rd16(b, q), player, G.race[player]);
		}
	}
	if (custom) {
		// default army: two workers, dungeons are starting with a group of soldiers instead
		static const uint8_t workers[] = { T_PEASANT, T_PEASANT }, group[] = { T_FOOTMAN, T_FOOTMAN, T_FOOTMAN, T_FOOTMAN, T_ARCHER, T_ARCHER, T_CLERIC };
		for (int o = 0; o < (is_dungeon() ? 1 : 2); o++) {
			const unit_t *start = nullptr;
			for (int i = 0; i < UNITS_MAX && !start; i++) if (G.unit[i].used && G.unit[i].owner == o) start = &G.unit[i];
			if (!start || (o && count_units(o, T_PEASANT, false) > 1)) continue;
			for (size_t i = 0; i < (is_dungeon() ? sizeof(group) : sizeof(workers)); i++) {
				int x, y;
				if (find_exit(start, start->x + 1, start->y + 4, &x, &y)) spawn_unit((is_dungeon() ? group : workers)[i] + G.race[o], o, x, y);
			}
		}
	}
	for (int o = 1; o < NEUTRAL; o++) {
		// camps without barracks are attacking later and with less soldiers
		const bool base = count_units(o, T_BARRACKS, false);
		G.ai[o].wave = base ? 3 : 2; G.ai[o].next_wave = base ? AI_FIRST_WAVE : AI_FIRST_WAVE * 3 / 2;
	}

	// explore the start position
	const unit_t *home = nullptr;
	for (int i = 0; i < UNITS_MAX; i++) {
		const unit_t *u = &G.unit[i];
		if (!u->used) continue;
		reveal(u->owner, u->x, u->y, UNITS[u->type].w, UNITS[u->type].h, 5);
		if (u->owner == ME && (!home || (u->type & ~1) == T_HALL)) home = u;
	}
	if (custom && home) { G.cam_x = home->x * TILE - VIEW_W / 2; G.cam_y = home->y * TILE - VIEW_H / 2; }
	move_camera(G.cam_x - (view_w() - VIEW_W) / 2, G.cam_y - (view_h() - VIEW_H) / 2);
	memset(state.ui.select, 0, sizeof(state.ui.select));
	state.ui.page = state.ui.action = 0; state.ui.menu = state.ui.typing = false; state.ui.saves = SAVES_CLOSED; memset(&state.fog, 0, sizeof(state.fog)); state.ui.status[0] = 0; state.ui.help_time = 0;
	state.ui.gold = G.gold[ME]; state.ui.wood = G.wood[ME];
	stop_sounds();
	play_music(rd16(b, 0xc8));
}

// start alone, the computer is using the other race on custom maps
static void load_scenario(const int id, const int race) {
	net_leave();
	ME = 0;
	load_setup(&(setup_t){ .scenario = id, .humans = 1, .race = { race, !race }, .seed = state.test.scenario ? 1234 : (uint32_t)SDL_GetPerformanceCounter() });
}

// leave the mission and show the result
static void finish_mission(const bool won) {
	state.ui.won = won; state.ui.screen = SCREEN_RESULT; state.ui.typing = state.ui.menu = state.ui.options = state.ui.dragging = false;
	state.ui.saves = SAVES_CLOSED;
	stop_sounds(); play_music(-1);
	set_palette(RES_RESULT_PAL + G.race[ME]);
}

// check for victory or defeat of the player in front of this computer, returns 1 or -1
static int check_goals(void) {
	int own = 0, enemies = 0, towers = 0, waiting = 0, heroes = 0;
	for (int i = 0; i < UNITS_MAX; i++) {
		const unit_t *u = &G.unit[i];
		if (!is_alive(u)) continue;
		if (u->owner == ME) own++;
		else if (u->owner != NEUTRAL) {
			if ((G.goals & GOAL_SPARE) && (u->type & ~1) == T_TOWER) towers++; else enemies++;
		}
		if (u->type >= T_MEDIVH && u->type <= T_GARONA && u->type != T_GRISELDA) { heroes++; if (u->owner == NEUTRAL) waiting++; }
	}
	if (!own) return -1;
	if ((G.goals & GOAL_RESCUE) && !heroes) return -1;
	if ((G.goals & GOAL_SPARE) && !towers) return -1;
	if ((G.goals & GOAL_BUILD) && (count_units(ME, T_FARM, false) < G.need_farms || count_units(ME, T_BARRACKS, false) < G.need_barracks)) return 0;
	if ((G.goals & GOAL_RESCUE) && waiting) return 0;
	if ((G.goals & GOAL_DESTROY) || !(G.goals & (GOAL_BUILD | GOAL_RESCUE))) return enemies ? 0 : 1;
	return 1;
}

// neutral units are joining a player when someone reaches them
static void rescue_units(void) {
	for (int i = 0; i < UNITS_MAX; i++) {
		unit_t *u = &G.unit[i];
		if (!is_alive(u) || u->owner != NEUTRAL || u->type == T_MINE) continue;
		for (int k = 0; k < UNITS_MAX; k++) {
			const unit_t *o = &G.unit[k];
			if (!is_alive(o) || o->hidden || !is_human(o->owner) || is_building(o) || unit_distance(u, o) > 1) continue;
			u->owner = o->owner;
			reveal(u->owner, u->x, u->y, UNITS[u->type].w, UNITS[u->type].h, 5);
			sound_at(u->x, u->y, SND_READY);
			break;
		}
	}
}

// let a displayed number run to its real value, big differences are faster
static void count_to(int *shown, const int value) {
	const int d = value - *shown;
	*shown += d > 0 ? (d + 11) / 12 : (d - 11) / 12;
}

// advance the game by a single tick
static void update_game(void) {
	if (!is_online()) {
		for (int i = 0; i < state.command.count; i++) run_command(&state.command.queue[i]);
		state.command.count = 0;
	}
	G.clock++;
	count_to(&state.ui.gold, G.gold[ME]); count_to(&state.ui.wood, G.wood[ME]);
	for (int i = 0; i < UNITS_MAX; i++) if (G.unit[i].used) update_unit(&G.unit[i]);
	update_shots();
	for (int o = state.test.autoplay ? 0 : G.humans; o < NEUTRAL; o++) if (G.clock % 30 == (uint32_t)o * 7) update_ai(o);
	if (G.clock % 15 == 0) rescue_units();
	if (state.ui.status_time > 0 && !--state.ui.status_time) state.ui.status[0] = 0;
	if (G.clock % 30 == 1) {
		const int result = check_goals();
		if (result) finish_mission(result > 0);
	}
}

//==[[ Cutscene Routines ]]=============================================================================================

// open the next cutscene of the queue and skip missing files, returns false at the end
static bool flic_next(void) {
	SDL_free((void *)state.flic.file.data);
	state.flic.file = (blob_t){};
	while (state.flic.index < state.flic.count) {
		const blob_t f = load_file(state.flic.queue[state.flic.index++]);
		if (rd16(f, 4) != 0xaf12) { SDL_free((void *)f.data); continue; }
		state.flic.file = f;
		state.flic.frames = rd16(f, 6); state.flic.frame = 0;
		state.flic.w = mini(rd16(f, 8), VIDEO_WIDTH); state.flic.h = mini(rd16(f, 10), VIDEO_HEIGHT);
		state.flic.x = (VIDEO_WIDTH - state.flic.w) / 2; state.flic.y = (VIDEO_HEIGHT - state.flic.h) / 2;
		state.flic.delay = clampi(rd32(f, 16), 10, 1000);
		state.flic.wait = 0; state.flic.pos = 128;
		memset(state.flic.pixels, 0, sizeof(state.flic.pixels));
		return true;
	}
	return false;
}

// decode a single frame of the cutscene
static void flic_decode(void) {
	const blob_t f = state.flic.file;
	const int w = state.flic.w, h = state.flic.h;
	uint8_t *out = state.flic.pixels;
	const size_t start = state.flic.pos, end = start + maxi(rd32(f, start), 6);
	state.flic.pos = end;
	if (rd16(f, start + 4) != 0xf1fa) return;
	size_t chunk = start + 16;
	for (int n = rd16(f, start + 6); n > 0 && chunk < end && chunk < f.size; n--) {
		const int type = rd16(f, chunk + 4);
		size_t p = chunk + 6;
		chunk += maxi(rd32(f, chunk), 6);
		if (type == 4 || type == 11) { // palette
			int index = 0;
			for (int packets = rd16(f, p), i = (p += 2, 0); i < packets; i++) {
				index += rd8(f, p);
				const int count = rd8(f, p + 1) ? (int)rd8(f, p + 1) : 256;
				p += 2;
				for (int k = 0; k < count; k++, index++) for (int c = 0; c < 3; c++, p++) {
					if (index < 256) state.video.rgb[index][c] = (uint8_t)(type == 4 ? rd8(f, p) : rd8(f, p) * 255 / 63);
				}
			}
		} else if (type == 7) { // word aligned delta
			int y = 0;
			for (int lines = rd16(f, p), i = (p += 2, 0); i < lines && p < chunk;) {
				const uint32_t op = rd16(f, p); p += 2;
				if ((op & 0xc000) == 0xc000) { y += 0x10000 - op; continue; }
				if (op & 0x8000) { if (y < h) out[y * w + w - 1] = (uint8_t)op; continue; }
				int x = 0;
				for (uint32_t k = 0; k < op && p < f.size; k++) {
					x += rd8(f, p);
					const int c = (int8_t)rd8(f, p + 1); p += 2;
					for (int j = 0; j < abs(c) * 2; j++, x++) if (x < w && y < h) out[y * w + x] = (uint8_t)rd8(f, c > 0 ? p + j : p + (j & 1));
					p += c > 0 ? c * 2 : c < 0 ? 2 : 0;
				}
				y++; i++;
			}
		} else if (type == 12) { // byte aligned delta
			const int first = rd16(f, p), lines = rd16(f, p + 2); p += 4;
			for (int y = first; y < first + lines; y++) {
				int x = 0;
				for (int packets = rd8(f, p++); packets > 0; packets--) {
					x += rd8(f, p);
					const int c = (int8_t)rd8(f, p + 1); p += 2;
					for (int j = 0; j < abs(c); j++, x++) if (x < w && y < h) out[y * w + x] = (uint8_t)rd8(f, c > 0 ? p + j : p);
					p += c > 0 ? c : 1;
				}
			}
		} else if (type == 13) { // black
			memset(out, 0, sizeof(state.flic.pixels));
		} else if (type == 15) { // run length encoded
			for (int y = 0; y < h; y++) {
				p++;
				for (int x = 0; x < w && p < f.size;) {
					const int c = (int8_t)rd8(f, p++);
					for (int j = 0; j < abs(c); j++, x++) if (x < w) out[y * w + x] = (uint8_t)rd8(f, c < 0 ? p + j : p);
					p += c < 0 ? -c : 1;
				}
			}
		} else if (type == 16) { // uncompressed
			for (int i = 0; i < w * h; i++) out[i] = (uint8_t)rd8(f, p + i);
		}
	}
}

// add a cutscene to the queue
static void flic_queue(const char *name) {
	if (state.flic.count < (int)SDL_arraysize(state.flic.queue)) SDL_strlcpy(state.flic.queue[state.flic.count++], name, sizeof(state.flic.queue[0]));
}


//==[[ Screen Routines ]]===============================================================================================

// show the title screen
static void open_title(void) {
	net_leave();
	state.ui.screen = SCREEN_TITLE; state.ui.menu = state.ui.typing = false; state.ui.saves = SAVES_CLOSED;
	stop_sounds();
	play_music(0);
	set_palette(RES_TITLE_PAL);
}

// return the number of the mission or -1 for custom games
static int mission_number(void) {
	return G.scenario >= RES_SCENARIO && G.scenario < RES_SCENARIO + 24 ? (G.scenario - RES_SCENARIO) / 2 : -1;
}

// show the mission briefing
static void open_briefing(void) {
	const int mission = mission_number();
	if (mission < 0) { state.ui.screen = SCREEN_GAME; return; }
	state.ui.screen = SCREEN_BRIEFING; state.ui.scroll = 0;
	set_palette(RES_BRIEF_PAL + G.race[ME]);
	play_resource((G.race[ME] ? RES_VOICE_ORC : RES_VOICE_HUMAN) + mission, true);
}

// leave the current cutscene
static void end_flic(void) {
	SDL_free((void *)state.flic.file.data);
	state.flic.file = (blob_t){};
	state.flic.count = state.flic.index = 0;
	if (state.flic.after == SCREEN_BRIEFING) open_briefing(); else open_title();
}

// play all cutscenes of the queue and continue with another screen
static void start_flics(const int after) {
	state.ui.screen = SCREEN_FLIC; state.flic.after = after; state.flic.index = 0;
	if (!flic_next()) end_flic();
}

// start a mission or a custom game
static void start_scenario(const int id, const int race) {
	load_scenario(id, race);
	state.flic.count = 0;
	const int mission = mission_number();
	if (mission < 0 || state.test.scenario) { state.ui.screen = SCREEN_GAME; return; }
	flic_queue(strf("%cMAP%02d.WAR", G.race[ME] ? 'O' : 'H', mission + 1));
	start_flics(SCREEN_BRIEFING);
}

// open or close the message line or the input field of a dialog
static void set_typing(const bool typing) {
	state.ui.typing = typing;
	state.ui.message[0] = 0;
	memset(state.input.scroll, 0, sizeof(state.input.scroll));
	if (!state.video.window) return;
	if (typing) SDL_StartTextInput(state.video.window); else SDL_StopTextInput(state.video.window);
}

// show the dialog for a game with another computer
static void open_modem(void) {
	open_title();
	state.ui.screen = SCREEN_MODEM;

	// the other player has to know the address of this computer
	state.net.local[0] = 0;
	int count = 0;
	NET_Address **list = state.net.ready ? NET_GetLocalAddresses(&count) : nullptr;
	for (int i = 0, n = 0; i < count && n < 2; i++) {
		const char *name = NET_GetAddressString(list[i]);
		if (!name || strchr(name, ':') || !strncmp(name, "127.", 4) || !strncmp(name, "169.254.", 8)) continue;
		if (n++) SDL_strlcat(state.net.local, " / ", sizeof(state.net.local));
		SDL_strlcat(state.net.local, name, sizeof(state.net.local));
	}
	NET_FreeLocalAddresses(list);
}

// play the end of the campaign and return to the title screen, custom games don't have one
static void play_finale(const bool campaign) {
	state.flic.count = 0;
	if (campaign) flic_queue(G.race[ME] ? "OFINALE.WAR" : "HFINALE.WAR");
	start_flics(SCREEN_TITLE);
}

// continue after the result screen
static void next_scenario(void) {
	if (G.humans > 1) { state.net.message[0] = 0; open_modem(); return; }
	if (!state.ui.won) { start_scenario(G.scenario, G.race[ME]); return; }
	if (G.next >= RES_SCENARIO) { start_scenario(G.next, 0); return; }
	play_finale(mission_number() >= 0);
}

// draw a button and check if the mouse is above it
static bool draw_button(const int image, const int x, const int y, const char *label) {
	const blob_t b = res(image);
	const int w = rd16(b, 0), h = rd16(b, 2);
	const bool hover = mouse_in(x, y, w, h);
	draw_image(image + (hover && state.input.left), x, y, false); // the second image is a pressed button
	draw_text_center(RES_FONT_BIG, x + w / 2, y + 3, hover ? INK_YELLOW : INK_WHITE, label);
	return hover;
}

// switch the resolution of the map, the center of the view does not move
static void set_hires(const bool hires) {
	if (hires == (bool)state.options.hires) return;
	const int x = G.cam_x + view_w() / 2, y = G.cam_y + view_h() / 2;
	state.options.hires = hires;
	move_camera(x - view_w() / 2, y - view_h() / 2);
}

// return a file of the preferences directory, empty when there is none
static const char *pref_path(const char *name) {
	static char path[1024]; // strf() can't be used here, the name could be inside of its buffer
	char *folder = SDL_GetPrefPath("echoes", "war1");
	path[0] = 0;
	if (folder) SDL_snprintf(path, sizeof(path), "%s%s", folder, name);
	SDL_free(folder);
	return path;
}

// return the file of a save slot
static const char *save_path(const int slot) { return pref_path(strf("save%d.dat", slot + 1)); }

// return the content of a save slot or nothing, the name is stored behind the game
static uint8_t *read_save(const int slot) {
	size_t size = 0;
	uint8_t *data = SDL_LoadFile(save_path(slot), &size);
	if (data && size == sizeof(G) + SAVE_NAME && ((const struct game_t *)data)->version == SAVE_VERSION) return data;
	SDL_free(data);
	return nullptr;
}

static void save_game(const int slot, const char *name) {
	static uint8_t buffer[sizeof(G) + SAVE_NAME];
	memcpy(buffer, &G, sizeof(G));
	memset(buffer + sizeof(G), 0, SAVE_NAME);
	SDL_strlcpy((char *)buffer + sizeof(G), name, SAVE_NAME);
	const bool ok = SDL_SaveFile(save_path(slot), buffer, sizeof(buffer));
	show_status(ok ? "Game saved" : "Unable to save the game");
}

static void load_game(const int slot) {
	uint8_t *data = read_save(slot);
	if (!data) return;
	const struct game_t *game = (const struct game_t *)data;
	load_scenario(clampi(game->scenario, RES_SCENARIO, RES_CUSTOM + 20), 0); // setup tiles and music
	memcpy(&G, data, sizeof(G));
	move_camera(G.cam_x, G.cam_y); // the resolution may have been different
	state.ui.gold = G.gold[ME]; state.ui.wood = G.wood[ME];
	set_game_palette(G.tileset); // depends on the race of the player
	state.ui.screen = SCREEN_GAME;
	SDL_free(data);
}

// open the dialog for the save games
static void open_saves(const int mode) {
	const bool game = state.ui.screen == SCREEN_GAME;
	if (game && G.humans > 1) { state.ui.menu = false; show_status("Not available with several players"); return; }
	for (int i = 0; i < SAVE_SLOTS; i++) {
		uint8_t *data = read_save(i);
		state.ui.names[i][0] = 0;
		if (data) SDL_strlcpy(state.ui.names[i], (const char *)data + sizeof(G), SAVE_NAME);
		SDL_free(data);
	}
	state.ui.saves = mode; state.ui.slot = -1;
	state.ui.saves_menu = game && state.ui.menu;
	if (game) state.ui.menu = true; // the game is waiting
}

// close the dialog, keep_menu returns to the game menu
static void close_saves(const bool keep_menu) {
	if (state.ui.typing) set_typing(false);
	state.ui.saves = SAVES_CLOSED;
	if (state.ui.screen == SCREEN_GAME) state.ui.menu = keep_menu;
	else state.ui.screen = SCREEN_TITLE;
}

// the dialog uses the positions of the original one, returns the hovered slot, SAVE_SLOTS for cancel or -1
static int draw_saves(void) {
	const int x = SAVES_X, y = SAVES_Y, race = state.ui.screen == SCREEN_GAME ? G.race[ME] : 0;
	const bool save = state.ui.saves == SAVES_SAVE;
	int hover = -1;
	draw_image(RES_DIALOG_SAVES + race, x, y, false);
	draw_text_center(RES_FONT_BIG, x + 112, y + 4, INK_WHITE, save ? dialog_text(RES_TXT_SAVE, 14) : dialog_text(RES_TXT_LOAD, 7));
	for (int i = 0; i < SAVE_SLOTS; i++) {
		const int sx = x + 16, sy = y + 18 + i * 15;
		const bool over = mouse_in(sx, sy, 192, 15);
		if (over) hover = i;
		// the slots for loading are buttons, the ones for saving are input fields of the dialog
		if (!save) draw_image(RES_SLOT + (over && state.input.left), sx, sy, false);
		const int ink = over && !save ? INK_YELLOW : INK_WHITE; // input fields are not highlighted
		const char *name = state.ui.names[i][0] ? state.ui.names[i] : dialog_text(RES_TXT_SAVE, 0);
		const bool edit = i == state.ui.slot;
		// only the numbers of the save dialog are hotkeys
		char line[64];
		snprintf(line, sizeof(line), save ? "@1%d@2. %s%s" : "%d. %s%s", i + 1, edit ? state.ui.message : name, edit && state.time.tick & 8 ? "_" : "");
		draw_text(RES_FONT_BIG, x + (save ? 22 : 26), sy + 3, ink, line);
	}
	if (draw_button(RES_BUTTON_SMALL, x + 82, y + 126, dialog_text(RES_TXT_LOAD, 8))) hover = SAVE_SLOTS;
	return hover;
}

// use a slot or cancel
static void saves_select(const int i) {
	if (i < 0) return;
	const bool game = state.ui.screen == SCREEN_GAME;
	play_sound(game ? G.race[ME] : 0, SND_CLICK);
	if (i == SAVE_SLOTS) close_saves(state.ui.saves_menu);
	else if (state.ui.saves == SAVES_SAVE) {
		// enter a name, the old one can be changed
		set_typing(true);
		SDL_strlcpy(state.ui.message, state.ui.names[i], sizeof(state.ui.message));
		state.ui.slot = i;
	} else if (state.ui.names[i][0]) {
		close_saves(false);
		load_game(i);
	}
}

// both enter keys are doing the same
static bool is_enter(const SDL_Keycode key) { return key == SDLK_RETURN || key == SDLK_KP_ENTER; }

// handle a key inside of the dialog
static void saves_key(const SDL_Keycode key) {
	if (state.ui.slot >= 0) {
		const size_t n = strlen(state.ui.message);
		if (key == SDLK_BACKSPACE && n) state.ui.message[n - 1] = 0;
		if (key == SDLK_ESCAPE) { set_typing(false); state.ui.slot = -1; }
		if (is_enter(key) && state.ui.message[0]) {
			save_game(state.ui.slot, state.ui.message);
			close_saves(false);
		}
		return;
	}
	if (state.ui.saves == SAVES_SAVE && key >= SDLK_1 && key < SDLK_1 + SAVE_SLOTS) saves_select((int)(key - SDLK_1));
	if (key == SDLK_C || key == SDLK_ESCAPE || key == SDLK_F10) saves_select(SAVE_SLOTS);
}

// return the biggest value of an option
static int option_max(const int i) {
	if (i == OPT_SPEED) return (int)SDL_arraysize(SPEEDS) - 1;
	return i == OPT_MUSIC || i == OPT_SOUND ? 100 : (int)SDL_arraysize(SCROLLS) - 1;
}

// read or write the options
static void load_options(void) {
	size_t size = 0;
	struct options_t *o = SDL_LoadFile(pref_path("options.dat"), &size);
	if (o && size >= offsetof(struct options_t, address)) {
		for (int i = 0; i < OPT_COUNT; i++) state.options.value[i] = clampi(o->value[i], 0, option_max(i));
		state.options.mute_music = o->mute_music; state.options.mute_sound = o->mute_sound;
		if (size >= offsetof(struct options_t, hires)) SDL_strlcpy(state.options.address, o->address, strnlen(o->address, sizeof(o->address) - 1) + 1); // older files have no address
		if (size >= offsetof(struct options_t, fog)) state.options.hires = o->hires != 0;
		if (size == sizeof(*o)) state.options.fog = o->fog != 0;
	}
	SDL_free(o);
}
static void save_options(void) {
	SDL_SaveFile(pref_path("options.dat"), &state.options, sizeof(state.options));
}

// change one of the options
static void change_option(const int i, const int step, const bool wrap) {
	if (i == OPT_SPEED && is_online()) return; // the speed is part of the shared game
	int *value = &state.options.value[i];
	const int last = option_max(i);
	bool *mute = i == OPT_MUSIC ? &state.options.mute_music : i == OPT_SOUND ? &state.options.mute_sound : nullptr;
	if (mute && *mute) { *mute = false; *value = 0; }
	*value = wrap && *value >= last ? 0 : clampi(*value + step * (mute ? VOLUME_STEP : 1), 0, last);
}

// return the value of an option as text
static const char *option_text(const int i) {
	static const uint8_t scroll[] = { 8, 10, 11, 12, 14 };
	const int v = i == OPT_SPEED && is_online() ? state.net.speed : state.options.value[i];
	if (i == OPT_SPEED) return dialog_text(RES_TXT_OPTIONS, 8 + v);
	if (i == OPT_MOUSE || i == OPT_KEYS) return dialog_text(RES_TXT_OPTIONS, scroll[v]);
	return v && !(i == OPT_MUSIC ? state.options.mute_music : state.options.mute_sound) ? strf("%d", v) : dialog_text(RES_TXT_OPTIONS, 15);
}

// change the game speed without the dialog
static void set_speed(const int step) {
	change_option(OPT_SPEED, step, false);
	save_options();
	show_status(option_text(OPT_SPEED));
}

// draw the left and right arrow of a dialog row, the hovered one is returned in hover
static void draw_arrows(const int row, const int left, const int right, const int y, int *hover) {
	for (int k = 0; k < 2; k++) {
		const int x = k ? right : left;
		const bool inside = mouse_in(x, y, 15, 15);
		if (inside) *hover = row * 2 + k;
		draw_image((k ? RES_ARROW_RIGHT : RES_ARROW_LEFT) + (inside && state.input.left), x, y, false);
	}
}

// the options dialog uses the positions of the original one, returns the hovered control:
// left and right arrow of every option, OPT_OK or OPT_CANCEL
static int draw_options(void) {
	const int x = 84, y = 20;
	int hover = -1;
	draw_image(RES_DIALOG + G.race[ME], x, y, false);
	draw_text_center(RES_FONT_BIG, x + 76, y + 7, INK_WHITE, dialog_text(RES_TXT_OPTIONS, 0));
	for (int i = 0; i < OPT_COUNT; i++) {
		const int row = y + 19 + i * 18;
		const char *label = dialog_text(RES_TXT_OPTIONS, 1 + i);
		draw_text_right(RES_FONT_BIG, x + 74, row + 4, INK_WHITE, label);
		draw_arrows(i, x + 75, x + 133, row, &hover);
		draw_text_center(RES_FONT_BIG, x + 112, row + 4, INK_WHITE, option_text(i));
	}
	if (draw_button(RES_BUTTON_SMALL, x + 17, y + 113, dialog_text(RES_TXT_OPTIONS, 6))) hover = OPT_OK;
	if (draw_button(RES_BUTTON_SMALL, x + 83, y + 113, dialog_text(RES_TXT_OPTIONS, 7))) hover = OPT_CANCEL;
	// not part of the original: the dialog has no room for another row
	if (draw_button(RES_BUTTON, x + 20, y + 140, state.options.hires ? "@1H@2igh-Res: On" : "@1H@2igh-Res: Off")) hover = OPT_HIRES;
	if (draw_button(RES_BUTTON, x + 20, y + 157, state.options.fog ? "@1F@2og of War: On" : "@1F@2og of War: Off")) hover = OPT_FOG;
	return hover;
}

// use a control of the options dialog, everything is audible at once
static void options_select(const int i) {
	if (i < 0) return;
	if (i < OPT_OK) change_option(i / 2, i & 1 ? 1 : -1, false);
	if (i == OPT_OK) save_options();
	if (i == OPT_CANCEL) { set_hires(state.old_options.hires); state.options = state.old_options; state.fog.ready = false; }
	if (i == OPT_HIRES) set_hires(!state.options.hires);
	if (i == OPT_FOG) { state.options.fog = !state.options.fog; state.fog.ready = false; }
	if (i == OPT_OK || i == OPT_CANCEL) state.ui.options = state.ui.menu = false; // back to the game
	play_sound(G.race[ME], SND_CLICK);
}

// menus of the title screen with the positions of the original dialogs, relative to MENU_Y
enum { MENU_X = 104, MENU_Y = 70 };
static const struct { int text, count; struct { uint8_t label, y; } item[5]; } TITLE_MENUS[] = {
	{ RES_TXT_TITLE, 4, { { 1, 23 }, { 2, 40 }, { 0, 57 }, { 3, 93 } } }, // new game, load, introduction, quit
	{ RES_TXT_GAME, 5, { { 1, 23 }, { 2, 40 }, { 3, 57 }, { 4, 74 }, { 5, 103 } } }, // single player, modem, network, direct link, cancel
	{ RES_TXT_CAMPAIGN, 4, { { 1, 23 }, { 2, 40 }, { 3, 57 }, { 4, 103 } } }, // orc, human, custom game, cancel
};
static bool is_title_menu(void) { return state.ui.screen >= SCREEN_TITLE && state.ui.screen <= SCREEN_CAMPAIGN; }

// menus are a list of labels, the position is shared between drawing and clicking
static int menu_items(const char *item[8]) {
	if (state.ui.menu && state.ui.quit) {
		for (int i = 0; i < 3; i++) item[i] = dialog_text(RES_TXT_QUIT, 1 + i);
		return 3;
	}
	if (state.ui.menu) {
		for (int i = 0; i < 6; i++) item[i] = dialog_text(RES_TXT_MENU, 1 + i);
		return 6;
	}
	if (is_title_menu()) {
		const int m = state.ui.screen - SCREEN_TITLE;
		for (int i = 0; i < TITLE_MENUS[m].count; i++) item[i] = dialog_text(TITLE_MENUS[m].text, TITLE_MENUS[m].item[i].label);
		return TITLE_MENUS[m].count;
	}
	return 0;
}
static int draw_menu(void) {
	static const struct { uint8_t x, y; } menu[] = { { 21, 28 }, { 21, 48 }, { 21, 68 }, { 21, 88 }, { 80, 108 }, { 21, 108 } }, quit[] = { { 12, 29 }, { 216, 29 }, { 114, 29 } };
	const char *item[8]; int hover = -1;
	const int n = menu_items(item), race = G.race[ME];
	if (state.ui.quit) {
		const int x = 17, y = 70;
		draw_image(RES_DIALOG_QUIT + race, x, y, false);
		draw_text_center(RES_FONT_BIG, x + 143, y + 8, INK_WHITE, dialog_text(RES_TXT_QUIT, 0));
		for (int i = 0; i < n; i++) if (draw_button(RES_BUTTON_SMALL, x + quit[i].x, y + quit[i].y, item[i])) hover = i;
		return hover;
	}
	const int x = 120, y = 20;
	draw_image(RES_DIALOG + race, x, y, false);
	draw_text_center(RES_FONT_BIG, x + 76, y + 15, INK_WHITE, dialog_text(RES_TXT_MENU, 0));
	for (int i = 0; i < n; i++) if (draw_button(i < 4 ? RES_BUTTON : RES_BUTTON_SMALL, x + menu[i].x, y + menu[i].y, item[i])) hover = i;
	return hover;
}

// open the menu of the running game
static void open_menu(void) {
	state.ui.menu = true; state.ui.quit = false;
}

static int draw_title_menu(void) {
	const char *item[8]; int hover = -1;
	const int n = menu_items(item), m = state.ui.screen - SCREEN_TITLE;
	if (m) {
		draw_image(RES_DIALOG_WIDE, 0, MENU_Y, false);
		draw_text_center(RES_FONT_BIG, VIDEO_WIDTH / 2, MENU_Y + 10, INK_WHITE, dialog_text(TITLE_MENUS[m].text, 0));
	}
	for (int i = 0; i < n; i++) {
		const bool cancel = m && i == n - 1;
		if (draw_button(cancel ? RES_BUTTON_SMALL : RES_BUTTON, cancel ? 134 : MENU_X, MENU_Y + TITLE_MENUS[m].item[i].y, item[i])) hover = i;
	}
	return hover;
}

// play the introduction again
static void replay_intro(void) {
	static const char *const files[] = { "HINTRO1.WAR", "HINTRO2.WAR", "OINTRO1.WAR", "OINTRO2.WAR", "OINTRO3.WAR", "CAVE1.WAR", "CAVE2.WAR", "CAVE3.WAR" };
	state.flic.count = 0;
	for (size_t i = 0; i < SDL_arraysize(files); i++) flic_queue(files[i]);
	start_flics(SCREEN_TITLE);
}

// execute a menu entry
static void menu_select(const int i) {
	if (i < 0) return;
	play_sound(0, SND_CLICK);
	if (state.ui.menu) {
		if (state.ui.quit) {
			state.ui.menu = false;
			if (i == 0) state.core.running = false;
			if (i == 2) open_title();
			return;
		}
		if (i == 2) { state.ui.options = true; state.old_options = state.options; return; }
		if (i == 4) { state.ui.quit = true; return; }
		if (i == 0) { open_saves(SAVES_SAVE); return; }
		if (i == 1) { open_saves(SAVES_LOAD); return; }
		state.ui.menu = false;
		if (i == 3 && G.humans > 1) show_status("Not available with several players");
		else if (i == 3) start_scenario(G.scenario, G.race[ME]);
		return;
	}
	if (state.ui.screen == SCREEN_TITLE) {
		if (i == 0 || i == 1) { state.ui.screen = SCREEN_TYPE; state.ui.loading = i == 1; }
		if (i == 2) replay_intro();
		if (i == 3) state.core.running = false;
	} else if (state.ui.screen == SCREEN_TYPE) {
		if (i == 4) state.ui.screen = SCREEN_TITLE;
		else if (state.ui.loading) { if (i == 0) open_saves(SAVES_LOAD); } // there are no save games of network games
		else if (i == 0) state.ui.screen = SCREEN_CAMPAIGN;
		else { state.net.message[0] = 0; open_modem(); } // every kind of connection uses the same network code
	} else {
		if (i == 0) start_scenario(RES_SCENARIO + 1, 1);
		if (i == 1) start_scenario(RES_SCENARIO, 0);
		if (i == 2) { state.ui.screen = SCREEN_CUSTOM; state.ui.race = 0; }
		if (i == 3) state.ui.screen = SCREEN_TITLE;
	}
}

// custom game: race and map selection, returns 0..20 for a map, 100 and 101 for the race
static int draw_custom(void) {
	int hover = -1;
	draw_image(RES_DIALOG, 84, 8, false);
	draw_text_center(RES_FONT_BIG, VIDEO_WIDTH / 2, 14, INK_WHITE, dialog_text(RES_TXT_CAMPAIGN, 3));
	for (int i = 0; i < 2; i++) {
		const int x = 110 + i * 60;
		if (mouse_in(x, 28, 45, 12)) hover = 100 + i;
		if (state.ui.race == i) draw_rect(x - 4, 28, 45, 12, state.video.ink[INK_YELLOW]);
		draw_text(RES_FONT, x, 31, hover == 100 + i ? INK_YELLOW : INK_WHITE, dialog_text(RES_TXT_RACE, 3 + i));
	}
	for (int i = 0; i < 21; i++) {
		const int x = 88 + (i / 7) * 46, y = 46 + (i % 7) * 13;
		if (mouse_in(x, y - 3, 46, 13)) hover = i;
		draw_text(RES_FONT, x, y, hover == i ? INK_YELLOW : INK_WHITE, dialog_text(RES_TXT_MAPS, 11 + i));
	}
	return hover;
}


//==[[ Multiplayer ]]===================================================================================================

// the connection isn't usable: a waiting host tries it again with the next player
static void net_fail(const char *text) {
	const bool playing = is_online();
	SDL_strlcpy(state.net.message, text, sizeof(state.net.message));
	SDL_Log("Multiplayer: %s", text);
	if (state.net.server) {
		if (state.net.socket) NET_DestroyStreamSocket(state.net.socket);
		state.net.socket = nullptr; state.net.status = LINK_LISTEN;
		return;
	}
	net_close();
	if (playing) open_modem();
}

// wait for another player
static void net_host(const int scenario, const int race) {
	net_leave();
	state.net.message[0] = 0;
	state.net.scenario = scenario; state.net.race = race;
	if (!state.net.ready || !(state.net.server = NET_CreateServer(nullptr, (Uint16)state.net.port, 0))) { net_fail(strf("Cannot wait for players: %s", SDL_GetError())); return; }
	state.net.status = LINK_LISTEN;
}

// connect to a waiting player
static void net_join(const char *name, const int race) {
	net_leave();
	state.net.message[0] = 0;
	state.net.race = race;
	if (!state.net.ready || !(state.net.address = NET_ResolveHostname(name))) { net_fail(strf("Cannot connect: %s", SDL_GetError())); return; }
	state.net.status = LINK_RESOLVE; state.net.heard = SDL_GetTicks();
}

// introduce this computer, both need the same version and the same data
static void net_hello(void) {
	uint8_t data[16], *p = data;
	put(&p, 0x31524157, 4); put(&p, NET_VERSION, 2); put(&p, hash_data(state.data.file.data, state.data.file.size), 4); put(&p, (uint32_t)state.net.race, 1);
	state.net.status = LINK_HELLO; state.net.heard = SDL_GetTicks();
	state.net.size = 0; state.net.left = state.net.lost = false;
	net_send(MSG_HELLO, data, (size_t)(p - data));
}

// start the shared game
static void net_begin(const setup_t *setup, const int player, const int speed) {
	if (state.net.server) NET_DestroyServer(state.net.server); // only one other player
	state.net.server = nullptr;
	memset(state.net.turn, 0, sizeof(state.net.turn));
	state.net.sent = 0; state.net.received = TURN_DELAY; state.net.speed = speed;
	state.net.status = LINK_PLAY; state.net.message[0] = 0;
	ME = player;
	load_setup(setup);
	state.flic.count = 0; state.time.fraction = 0;
	state.ui.options = state.ui.dragging = state.ui.mini = false;
	state.ui.screen = SCREEN_GAME;
}

// handle a message of the other computer, returns false when it doesn't make sense
static bool net_message(const int type, const blob_t b) {
	const bool host = state.net.server, hello = state.net.status == LINK_HELLO;
	switch (type) {
		case MSG_HELLO: {
			if (!hello || rd32(b, 0) != 0x31524157) return false;
			if (rd16(b, 4) != NET_VERSION) { net_fail("The other player has a different version"); return true; }
			if (rd32(b, 6) != hash_data(state.data.file.data, state.data.file.size)) { net_fail("The other player has different game data"); return true; }
			if (!host) return true; // the host is sending the setup now
			const setup_t setup = { .scenario = state.net.scenario, .humans = 2, .race = { state.net.race, rd8(b, 10) & 1 }, .seed = (uint32_t)SDL_GetPerformanceCounter() };
			const int speed = state.options.value[OPT_SPEED];
			uint8_t data[16], *p = data;
			put(&p, (uint32_t)setup.scenario, 2); put(&p, (uint32_t)setup.race[0], 1); put(&p, (uint32_t)setup.race[1], 1); put(&p, (uint32_t)speed, 1); put(&p, setup.seed, 4);
			net_send(MSG_START, data, (size_t)(p - data));
			net_begin(&setup, 0, speed);
			return true;
		}
		case MSG_START: {
			const setup_t setup = { .scenario = (int)rd16(b, 0), .humans = 2, .race = { rd8(b, 2) & 1, rd8(b, 3) & 1 }, .seed = rd32(b, 5) };
			const int speed = (int)rd8(b, 4);
			if (!hello || host || b.size != 9 || setup.scenario < RES_CUSTOM || setup.scenario >= RES_CUSTOM + MAPS_SHARED || speed > option_max(OPT_SPEED)) return false;
			net_begin(&setup, 1, speed);
			return true;
		}
		case MSG_TURN: return state.net.status == LINK_LEAVE || (is_online() && net_read_turn(b));
		case MSG_BYE:
			if (is_online() && !state.net.left) net_send(MSG_BYE, nullptr, 0); // tell the other computer that it can close the connection
			state.net.left = true;
			return is_online() || state.net.status == LINK_LEAVE;
		default: return false;
	}
}

// read everything that has arrived
static void net_receive(void) {
	while (state.net.socket && !state.net.lost) {
		const int n = NET_ReadFromStreamSocket(state.net.socket, state.net.in + state.net.size, (int)sizeof(state.net.in) - state.net.size);
		if (n < 0) state.net.lost = true;
		if (n <= 0) break;
		state.net.size += n; state.net.heard = SDL_GetTicks();
		while (state.net.size >= 3) {
			const blob_t b = { state.net.in, (size_t)state.net.size };
			const int type = (int)rd8(b, 0), size = (int)rd16(b, 1);
			if (size > NET_PACKET) { net_fail("Unknown answer of the other computer"); return; }
			if (state.net.size < size + 3) break;
			if (!net_message(type, (blob_t){ b.data + 3, (size_t)size })) { net_fail("Unknown answer of the other computer"); return; }
			if (!state.net.socket) return;
			state.net.size -= size + 3;
			memmove(state.net.in, state.net.in + size + 3, (size_t)state.net.size);
		}
	}
}

// update the connection
static void update_net(void) {
	const uint64_t wait = SDL_GetTicks() - state.net.heard;
	switch (state.net.status) {
		case LINK_LISTEN:
			if (!NET_AcceptClient(state.net.server, &state.net.socket)) { net_close(); net_fail("Cannot wait for players"); }
			else if (state.net.socket) net_hello();
			break;
		case LINK_RESOLVE: {
			const NET_Status s = NET_GetAddressStatus(state.net.address);
			if (s == NET_FAILURE) net_fail("Unknown address");
			else if (s == NET_SUCCESS) {
				if (!(state.net.socket = NET_CreateClient(state.net.address, (Uint16)state.net.port, 0))) { net_fail("Cannot connect"); break; }
				state.net.status = LINK_CONNECT; state.net.heard = SDL_GetTicks();
			}
			break;
		}
		case LINK_CONNECT: {
			const NET_Status s = NET_GetConnectionStatus(state.net.socket);
			if (s == NET_SUCCESS) net_hello();
			else if (s == NET_FAILURE || wait > 15000) net_fail("Nobody is waiting at this address");
			break;
		}
		case LINK_HELLO:
			net_receive();
			if (state.net.status == LINK_HELLO && (state.net.lost || wait > 10000)) net_fail("No answer of the other computer");
			break;
		case LINK_PLAY: net_receive(); break;
	}
}

// exchange the commands at the start of a turn, returns false as long as the other computer isn't ready for the next tick
static bool net_tick(void) {
	if (!is_online() || G.clock % TURN_TICKS) return true;
	const int number = (int)G.clock / TURN_TICKS, slot = number % TURNS_MAX;
	if (state.net.sent == number) { net_send_turn(number); state.net.sent++; }
	if (state.net.received <= number) {
		// everything that was sent before the other player left is already done now
		const uint64_t wait = SDL_GetTicks() - state.net.heard;
		if (state.net.left) { SDL_strlcpy(state.net.message, "The other player has left", sizeof(state.net.message)); finish_mission(true); }
		else if (state.net.lost || wait > 20000) net_fail("Connection lost");
		else if (wait > 1000) show_status("Waiting for the other player...");
		return false;
	}
	if (number >= TURN_DELAY && state.net.turn[!ME][slot].hash != state.net.hash[(number - TURN_DELAY) % TURNS_MAX]) { net_fail("The games are different, the connection was closed"); return false; }
	for (int p = 0; p < 2; p++) for (int i = 0; i < state.net.turn[p][slot].count; i++) run_command(&state.net.turn[p][slot].command[i]);
	return true;
}

// draw the dialog to connect two computers at the positions of the original one, returns the hovered control:
// left and right arrow of every row, MODEM_OK, MODEM_CANCEL or MODEM_PHONE
static int draw_modem(void) {
	const int y = VIDEO_HEIGHT - 130;
	int hover = -1;
	draw_image(RES_DIALOG_WIDE, 0, y, false);
	const char *local = strf("Your address: %s", state.net.local[0] ? state.net.local : "unknown");

	if (state.net.status != LINK_OFF) {
		const bool host = state.net.server;
		draw_text_center(RES_FONT_BIG, 160, y + 10, INK_WHITE, host ? "Waiting for a call..." : dialog_text(RES_TXT_CONNECT, 0));
		draw_text_center(RES_FONT, 160, y + 40, INK_WHITE, host ? local : state.options.address);
		if (host) draw_text_center(RES_FONT, 160, y + 52, INK_WHITE, dialog_text(RES_TXT_MAPS, 11 + state.net.scenario - RES_CUSTOM));
		draw_text_center(RES_FONT, 160, y + 70, INK_YELLOW, state.net.message);
		if (draw_button(RES_BUTTON_SMALL, 131, y + 103, dialog_text(RES_TXT_CONNECT, 1))) hover = MODEM_CANCEL;
		return hover;
	}

	draw_text_center(RES_FONT_BIG, 160, y + 10, INK_WHITE, dialog_text(RES_TXT_MODEM, 1));
	const char *rows[MODEM_ROWS][2] = {
		{ dialog_text(RES_TXT_MODEM, 2), dialog_text(RES_TXT_MODEM, state.net.answer ? 11 : 10) },
		{ dialog_text(RES_TXT_OPPONENT, 1), dialog_text(RES_TXT_OPPONENT, state.ui.race ? 3 : 4) },
		{ dialog_text(RES_TXT_SETUP, 3), dialog_text(RES_TXT_MAPS, state.net.map < MAPS_SHARED ? 11 + state.net.map : 8) },
	};
	// the map is selected by the waiting player
	for (int i = 0; i < (state.net.answer ? MODEM_ROWS : MODEM_MAP); i++) {
		const int row = y + 22 + i * 19;
		draw_text_right(RES_FONT, 80, row + 4, INK_WHITE, rows[i][0]);
		draw_arrows(i, 83, 153, row, &hover);
		draw_text_center(RES_FONT, 126, row + 4, INK_WHITE, rows[i][1]);
	}
	draw_text_block(RES_FONT, 27, y + 80, 178, INK_YELLOW, state.net.message, strlen(state.net.message));
	if (draw_button(RES_BUTTON_SMALL, 211, y + 53, dialog_text(RES_TXT_MODEM, 7))) hover = MODEM_OK;
	if (draw_button(RES_BUTTON_SMALL, 211, y + 77, dialog_text(RES_TXT_MODEM, 8))) hover = MODEM_CANCEL;
	if (state.net.answer) { draw_text(RES_FONT, 27, y + 107, INK_WHITE, local); return hover; }

	// the phone number is an ip address or the name of a computer, the end of a long one is always visible
	if (draw_button(RES_BUTTON_SMALL, 27, y + 102, dialog_text(RES_TXT_MODEM, 9))) hover = MODEM_PHONE;
	fill_rect(85, y + 102, 208, 15, state.video.ink[INK_BLACK]);
	draw_rect(85, y + 102, 208, 15, state.video.ink[state.ui.typing ? INK_YELLOW : INK_WHITE]);
	if (mouse_in(85, y + 102, 208, 15)) hover = MODEM_PHONE;
	const char *text = state.options.address;
	while (text_width(RES_FONT, text) > 192) text++;
	draw_text(RES_FONT, 89, y + 107, INK_WHITE, strf("%s%s", text, state.ui.typing && state.time.tick & 8 ? "_" : ""));
	return hover;
}

// use a control of the dialog
static void modem_select(const int i) {
	if (i < 0) return;
	play_sound(0, SND_CLICK);
	if (state.net.status != LINK_OFF) { net_close(); state.net.message[0] = 0; return; }
	set_typing(i == MODEM_PHONE);
	state.net.message[0] = 0;
	if (i / 2 == MODEM_MODE) state.net.answer = !state.net.answer;
	if (i / 2 == MODEM_RACE) state.ui.race = !state.ui.race;
	if (i / 2 == MODEM_MAP) state.net.map = (state.net.map + (i & 1 ? 1 : MAPS_SHARED)) % (MAPS_SHARED + 1);
	if (i == MODEM_CANCEL) open_title();
	if (i == MODEM_OK) {
		if (state.net.answer) net_host(RES_CUSTOM + (state.net.map < MAPS_SHARED ? state.net.map : SDL_rand(MAPS_SHARED)), state.ui.race);
		else if (!state.options.address[0]) set_typing(true);
		else { save_options(); net_join(state.options.address, state.ui.race); }
	}
}


//==[[ Game View ]]=====================================================================================================

// rows of a sprite sheet used by the animations, every row contains five directions
typedef struct anim_t { uint8_t move[5], attack[5], die[5], moves, attacks, dies; bool loop; } anim_t;

// return the animation layout of a sprite
static const anim_t *sprite_anim(const int id) {
	static const anim_t common = { { 0, 3, 6, 9, 11 }, { 1, 4, 7, 10, 12 }, { 2, 5, 8 }, 5, 5, 3, false };
	static const anim_t large = { { 0, 3, 6, 9, 12 }, { 1, 4, 7, 10, 13 }, { 2, 5, 8, 11, 14 }, 5, 5, 5, false };
	static const anim_t rider = { { 0, 3, 6, 9, 12 }, { 1, 4, 7, 10, 13 }, { 2, 5, 8, 11, 14 }, 5, 5, 5, true };
	static const anim_t insect = { { 0, 3, 6, 9, 12 }, { 1, 4, 7, 10, 10 }, { 2, 5, 8, 11, 13 }, 5, 5, 5, false };
	static const anim_t mage = { { 0, 3, 6, 9, 12 }, { 1, 4, 7, 10 }, { 2, 5, 8, 11 }, 5, 4, 4, false };
	static const anim_t priest = { { 0, 3, 6, 9, 11 }, { 1, 4, 7, 10 }, { 2, 5, 8 }, 5, 4, 3, false };
	static const anim_t archer = { { 0, 3, 6, 8, 9 }, { 1, 2, 4 }, { 5, 7 }, 5, 3, 2, false };
	static const anim_t spearman = { { 0, 3, 6, 8, 9 }, { 1, 4 }, { 2, 5, 7 }, 5, 2, 3, false };
	static const anim_t brigand = { { 0, 3, 6, 8, 9 }, { 1, 4, 7 }, { 2, 5 }, 5, 3, 2, false };
	static const anim_t catapult = { { 0, 3 }, { 1, 4, 6, 8, 9 }, { 5, 7 }, 2, 5, 2, false };
	static const anim_t unarmed = { { 0, 2, 4, 6, 7 }, { 0 }, { 1, 3, 5 }, 5, 1, 3, false };
	static const anim_t slime = { { 0, 3, 7, 14 }, { 1, 4, 6, 9, 11 }, { 2, 5, 8, 10, 12 }, 4, 5, 5, false };
	static const anim_t fire = { { 0, 3, 6, 8 }, { 2, 5, 8, 11 }, { 1, 4, 7, 10 }, 4, 4, 4, false };
	static const anim_t water = { { 0, 3, 6 }, { 1, 4, 7, 9, 10 }, { 2, 5, 8 }, 3, 5, 3, false };
	static const anim_t still = { { 0 }, { 0 }, { 0 }, 1, 1, 1, false };
	switch (id) {
		case 283: case 284: return &catapult;
		case 285: case 286: return &rider;
		case 297: case 301: case 303: case 304: case 305: return &large;
		case 287: return &archer;
		case 288: return &spearman;
		case 289: return &mage;
		case 291: return &priest;
		case 292: case 298: return &insect;
		case 295: return &still;
		case 296: return &unarmed;
		case 299: return &slime;
		case 300: return &fire;
		case 302: return &brigand;
		case 306: return &water;
		default: return &common;
	}
}

// check if a unit is selected
static bool is_selected(const unit_t *u) {
	for (int i = 0; i < SELECT_MAX; i++) if (state.ui.select[i] && unit_of(state.ui.select[i]) == u) return true;
	return false;
}

// the lead unit of the selection
static unit_t *selected_unit(void) {
	for (int i = 0; i < SELECT_MAX; i++) { unit_t *u = unit_of(state.ui.select[i]); if (u) return u; }
	return nullptr;
}

// return the row of the walking animation: the images are a standing unit, a small and a big step with one leg, then a big and a small step
// with the other one, so a unit has to go back to the standing image between its steps
static int walk_row(const anim_t *a, const int anim) {
	static const uint8_t steps[8] = { 0, 1, 2, 1, 0, 4, 3, 4 };
	return a->moves == 5 && !a->loop ? a->move[steps[anim / 3 % 8]] : a->move[anim / 4 % a->moves];
}

// draw a single unit
static void draw_unit(const unit_t *u) {
	const int w = UNITS[u->type].w * TILE, h = UNITS[u->type].h * TILE;
	const int left = VIEW_X * detail(), top = VIEW_Y * detail();
	const int x = left + u->x * TILE - G.cam_x + u->ox / 256, y = top + u->y * TILE - G.cam_y + u->oy / 256;
	if (x < left - 64 || y < top - 64 || x > left + view_w() + 32 || y > top + view_h() + 32) return;
	int sprite = unit_sprite(u), frame = 0; bool flip = false;
	// swap the player colors when both sides are using the same units
	const bool recolor = u->owner != ME && u->owner != NEUTRAL && u->type < T_MINE && (u->type < T_MEDIVH || u->type >= T_FARM) && (u->type & 1) == G.race[ME];
	if (is_building(u)) {
		if (u->job == JOB_SITE) frame = clampi(u->progress * 3 / maxi(u->total, 1), 0, 2);
	} else {
		const anim_t *a = sprite_anim(sprite);
		int row = u->moving ? walk_row(a, u->anim) : a->move[0], dir = u->dir;
		if (u->dying) {
			const int step = u->timer / 6;
			row = a->die[mini(step, a->dies - 1)];
			if (u->type < T_MEDIVH && step >= a->dies + 1) {
				sprite = RES_SPR_CORPSE; row = mini((step - a->dies - 1) / 25, 4);
			}
		} else if (!u->moving && (u->order == ORDER_ATTACK || u->order == ORDER_ADVANCE || u->order == ORDER_BREACH) && u->timer > 0) {
			row = a->attack[mini(u->timer * a->attacks / 20, a->attacks - 1)];
		} else if (!u->moving && u->timer > 0 && (u->order == ORDER_REPAIR || (u->order == ORDER_HARVEST && u->arg == CARRY_WOOD))) {
			row = a->attack[(u->timer / 5) % a->attacks];
		}
		if (dir > 4) { dir = 8 - dir; flip = true; }
		frame = row * 5 + dir;
	}
	draw_sprite(sprite, frame, x + w / 2, y + h / 2, flip, recolor, u->invisible > 0);
	if (is_building(u) && u->type != T_MINE && u->job != JOB_SITE && u->hp * 2 < max_hp(u)) {
		const int fire = u->hp * 4 < max_hp(u) ? RES_SPR_BURN : RES_SPR_BURN_SMALL;
		draw_sprite(fire, (int)(G.clock / 4) % 4, // all other frames are just filled boxes
			x + w / 2, y + h / 2 - 8, false, false, false);
	}
	if (u->shield > 0) draw_rect(x - 1, y - 1, w + 2, h + 2, state.video.ink[INK_RED]);
	if (is_selected(u)) draw_rect(x, y, w, h, owner_ink(u->owner));
}

// draw all projectiles and effects
static void draw_shots(void) {
	for (int i = 0; i < SHOTS_MAX; i++) {
		const shot_t *s = &G.shot[i];
		const int px = s->x / 256, py = s->y / 256;
		if (!s->used || !on_map(px / TILE, py / TILE) || !is_visible(cell_at(px / TILE, py / TILE))) continue;
		const int frames = sprite_frames(s->sprite);
		int frame = mini(s->age * frames / maxi(s->total, 1), frames - 1); bool flip = false;
		if (s->sprite == RES_SPR_CLOUD) frame = (s->age / 6) % frames;
		if (s->dir != 0xff) {
			const int rows = maxi(frames / 5, 1), dir = s->dir > 4 ? 8 - s->dir : s->dir;
			flip = s->dir > 4; frame = (s->age / 3) % rows * 5 + dir;
		}
		draw_sprite(s->sprite, frame, VIEW_X * detail() + px - G.cam_x, VIEW_Y * detail() + py - G.cam_y, flip, false, s->sprite == RES_SPR_CLOUD);
	}
}

// return the size of a building which is currently placed
static bool placing(int *w, int *h) {
	*w = *h = 1;
	if (state.ui.action == ACT_BUILD) { *w = UNITS[state.ui.arg].w; *h = UNITS[state.ui.arg].h; return true; }
	return state.ui.action == ACT_ROAD || state.ui.action == ACT_WALL;
}

// check if the mouse is inside of the map view and return the tile
static bool mouse_tile(int *x, int *y) {
	*x = ((state.input.x - VIEW_X) * detail() + G.cam_x) / TILE; *y = ((state.input.y - VIEW_Y) * detail() + G.cam_y) / TILE;
	return mouse_in(VIEW_X, VIEW_Y, VIEW_W, VIEW_H);
}

// darken everything outside of the view, the border between the cells is smooth
static void draw_fog(void) {
	if (!state.options.fog) return;
	const int left = VIEW_X * detail(), top = VIEW_Y * detail(), zoom = state.video.zoom, stride = VIDEO_WIDTH * VIDEO_SCALE;
	for (int v = 0; v < view_h(); v++) {
		const int my = maxi(G.cam_y + v - TILE / 2, 0), y = my / TILE, fy = my % TILE;
		for (int u = 0; u < view_w(); u++) {
			// the centers of four cells are around the pixel
			const int mx = maxi(G.cam_x + u - TILE / 2, 0), x = mx / TILE, fx = mx % TILE;
			const int x1 = mini(x + 1, MAP_SIZE - 1), y1 = mini(y + 1, MAP_SIZE - 1);
			const int near = !state.fog.visible[cell_at(x, y)] * (TILE - fy) + !state.fog.visible[cell_at(x, y1)] * fy;
			const int far = !state.fog.visible[cell_at(x1, y)] * (TILE - fy) + !state.fog.visible[cell_at(x1, y1)] * fy;
			const int level = ((near * (TILE - fx) + far * fx) * FOG_LEVELS + TILE * TILE / 2) / (TILE * TILE);
			if (!level) continue;
			for (int i = 0, pos = ((top + v) * stride + left + u) * zoom; i < zoom; i++, pos += stride)
				for (int k = 0; k < zoom; k++) state.video.shade[pos + k] = (uint8_t)(SHADE_RED + level);
		}
	}
}

// draw the map with all units
static void draw_map(void) {
	// in high resolution the map uses smaller pixels than the rest of the screen
	const int left = VIEW_X * detail(), top = VIEW_Y * detail();
	state.video.zoom = VIDEO_SCALE / detail();
	set_clip(left, top, view_w(), view_h());
	const int first_x = G.cam_x / TILE, first_y = G.cam_y / TILE;
	for (int y = first_y; y <= first_y + view_h() / TILE; y++) for (int x = first_x; x <= first_x + view_w() / TILE; x++) {
		if (!on_map(x, y)) continue;
		const int c = cell_at(x, y);
		const uint8_t *tile = shown_tile(c);
		const int px = left + x * TILE - G.cam_x, py = top + y * TILE - G.cam_y;
		for (int i = 0; i < TILE * TILE; i++) pset(px + i % TILE, py + i / TILE, tile[i]);
	}

	// corpses, buildings and units from top to bottom
	for (int layer = 0; layer < 3; layer++) for (int y = maxi(first_y - 5, 0); y < mini(first_y + view_h() / TILE + 5, MAP_SIZE); y++) for (int i = 0; i < UNITS_MAX; i++) {
		const unit_t *u = &G.unit[i];
		if (u->used && !is_shown(u)) u = &state.fog.memory[i]; // inside of the fog only the known buildings are left
		if (!u->used || u->hidden || u->y != y) continue;
		if (layer == (u->dying ? 0 : is_building(u) ? 1 : 2)) draw_unit(u);
	}
	draw_shots();

	// hide the unexplored parts with a dithered border
	for (int y = first_y; y <= first_y + view_h() / TILE; y++) for (int x = first_x; x <= first_x + view_w() / TILE; x++) {
		if (!on_map(x, y)) continue;
		const int px = left + x * TILE - G.cam_x, py = top + y * TILE - G.cam_y;
		if (!is_seen(ME, cell_at(x, y))) { fill_rect(px, py, TILE, TILE, 0); continue; }
		for (int d = 0; d < 8; d += 2) {
			const int nx = x + DIR_X[d], ny = y + DIR_Y[d];
			if (!on_map(nx, ny) || is_seen(ME, cell_at(nx, ny))) continue;
			for (int k = 0; k < 6; k++) for (int i = 0; i < TILE; i++) {
				if (k > 1 && ((i + k) % (k > 3 ? 4 : 2))) continue;
				pset(px + (d == 2 ? TILE - 1 - k : d == 6 ? k : i), py + (d == 0 ? k : d == 4 ? TILE - 1 - k : i), 0);
			}
		}
	}

	draw_fog();

	// placement of buildings and the selection box
	int w, h, tx, ty;
	if (placing(&w, &h) && mouse_tile(&tx, &ty)) {
		bool ok = true;
		if (state.ui.action == ACT_BUILD) ok = !placement_error(ME, state.ui.arg, tx, ty, selected_unit());
		else ok = cell_free(tx, ty) && !(G.flag[cell_at(tx, ty)] & (FLAG_ROAD | FLAG_NOBUILD));
		const int px = left + tx * TILE - G.cam_x, py = top + ty * TILE - G.cam_y;
		for (int y = 0; y < h * TILE; y++) for (int x = y & 1; x < w * TILE; x += 2) pset(px + x, py + y, state.video.ink[ok ? INK_GREEN : INK_RED]);
	}
	// the selection box follows the mouse on the screen
	state.video.zoom = VIDEO_SCALE;
	set_clip(VIEW_X, VIEW_Y, VIEW_W, VIEW_H);
	if (state.ui.dragging && (abs(state.input.x - state.ui.drag_x) > 3 || abs(state.input.y - state.ui.drag_y) > 3)) {
		const int x = mini(state.input.x, state.ui.drag_x), y = mini(state.input.y, state.ui.drag_y);
		draw_rect(x, y, abs(state.input.x - state.ui.drag_x) + 1, abs(state.input.y - state.ui.drag_y) + 1, state.video.ink[INK_GREEN]);
	}
	set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
}

// draw the minimap
static void draw_minimap(void) {
	for (int y = 0; y < MAP_SIZE; y++) for (int x = 0; x < MAP_SIZE; x++) {
		const int c = cell_at(x, y);
		const bool fog = state.options.fog && !state.fog.visible[c];
		uint8_t color = is_seen(ME, c) ? shown_tile(c)[8 * TILE + 8] : 0;
		const unit_t *u = is_seen(ME, c) ? unit_on(c) : nullptr;
		bool dark = fog;
		if (fog) {
			const int i = remembered_at(x, y);
			u = i < 0 ? nullptr : &state.fog.memory[i];
		}
		if (u) { color = owner_ink(u->owner); dark = false; }
		pset(MINI_X + x, MINI_Y + y, color);
		if (dark) for (int v = 0; v < VIDEO_SCALE; v++) for (int k = 0; k < VIDEO_SCALE; k++)
			state.video.shade[((MINI_Y + y) * VIDEO_SCALE + v) * VIDEO_WIDTH * VIDEO_SCALE + (MINI_X + x) * VIDEO_SCALE + k] = SHADE_RED + FOG_LEVELS;
	}
	set_clip(MINI_X, MINI_Y, MAP_SIZE, MAP_SIZE);
	draw_rect(MINI_X + G.cam_x / TILE, MINI_Y + G.cam_y / TILE, view_w() / TILE, view_h() / TILE, state.video.ink[INK_WHITE]);
	set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
}

// fill the buttons for the current selection
static void update_buttons(void) {
	button_t *b = state.ui.button; int n = 0;
	memset(b, 0, sizeof(state.ui.button));
	const unit_t *u = selected_unit();
	#define ADD(a, v, i, t) do { if (n < BUTTONS_MAX) b[n++] = (button_t){ .action = (a), .arg = (uint8_t)(v), .icon = (uint8_t)(i), .tip = (uint8_t)(t), .enabled = 1 }; } while (0)
	if (state.ui.action) ADD(ACT_CANCEL, 0, 40, 0);
	else if (u && u->owner == ME) {
		const int race = u->type & 1, kind = u->type & ~1;
		if (is_building(u)) {
			if (u->job) ADD(ACT_CANCEL, 0, 40, u->job == JOB_SITE ? 1 : u->job == JOB_TRAIN ? 2 : 3);
			else {
				static const uint8_t troops[] = { T_FOOTMAN, T_ARCHER, T_KNIGHT, T_CATAPULT, T_CLERIC, T_CONJURER };
				#define TRAIN(t) do { if (trains(u, (t) + race) && type_allowed(ME, (t) + race)) ADD(ACT_TRAIN, (t) + race, TYPES[(t) + race].icon, TYPES[(t) + race].tip); } while (0)
				TRAIN(T_PEASANT);
				if (kind == T_HALL) {
					if (!is_dungeon() && (G.allowed & (1u << 21))) ADD(ACT_ROAD, 0, 42, 13);
					if (!is_dungeon() && (G.allowed & (1u << 22))) ADD(ACT_WALL, 0, 41, 12);
				}
				for (size_t i = 0; i < sizeof(troops); i++) TRAIN(troops[i]);
				#undef TRAIN
				for (int up = 0; up < UP_COUNT; up++) {
					if (researches(u, up) && upgrade_allowed(ME, up)) ADD(ACT_RESEARCH, up, UPGRADES[up].icon[race] + G.upgrade[ME][up], UPGRADES[up].tip[race]);
				}
			}
		} else if (is_worker(u) && state.ui.page) {
			static const uint8_t basic[] = { T_FARM, T_BARRACKS, T_MILL, T_HALL }, advanced[] = { T_SMITH, T_CHURCH, T_STABLE, T_TOWER };
			for (int i = 0; i < 4; i++) {
				const int type = (state.ui.page == 1 ? basic : advanced)[i] + race;
				if (constructs(u, type)) ADD(ACT_BUILD, type, TYPES[type].icon, TYPES[type].tip);
			}
			ADD(ACT_CANCEL, 0, 40, 0);
		} else {
			ADD(ACT_MOVE, 0, 33 + race, 5);
			ADD(ACT_STOP, 0, race ? 82 : 79, 6);
			if (is_worker(u)) {
				if (u->carry) ADD(ACT_RETURN, 0, 39, 11); else ADD(ACT_HARVEST, 0, 36, 8);
				ADD(ACT_REPAIR, 0, 35, 7);
				ADD(ACT_BASIC, 0, 37, 9);
				ADD(ACT_ADVANCED, 0, 38, 10);
			} else {
				ADD(ACT_ATTACK, 0, kind == T_ARCHER ? 71 + race * 3 : 63 + race * 3, 4);
				for (int i = 0; i < 6; i++) if (knows_spell(u, i)) ADD(ACT_SPELL, i, UPGRADES[SPELLS[i].up].icon[race], SPELLS[i].tip[race]);
			}
		}
	}
	#undef ADD

	// the hotkeys are part of the texts
	for (int i = 0; i < n; i++) {
		const char *key = strstr(TIPS[b[i].tip], "@1");
		if (key && key[2] && key[3] == '@') b[i].key = (char)SDL_tolower(key[2]);
	}
}

// return the area of a sidebar button
static SDL_Rect button_rect(const int i) {
	return (SDL_Rect){ 3 + (i & 1) * 34, 122 + (i >> 1) * 22, 31, 21 };
}

// return the sidebar button below the mouse
static int hovered_button(void) {
	for (int i = 0; i < BUTTONS_MAX; i++) {
		const SDL_Rect r = button_rect(i);
		if (state.ui.button[i].action && mouse_in(r.x, r.y, r.w, r.h)) return i;
	}
	return -1;
}

// draw a health, mana or progress bar
static void draw_bar(const int x, const int y, const int w, const int h, const int value, const int total) {
	const int n = clampi(value * w / maxi(total, 1), 0, w);
	fill_rect(x, y, w, h, state.video.ink[INK_BLACK]);
	fill_rect(x, y, n, h, state.video.ink[value * 3 < total ? INK_RED : value * 3 < total * 2 ? INK_YELLOW : INK_GREEN]);
}

// draw a small head next to the number of units, the original bar has icons for lumber and gold only
static void draw_unit_icon(const int x, const int y) {
	static const char image[9][10] = {
		"..ooooo..",
		".ohHHhho.",
		".ohhhhho.",
		".osSsSso.",
		".osososo.",
		".oSsssso.",
		"..oSsso..",
		".ocCccco.",
		"ocCccccco",
	};
	// outline, helmet, skin and clothes, upper case letters are highlights
	static const char keys[] = "ohHsScC";
	static const uint8_t colors[2][7][3] = {
		{ { 0, 0, 0 }, { 118, 130, 142 }, { 190, 200, 210 }, { 200, 140, 95 }, { 235, 180, 130 }, { 30, 60, 160 }, { 70, 110, 220 } },
		{ { 0, 0, 0 }, { 70, 60, 55 }, { 130, 120, 110 }, { 50, 120, 25 }, { 95, 165, 45 }, { 150, 20, 15 }, { 220, 50, 35 } },
	};
	for (int i = 0; i < 9; i++) for (int k = 0; k < 9; k++) {
		const char *key = image[i][k] == '.' ? nullptr : strchr(keys, image[i][k]);
		if (!key) continue;
		const uint8_t *c = colors[G.race[ME]][key - keys];
		pset(x + k, y + i, nearest_color(c[0], c[1], c[2]));
	}
}

// the menu is opened with the lower left corner of the screen
static bool on_menu_button(void) { return mouse_in(0, 187, VIEW_X, VIDEO_HEIGHT - 187); }

// draw the sidebar with the current selection
static void draw_sidebar(void) {
	const int race = G.race[ME];
	draw_image(RES_MINIMAP + race, 0, 0, false);
	draw_image(RES_PANEL + race, 0, VIDEO_HEIGHT - rd16(res(RES_PANEL + race), 2), false);
	draw_image(RES_TOPBAR + race, VIEW_X, 0, false);
	draw_image(RES_RIGHTBAR + race, VIDEO_WIDTH - 8, 0, false);
	draw_image(RES_BOTTOMBAR + race, VIEW_X, VIDEO_HEIGHT - 12, false);
	draw_minimap();

	// resources
	draw_text_right(RES_FONT, VIEW_X + 100, 2, INK_WHITE, strf("%d", state.ui.wood));
	draw_text_right(RES_FONT, VIEW_X + 200, 2, INK_WHITE, strf("%d", state.ui.gold));
	draw_text_right(RES_FONT, VIEW_X + 38, 2, INK_WHITE, strf("%d/%d", food_usage(ME), food_supply(ME)));
	draw_unit_icon(VIEW_X + 40, 0);

	// selected units, the images contain frames for up to four units
	const int info = RES_SPR_INFO + !race; // the info boxes are stored in reverse order
	int n = 0; const unit_t *list[SELECT_MAX];
	for (int i = 0; i < SELECT_MAX; i++) if ((list[n] = unit_of(state.ui.select[i]))) n++;
	const int x = 2, y = 72; // at this position the texture continues the one of the panel
	if (n == 1) {
		const unit_t *u = list[0];
		const bool own = u->owner == ME, job = own && u->job;
		const int frame = job ? 2 : own && is_caster(u->type) ? 1 : 0;
		draw_sprite(info, frame, x + 33, y + 23, false, false, false);
		draw_sprite(RES_SPR_ICONS, TYPES[u->type].icon, x + 17, y + 13, false, false, false);
		if (u->type != T_MINE) draw_bar(x + 35, y + 20, 27, 3, u->hp, max_hp(u));
		if (frame == 1) draw_bar(x + 35, y + 9, 27, 3, u->mana, 255);
		draw_text(RES_FONT, x + 3, y + 26, INK_WHITE, UNITS[u->type].name);
		if (job) {
			fill_rect(x + 1, y + 36, clampi(u->progress * 64 / maxi(u->total, 1), 0, 64), 7, state.video.ink[INK_GREEN]);
			draw_image(RES_COMPLETE, x + 13, y + 37, true);
		} else if (u->type == T_MINE) draw_text(RES_FONT, x + 3, y + 36, INK_YELLOW, strf("%d", u->gold));
	} else if (n > 1) {
		draw_sprite(info, 1 + n, x + 33, y + 23, false, false, false);
		for (int i = 0; i < n; i++) draw_sprite(RES_SPR_ICONS, TYPES[list[i]->type].icon, x + 15 + (i & 1) * 34, y + 10 + (i >> 1) * 22, false, false, false);
		draw_sprite(info, 4 + n, x + 33, y + 23, false, false, false); // borders of the health bars
		for (int i = 0; i < n; i++) draw_bar(x + 2 + (i & 1) * 34, y + 17 + (i >> 1) * 22, 27, 3, list[i]->hp, max_hp(list[i]));
	}

	// command buttons
	for (int i = 0; i < BUTTONS_MAX; i++) {
		const button_t *b = &state.ui.button[i];
		if (!b->action) continue;
		const SDL_Rect r = button_rect(i);
		draw_image(RES_ICON_FRAME + race, r.x, r.y - 1, true);
		draw_sprite(RES_SPR_ICONS, b->icon, r.x + 15, r.y + 10, false, false, false);
		if (hovered_button() == i) draw_rect(r.x, r.y, r.w, r.h, state.video.ink[INK_YELLOW]);
	}

	// status line: tool tips are more important than messages
	const int hover = hovered_button();
	if (state.ui.typing && !state.ui.saves) draw_text(RES_FONT, VIEW_X + 4, VIDEO_HEIGHT - 8, INK_WHITE, strf("msg: %s%s", state.ui.message, state.time.tick & 8 ? "_" : ""));
	else if (state.ui.menu || (state.input.x < VIEW_X && state.input.y >= 187)) draw_text(RES_FONT, VIEW_X + 4, VIDEO_HEIGHT - 8, INK_WHITE, "menu (f10)");
	else if (hover >= 0) {
		const button_t *b = &state.ui.button[hover];
		char line[128];
		SDL_strlcpy(line, TIPS[b->tip], sizeof(line));
		if (b->action == ACT_TRAIN || b->action == ACT_BUILD) SDL_strlcat(line, strf("  (%d/%d)", UNITS[b->arg].gold, UNITS[b->arg].wood), sizeof(line));
		if (b->action == ACT_RESEARCH) SDL_strlcat(line, strf("  (%d)", upgrade_cost(ME, b->arg)), sizeof(line));
		if (b->action == ACT_ROAD || b->action == ACT_WALL) SDL_strlcat(line, strf("  (%d)", b->action == ACT_WALL ? 100 : 50), sizeof(line));
		draw_text(RES_FONT, VIEW_X + 4, VIDEO_HEIGHT - 8, INK_WHITE, line);
	} else draw_text(RES_FONT, VIEW_X + 4, VIDEO_HEIGHT - 8, INK_WHITE, state.ui.status);
}

// draw the result of a mission
static void draw_result(void) {
	const int race = G.race[ME], title = state.ui.won ? RES_WIN : RES_LOSE;
	draw_image(RES_RESULT + race, 0, 0, false);
	draw_image(title, 226 - (int)rd16(res(title), 0) / 2, 50, true);
	const int *rows[6] = { G.killed, G.razed, G.mined, G.trained, G.built, G.chopped };
	for (int i = 0; i < 6; i++) for (int k = 0; k < 2; k++) {
		int others = 0;
		for (int p = 0; p < NEUTRAL; p++) if (p != ME) others += rows[i][p];
		draw_text(RES_FONT, 62 + (i % 3) * 100, 140 + (i / 3) * 32 + k * 9, INK_YELLOW, strf("%d", k ? others : rows[i][ME]));
	}
	if (G.humans > 1) draw_text_center(RES_FONT, 210, 85, INK_WHITE, state.net.message);
}

// draw the room of the mission briefing with its animated characters
static void draw_briefing(void) {
	// pause: heads are moving forth and back and are resting for some ticks, everything else is a loop
	static const struct { uint16_t sprite, x; uint8_t y, race, speed, pause; } parts[] = {
		{ RES_SPR_TORCH_LEFT, 21, 17, 0, 3, 0 }, { RES_SPR_TORCH_RIGHT, 275, 21, 0, 3, 0 },
		{ RES_SPR_KNIGHT, 83, 36, 0, 5, 50 }, { RES_SPR_WIZARD, 207, 29, 0, 4, 0 },
		{ RES_SPR_HEARTH, 141, 68, 1, 3, 0 }, { RES_SPR_CHIEF, 18, 67, 1, 5, 60 }, { RES_SPR_WARRIOR, 202, 52, 1, 5, 25 },
	};
	draw_image(RES_BRIEF + G.race[ME], 0, 0, false);
	for (size_t i = 0; i < SDL_arraysize(parts); i++) {
		if (parts[i].race != G.race[ME]) continue;
		const blob_t b = res(parts[i].sprite);
		const int frames = rd16(b, 0), move = (frames - 1) * parts[i].speed, pause = parts[i].pause;
		int frame;
		if (pause) {
			const int t = state.ui.scroll % ((move + pause) * 2);
			frame = (t < pause ? 0 : t < pause + move ? t - pause : t < pause * 2 + move ? move : (pause + move) * 2 - t) / parts[i].speed;
		} else frame = state.ui.scroll / parts[i].speed % frames;
		draw_sprite(parts[i].sprite, frame, parts[i].x + rd8(b, 2) / 2, parts[i].y + rd8(b, 3) / 2, false, false, false);
	}
}

// return true while the player controls the map, the mouse is kept inside of the window then
static bool is_playing(void) { return state.ui.screen == SCREEN_GAME && !state.ui.menu && !state.ui.options && !state.core.paused; }

// return the direction the map scrolls to because of the mouse at the border of the screen
static bool border_direction(int *dx, int *dy) {
	*dx = *dy = 0;
	if (!is_playing() || state.ui.dragging || state.ui.mini || SDL_GetKeyboardFocus() != state.video.window) return false;
	if (state.input.x <= 0 && G.cam_x > 0) *dx = -1;
	if (state.input.x >= VIDEO_WIDTH - 1 && G.cam_x < MAP_SIZE * TILE - view_w()) *dx = 1;
	if (state.input.y <= 0 && G.cam_y > 0) *dy = -1;
	if (state.input.y >= VIDEO_HEIGHT - 1 && G.cam_y < MAP_SIZE * TILE - view_h()) *dy = 1;
	return *dx || *dy;
}

// draw the current screen
static void draw_screen(void) {
	memset(state.video.shade, 0, sizeof(state.video.shade));
	state.video.zoom = VIDEO_SCALE;
	set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
	switch (state.ui.screen) {
		case SCREEN_FLIC:
			memset(state.video.pixels, nearest_color(0, 0, 0), sizeof(state.video.pixels));
			for (int y = 0; y < state.flic.h; y++) for (int x = 0; x < state.flic.w; x++) pset(state.flic.x + x, state.flic.y + y, state.flic.pixels[y * state.flic.w + x]);
			return;
		case SCREEN_TITLE: case SCREEN_TYPE: case SCREEN_CAMPAIGN:
			draw_image(RES_TITLE, 0, 0, false);
			if (state.ui.saves) draw_saves(); else draw_title_menu();
			break;
		case SCREEN_CUSTOM: draw_image(RES_TITLE, 0, 0, false); fill_rect(80, 6, 160, 134, state.video.ink[INK_BLACK]); draw_custom(); break;
		case SCREEN_MODEM: draw_image(RES_TITLE, 0, 0, false); draw_modem(); break;
		case SCREEN_BRIEFING: {
			draw_briefing();
			const blob_t text = res((G.race[ME] ? RES_BRIEF_ORC : RES_BRIEF_HUMAN) + mission_number());
			draw_text_block(RES_FONT_BIG, 20, VIDEO_HEIGHT - 40 - state.ui.scroll / 6, 280, INK_WHITE, (const char *)text.data, text.size);
			break;
		}
		case SCREEN_RESULT: draw_result(); break;
		case SCREEN_GAME:
			update_fog(); draw_map(); update_buttons(); draw_sidebar();
			if (state.ui.menu) memset(state.video.shade, SHADE_RED, sizeof(state.video.shade));
			if (state.ui.saves) draw_saves();
			else if (state.ui.options) draw_options();
			else if (state.ui.menu) draw_menu();
			break;
	}
	int x, y, dx, dy;
	static const uint8_t arrow[3][3] = { { 7, 0, 1 }, { 6, 0, 2 }, { 5, 4, 3 } };
	const bool target = state.ui.screen == SCREEN_GAME && !state.ui.menu && state.ui.action && mouse_tile(&x, &y);
	if (border_direction(&dx, &dy)) draw_cursor(RES_CURSOR_SCROLL + arrow[dy + 1][dx + 1]);
	else draw_cursor(target ? RES_CURSOR_TARGET + 1 : RES_CURSOR);
}


//==[[ Player Input ]]==================================================================================================

// return the unit on a tile
static unit_t *unit_at(const int x, const int y) {
	if (!on_map(x, y) || !is_seen(ME, cell_at(x, y))) return nullptr;
	unit_t *o = unit_on(cell_at(x, y));
	if (o && is_shown(o)) return o;
	if (!state.options.fog) return nullptr;
	const int i = remembered_at(x, y);
	return i >= 0 && is_standing(i) ? &G.unit[i] : nullptr;
}

// let a unit answer to the player
static void acknowledge(const bool order) {
	const unit_t *u = selected_unit();
	if (!u || u->owner != ME) return;
	if (is_building(u)) play_sound(G.race[ME], SND_CLICK);
	else play_resource(SOUNDS[u->type & 1][(order ? SND_ACK : SND_SELECT) + SDL_rand(order ? 2 : 5)], true);
}

// give an order to all selected units
static void order_selection(const int action, const int arg, const int x, const int y) {
	const unit_t *t = unit_at(x, y), *target;
	const command_t c = { .action = (uint8_t)action, .arg = (uint8_t)arg, .x = (uint8_t)x, .y = (uint8_t)y, .target = t ? handle_of(t) : 0 };
	for (int i = 0, a; i < SELECT_MAX; i++) {
		const unit_t *u = unit_of(state.ui.select[i]);
		if (!u || u->owner != ME || command_order(u, &c, &target, &a) < 0) continue;
		send_command(action, arg, x, y, t);
		acknowledge(true);
		return;
	}
}

// find out what a click with the right button should do
static void smart_order(const int x, const int y) {
	const unit_t *u = selected_unit(), *t = unit_at(x, y);
	if (!u || u->owner != ME || is_building(u)) return;
	int action = ACT_MOVE;
	if (t && t != u && are_enemies(ME, t->owner)) action = ACT_ATTACK;
	else if (on_map(x, y) && G.wall[cell_at(x, y)] && can_fight(u)) action = ACT_ATTACK;
	else if (is_worker(u) && ((t && t->type == T_MINE) || is_tree(x, y))) action = ACT_HARVEST;
	else if (is_worker(u) && t && t->owner == ME && is_building(t) && t->hp < max_hp(t)) action = ACT_REPAIR;
	order_selection(action, 0, x, y);
}

// select units inside of an area given in screen coordinates
static void select_area(const int x1, const int y1, const int x2, const int y2) {
	uint32_t list[SELECT_MAX] = {}; int n = 0;
	const bool click = abs(x2 - x1) <= 3 && abs(y2 - y1) <= 3;
	if (state.input.shift) for (int i = 0; i < SELECT_MAX; i++) {
		const unit_t *u = unit_of(state.ui.select[i]);
		if (u && u->owner == ME && !is_building(u)) list[n++] = state.ui.select[i];
	}
	unit_t *building = nullptr;
	const int d = detail();
	const int left = (mini(x1, x2) - VIEW_X) * d + G.cam_x, top = (mini(y1, y2) - VIEW_Y) * d + G.cam_y;
	const int right = (maxi(x1, x2) - VIEW_X) * d + d - 1 + G.cam_x, bottom = (maxi(y1, y2) - VIEW_Y) * d + d - 1 + G.cam_y;
	if (click) {
		// units are selected by their visible position
		unit_t *hit = nullptr;
		for (int i = 0; i < UNITS_MAX; i++) {
			unit_t *u = &G.unit[i];
			const int x = u->x * TILE + u->ox / 256, y = u->y * TILE + u->oy / 256;
			if (is_alive(u) && !u->hidden && right >= x && bottom >= y && right < x + UNITS[u->type].w * TILE && bottom < y + UNITS[u->type].h * TILE && is_seen(ME, cell_at(u->x, u->y)) && is_shown(u)) hit = u;
		}
		if (hit && state.input.shift) {
			for (int i = 0; i < n; i++) if (list[i] == handle_of(hit)) return;
			if (hit->owner == ME && !is_building(hit) && n < SELECT_MAX) list[n++] = handle_of(hit);
		} else if (hit) { list[0] = handle_of(hit); n = 1; }
	} else for (int i = 0; i < UNITS_MAX && n < SELECT_MAX; i++) {
		unit_t *u = &G.unit[i];
		if (!is_alive(u) || u->hidden || u->owner != ME) continue;
		const int x = u->x * TILE + 8, y = u->y * TILE + 8;
		if (x < left || y < top || x > right || y > bottom) continue;
		if (is_building(u)) { building = u; continue; }
		bool known = false;
		for (int k = 0; k < n; k++) known |= list[k] == handle_of(u);
		if (!known) list[n++] = handle_of(u);
	}
	if (!n && building) list[n++] = handle_of(building);
	memcpy(state.ui.select, list, sizeof(list));
	state.ui.page = 0;
	acknowledge(false);
}

// forget the command waiting for a target and leave the sub menu
static void cancel_action(void) {
	state.ui.action = ACT_NONE; state.ui.page = 0;
}

// execute a sidebar button
static void press_button(const int i) {
	if (i < 0 || !state.ui.button[i].action) return;
	const button_t b = state.ui.button[i];
	unit_t *u = selected_unit();
	play_sound(G.race[ME], SND_CLICK);
	switch (b.action) {
		case ACT_STOP: case ACT_RETURN: case ACT_TRAIN: case ACT_RESEARCH: send_command(b.action, b.arg, 0, 0, nullptr); break;
		case ACT_BASIC: state.ui.page = 1; break;
		case ACT_ADVANCED: state.ui.page = 2; break;
		case ACT_CANCEL:
			if (state.ui.action) state.ui.action = ACT_NONE;
			else if (state.ui.page) state.ui.page = 0;
			else if (u && u->job) send_command(ACT_CANCEL, 0, 0, 0, nullptr);
			break;
		default: state.ui.action = b.action; state.ui.arg = b.arg; break;
	}
}

// handle a mouse click inside of the game
static void game_click(const bool right) {
	int x, y;
	const bool inside = mouse_tile(&x, &y);
	const bool minimap = mouse_in(MINI_X, MINI_Y, MAP_SIZE, MAP_SIZE);
	if (minimap) { x = state.input.x - MINI_X; y = state.input.y - MINI_Y; }
	if (right) {
		if (state.ui.action || state.ui.page) cancel_action();
		else if (inside || minimap) smart_order(x, y);
		return;
	}
	if ((inside || minimap) && state.ui.action) {
		const int action = state.ui.action;
		if (action == ACT_ROAD || action == ACT_WALL) { if (inside) send_command(action, 0, x, y, nullptr); return; }
		if (action == ACT_BUILD) {
			const char *error = placement_error(ME, state.ui.arg, x, y, selected_unit());
			if (error) { deny(ME, error); return; }
		}
		order_selection(action, state.ui.arg, x, y);
		cancel_action();
		return;
	}
	if (inside) { state.ui.dragging = true; state.ui.drag_x = state.input.x; state.ui.drag_y = state.input.y; return; }
	if (minimap) { state.ui.mini = true; return; }
	if (on_menu_button()) { open_menu(); play_sound(G.race[ME], SND_CLICK); return; }
	update_buttons();
	press_button(hovered_button());
}

// handle a mouse button on all screens
static void handle_click(const bool right) {
	if (state.ui.saves) { saves_select(right ? SAVE_SLOTS : draw_saves()); return; }
	switch (state.ui.screen) {
		case SCREEN_FLIC: if (right || !flic_next()) end_flic(); break;
		case SCREEN_TITLE: case SCREEN_TYPE: case SCREEN_CAMPAIGN: menu_select(draw_title_menu()); break;
		case SCREEN_CUSTOM: {
			const int i = draw_custom();
			if (right) open_title();
			else if (i >= 100) state.ui.race = i - 100;
			else if (i >= 0) start_scenario(RES_CUSTOM + i, state.ui.race);
			break;
		}
		case SCREEN_MODEM: modem_select(right ? MODEM_CANCEL : draw_modem()); break;
		case SCREEN_BRIEFING: stop_sounds(); set_game_palette(G.tileset); state.ui.screen = SCREEN_GAME; break;
		case SCREEN_RESULT: next_scenario(); break;
		case SCREEN_GAME:
			if (state.ui.options) options_select(right ? OPT_CANCEL : draw_options());
			else if (state.ui.menu) menu_select(draw_menu());
			else game_click(right);
			break;
	}
}

// execute a cheat code, returns false when the text is something else
static bool run_cheat(const char *text) {
	if (!SDL_strcasecmp(text, "corwin of amber")) { state.cheat.enabled = true; return true; }
	if (!state.cheat.enabled || G.humans > 1) return false;
	int level = 0, used = 0;
	if (!SDL_strcasecmp(text, "pot of gold")) { G.gold[ME] += 10000; G.wood[ME] += 5000; }
	else if (!SDL_strcasecmp(text, "eye of newt")) { for (int i = UP_SCORPION; i <= UP_INVISIBLE; i++) G.upgrade[ME][i] = 1; }
	else if (!SDL_strcasecmp(text, "iron forge")) G.upgrade[ME][UP_ARROW] = G.upgrade[ME][UP_SWORD] = G.upgrade[ME][UP_HORSE] = G.upgrade[ME][UP_SHIELD] = 2;
	else if (!SDL_strcasecmp(text, "hurry up guys")) state.cheat.hurry = !state.cheat.hurry;
	else if (!SDL_strcasecmp(text, "there can be only one")) state.cheat.invincible = !state.cheat.invincible;
	else if (!SDL_strcasecmp(text, "sally shears")) for (int i = 0; i < MAP_CELLS; i++) G.seen[i] |= (uint8_t)(1 << ME);
	else if (!SDL_strcasecmp(text, "yours truly")) finish_mission(true);
	else if (!SDL_strcasecmp(text, "crushing defeat")) finish_mission(false);
	else if (!SDL_strcasecmp(text, "ides of march")) {
		stop_sounds();
		play_finale(true);
	} else {
		// jump to a mission: the name of the race and a number
		const bool orc = !SDL_strncasecmp(text, "orc ", 4), human = !SDL_strncasecmp(text, "human ", 6);
		if (!orc && !human) return false;
		text += orc ? 4 : 6;
		if (SDL_sscanf(text, "%d%n", &level, &used) != 1 || text[used] || level < 1 || level > 12) return false;
		start_scenario(RES_SCENARIO + (level - 1) * 2 + orc, orc);
	}
	return true;
}

// add typed characters to the message line or the address
static void handle_text(const char *text) {
	if (!state.ui.typing) return;
	const bool modem = state.ui.screen == SCREEN_MODEM;
	char *line = modem ? state.options.address : state.ui.message;
	const size_t size = modem ? sizeof(state.options.address) : state.ui.saves ? SAVE_NAME : sizeof(state.ui.message);
	size_t n = strlen(line);
	for (; *text; text++) if (*text >= (modem ? 33 : 32) && *text < 127 && *text != '@' && n < size - 1) line[n++] = *text;
	line[n] = 0;
}

// handle a key press
static void handle_key(const SDL_Keycode key) {
	if (state.ui.typing && state.ui.screen == SCREEN_MODEM) {
		const size_t n = strlen(state.options.address);
		if (key == SDLK_BACKSPACE && n) state.options.address[n - 1] = 0;
		if (key == SDLK_V && (SDL_GetModState() & (SDL_KMOD_CTRL | SDL_KMOD_GUI))) { char *text = SDL_GetClipboardText(); if (text) handle_text(text); SDL_free(text); }
		if (key == SDLK_ESCAPE) set_typing(false);
		if (is_enter(key)) modem_select(MODEM_OK);
		return;
	}
	if (state.ui.typing && !state.ui.saves) {
		const size_t n = strlen(state.ui.message);
		if (key == SDLK_BACKSPACE && n) state.ui.message[n - 1] = 0;
		if (key == SDLK_ESCAPE) set_typing(false);
		if (is_enter(key)) {
			char text[sizeof(state.ui.message)];
			size_t k = 0;
			// ignore superfluous spaces
			for (const char *c = state.ui.message; *c; c++) if (*c != ' ' || (k && text[k - 1] != ' ')) text[k++] = *c;
			if (k && text[k - 1] == ' ') k--;
			text[k] = 0;
			set_typing(false);
			if (!k) return;
			const bool ok = run_cheat(text);
			play_sound(G.race[ME], ok ? SND_DONE : SND_CANCEL);
			show_status(ok ? "Cheat accepted" : state.cheat.enabled ? "Unknown cheat" : "Cheats are not enabled");
		}
		return;
	}
	const int screen = state.ui.screen;
	if (screen == SCREEN_GAME) update_buttons();
	if (key == SDLK_F11) { SDL_SetWindowFullscreen(state.video.window, !(SDL_GetWindowFlags(state.video.window) & SDL_WINDOW_FULLSCREEN)); return; }
	if (state.input.ctrl) {
		if (key == SDLK_M) state.options.mute_music = !state.options.mute_music;
		if (key == SDLK_S) { state.options.mute_sound = !state.options.mute_sound; stop_sounds(); }
		if (key == SDLK_X) state.core.running = false;
		return;
	}
	if (state.ui.saves) { saves_key(key); return; }
	if ((screen == SCREEN_CUSTOM || screen == SCREEN_TYPE || screen == SCREEN_CAMPAIGN) && key == SDLK_ESCAPE) { open_title(); return; }
	if (screen == SCREEN_MODEM) {
		if (key == SDLK_C || key == SDLK_ESCAPE) modem_select(MODEM_CANCEL);
		else if (state.net.status != LINK_OFF) return;
		else if (key == SDLK_O || is_enter(key)) modem_select(MODEM_OK);
		else if (key == SDLK_D) modem_select(MODEM_MODE * 2 + 1);
		else if (key == SDLK_R) modem_select(MODEM_RACE * 2 + 1);
		else if (key == SDLK_M && state.net.answer) modem_select(MODEM_MAP * 2 + 1);
		else if (key == SDLK_P && !state.net.answer) modem_select(MODEM_PHONE);
		return;
	}
	if (screen == SCREEN_FLIC && (key == SDLK_ESCAPE || key == SDLK_SPACE || is_enter(key))) { end_flic(); return; }
	if ((screen == SCREEN_BRIEFING || screen == SCREEN_RESULT) && (key == SDLK_ESCAPE || key == SDLK_SPACE || is_enter(key))) { handle_click(false); return; }

	if (state.ui.options) {
		if (key == SDLK_G) change_option(OPT_SPEED, 1, true);
		if (key == SDLK_M) change_option(OPT_MUSIC, 1, true);
		if (key == SDLK_S) { change_option(OPT_SOUND, 1, true); play_sound(G.race[ME], SND_CLICK); }
		if (key == SDLK_U) change_option(OPT_MOUSE, 1, true);
		if (key == SDLK_K) change_option(OPT_KEYS, 1, true);
		if (key == SDLK_H) options_select(OPT_HIRES);
		if (key == SDLK_F) options_select(OPT_FOG);
		if (key == SDLK_O || is_enter(key)) options_select(OPT_OK);
		if (key == SDLK_C || key == SDLK_ESCAPE || key == SDLK_F10) options_select(OPT_CANCEL);
		return;
	}

	// menu entries are using the highlighted character
	const char *item[8];
	const int n = menu_items(item);
	for (int i = 0; i < n; i++) {
		const char *hot = strstr(item[i], "@1");
		if (hot && (SDL_Keycode)SDL_tolower(hot[2]) == key) { menu_select(i); return; }
	}
	if (screen != SCREEN_GAME) return;
	if (key == SDLK_F10) { if (state.ui.menu) state.ui.menu = false; else open_menu(); return; }
	if (key == SDLK_ESCAPE) {
		if (state.ui.menu) state.ui.menu = false;
		else if (state.ui.action || state.ui.page) cancel_action();
		else open_menu();
		return;
	}
	if (state.ui.menu) return;
	if (is_enter(key)) { set_typing(true); return; }
	if (key == SDLK_PLUS || key == SDLK_EQUALS || key == SDLK_KP_PLUS) set_speed(1);
	if (key == SDLK_MINUS || key == SDLK_KP_MINUS) set_speed(-1);
	if (key == SDLK_F5) open_saves(SAVES_SAVE);
	if (key == SDLK_F9) open_saves(SAVES_LOAD);
	if (key == SDLK_F8) {
		// the mission text of the scenario may contain several lines
		const blob_t b = res(G.scenario);
		char line[96] = {}; size_t k = 0;
		for (size_t i = rd16(b, 0x94); rd16(b, 0x94) && i < b.size && b.data[i] && k < sizeof(line) - 1; i++) line[k++] = b.data[i] < 32 ? ' ' : (char)b.data[i];
		show_status(line);
		return;
	}
	if (key == SDLK_C) {
		const unit_t *u = selected_unit();
		if (u) { move_camera(u->x * TILE - view_w() / 2, u->y * TILE - view_h() / 2); return; }
	}
	for (int i = 0; i < BUTTONS_MAX; i++) if (state.ui.button[i].key && (SDL_Keycode)state.ui.button[i].key == key) { press_button(i); return; }
}

// scroll the map with keyboard and mouse
static void update_scrolling(void) {
	const int keys = SCROLLS[state.options.value[OPT_KEYS]], mouse = SCROLLS[state.options.value[OPT_MOUSE]];
	int dx, dy, step[4]; // up, down, left and right
	border_direction(&dx, &dy);
	const bool border[4] = { dy < 0, dy > 0, dx < 0, dx > 0 };
	for (int i = 0; i < 4; i++) step[i] = maxi(state.input.scroll[i] ? keys : 0, border[i] ? mouse : 0);
	if (state.ui.mini && state.input.left) move_camera((state.input.x - MINI_X) * TILE - view_w() / 2, (state.input.y - MINI_Y) * TILE - view_h() / 2);
	else move_camera(G.cam_x + step[3] - step[2], G.cam_y + step[1] - step[0]);
}


//==[[ SDL Lifecycle Routines ]]========================================================================================

// animate water by rotating parts of the palette
static void cycle_colors(const int first, const int count) {
	uint8_t last[3];
	memcpy(last, state.video.rgb[first + count - 1], 3);
	memmove(state.video.rgb[first + 1], state.video.rgb[first], (size_t)(count - 1) * 3);
	memcpy(state.video.rgb[first], last, 3);
}

// advance everything by a single tick
static void update_tick(void) {
	state.time.tick++;
	switch (state.ui.screen) {
		case SCREEN_FLIC:
			for (state.flic.wait -= TICK_TIME; state.flic.wait <= 0; state.flic.wait += state.flic.delay) {
				if (state.flic.frame++ < state.flic.frames) flic_decode();
				else if (!flic_next()) { end_flic(); return; }
			}
			break;
		case SCREEN_BRIEFING: state.ui.scroll++; break;
		case SCREEN_GAME:
			if (state.ui.menu && !is_online()) break;
			if (!state.ui.menu) update_scrolling();
			if (state.time.tick % 5 == 0) { cycle_colors(114, 6); cycle_colors(121, 6); }
			for (state.time.fraction += SPEEDS[is_online() ? state.net.speed : state.options.value[OPT_SPEED]]; state.time.fraction >= 100 && state.ui.screen == SCREEN_GAME; state.time.fraction -= 100) {
				if (!net_tick()) { state.time.fraction = 100; break; }
				update_game();
			}
			break;
	}
}

// check if everything stands still because the window is in the background, a shared game has to go on
static bool is_halted(void) { return state.core.paused && !is_online(); }

// update the timers and run the game ticks
static void update_ticks(void) {
	const uint64_t now = SDL_GetTicks();
	// don't try to catch up after being paused
	state.time.accu += is_halted() ? 0 : SDL_min(now - state.time.last, 250);
	state.time.last = now;
	while ((state.time.accu >= TICK_TIME) && state.core.running) {
		update_tick();
		state.time.accu -= TICK_TIME;
	}
}

// update audio stream
static void update_audio(void) {
	int16_t samples[AUDIO_CHUNK];
	while (!is_halted() && SDL_GetAudioStreamQueued(state.audio.stream) < AUDIO_BUFFER * (int)sizeof(int16_t)) {
		mix_audio(samples, AUDIO_CHUNK);
		if (!SDL_PutAudioStreamData(state.audio.stream, samples, sizeof(samples))) fail("SDL_PutAudioStreamData() error: %s", SDL_GetError());
	}
}

// convert the 8 bit frame buffer
static void convert_pixels(void) {
	uint32_t palette[SHADES][256]; // normal colors, shades of red and of the fog
	for (int i = 0; i < 256; i++) {
		const uint32_t red = state.video.rgb[i][0], green = state.video.rgb[i][1], blue = state.video.rgb[i][2];
		palette[0][i] = (red << 24) | (green << 16) | (blue << 8) | 255;
		palette[SHADE_RED][i] = ((red * 27 + green * 58 + blue * 9) / 100 << 24) | 255;
		for (int k = 1; k <= FOG_LEVELS; k++) { // down to half of the brightness
			const uint32_t light = 2 * FOG_LEVELS - k;
			palette[SHADE_RED + k][i] = (red * light / (2 * FOG_LEVELS) << 24) | (green * light / (2 * FOG_LEVELS) << 16) | (blue * light / (2 * FOG_LEVELS) << 8) | 255;
		}
	}
	for (int i = 0; i < VIDEO_WIDTH * VIDEO_HEIGHT * VIDEO_SCALE * VIDEO_SCALE; i++) state.video.output[i] = palette[state.video.shade[i]][state.video.pixels[i]];
}

// update the video screen
static void update_video(void) {
	// only use the movement of the mouse while playing: it stays at the border to scroll the map and the system never shows its resize cursor
	if (SDL_GetWindowRelativeMouseMode(state.video.window) != is_playing()) SDL_SetWindowRelativeMouseMode(state.video.window, is_playing());
	draw_screen();
	convert_pixels();
	if (!SDL_UpdateTexture(state.video.texture, nullptr, state.video.output, VIDEO_WIDTH * VIDEO_SCALE * sizeof(uint32_t))) fail("SDL_UpdateTexture() error: %s", SDL_GetError());
	if (!SDL_RenderClear(state.video.renderer)) fail("SDL_RenderClear() error: %s", SDL_GetError());
	if (!SDL_RenderTexture(state.video.renderer, state.video.texture, nullptr, nullptr)) fail("SDL_RenderTexture() error: %s", SDL_GetError());
	if (!SDL_RenderPresent(state.video.renderer)) fail("SDL_RenderPresent() error: %s", SDL_GetError());
}

// run without a window: simulate a scenario and write a screenshot
static void run_test(void) {
	start_scenario(state.test.scenario, 0);
	for (int i = 0; i < state.test.ticks && state.ui.screen == SCREEN_GAME; i++) update_game();
	int units[PLAYERS] = {};
	for (int i = 0; i < UNITS_MAX; i++) if (is_alive(&G.unit[i])) units[G.unit[i].owner]++;
	printf("scenario %d tick %u screen %d won %d units %d/%d/%d/%d/%d gold %d/%d wood %d/%d mined %d/%d kills %d/%d built %d/%d\n", G.scenario, G.clock, state.ui.screen, state.ui.won,
		units[0], units[1], units[2], units[3], units[4], G.gold[0], G.gold[1], G.wood[0], G.wood[1], G.mined[0], G.mined[1], G.killed[0], G.killed[1], G.built[0], G.built[1]);
	if (!state.test.shot) return;
	for (int i = 0; i < UNITS_MAX && !state.ui.select[0]; i++) if (is_alive(&G.unit[i]) && !G.unit[i].owner && !G.unit[i].hidden) state.ui.select[0] = handle_of(&G.unit[i]);
	draw_screen();
	convert_pixels();
	SDL_Surface *s = SDL_CreateSurfaceFrom(VIDEO_WIDTH * VIDEO_SCALE, VIDEO_HEIGHT * VIDEO_SCALE, SDL_PIXELFORMAT_RGBA8888, state.video.output, VIDEO_WIDTH * VIDEO_SCALE * sizeof(uint32_t));
	if (!s || !SDL_SaveBMP(s, state.test.shot)) fail("Could not write screenshot: %s", SDL_GetError());
	SDL_DestroySurface(s);
}

// initialize the whole engine
SDL_AppResult SDL_AppInit(void **appstate, int argc, char **argv) {
	(void)appstate;

	// core system
	state = (struct state_t){ .core.running = true, .input = { .x = VIDEO_WIDTH / 2, .y = VIDEO_HEIGHT / 2 }, .options.value = { SPEED_NORMAL, 100, 100, SCROLL_NORMAL, SCROLL_NORMAL }, .music.track = -1, .net.port = NET_PORT };
	if (setjmp(state.core.error)) return SDL_APP_FAILURE;

	// usage: war1 [-host <scenario> | -join <address>] [-orc] [-port <port>]
	//        war1 -test <scenario> <ticks> [-shot <file.bmp>] [-auto]
	const char *join = nullptr; int host = 0, race = 0;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "-test") && i + 2 < argc) { state.test.scenario = atoi(argv[i + 1]); state.test.ticks = atoi(argv[i + 2]); i += 2; }
		else if (!strcmp(argv[i], "-shot") && i + 1 < argc) state.test.shot = argv[++i];
		else if (!strcmp(argv[i], "-auto")) state.test.autoplay = true;
		else if (!strcmp(argv[i], "-host") && i + 1 < argc) host = clampi(atoi(argv[++i]), RES_CUSTOM, RES_CUSTOM + MAPS_SHARED - 1);
		else if (!strcmp(argv[i], "-join") && i + 1 < argc) join = argv[++i];
		else if (!strcmp(argv[i], "-port") && i + 1 < argc) state.net.port = clampi(atoi(argv[++i]), 1, 65535);
		else if (!strcmp(argv[i], "-orc")) race = 1;
	}

	// original data
	open_archive();
	if (!state.test.scenario) load_options();
	if (state.test.scenario) { state.options.mute_sound = true; run_test(); return SDL_APP_SUCCESS; }
	if (!SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_EVENTS)) fail("SDL_Init() error: %s", SDL_GetError());

	// determine best window resolution for this computer
	const SDL_DisplayMode *dm = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
	int w = VIDEO_WIDTH, h = SCREEN_HEIGHT;
	if (dm) {
		const int factor = maxi(mini((dm->w * 0.8f) / VIDEO_WIDTH, (dm->h * 0.8f) / SCREEN_HEIGHT), 1);
		w *= factor; h *= factor;
	}

	// initialize the video system
	SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, "1"); // keep the usual speed of the mouse
	if (!(state.video.window = SDL_CreateWindow("war1", w, h, SDL_WINDOW_RESIZABLE))) fail("SDL_CreateWindow() error: %s", SDL_GetError());
	if (!(state.video.renderer = SDL_CreateRenderer(state.video.window, nullptr))) fail("SDL_CreateRenderer() error: %s", SDL_GetError());
	if (!(state.video.texture = SDL_CreateTexture(state.video.renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, VIDEO_WIDTH * VIDEO_SCALE, VIDEO_HEIGHT * VIDEO_SCALE))) fail("SDL_CreateTexture() error: %s", SDL_GetError());
	SDL_SetRenderVSync(state.video.renderer, 1);
	if (!SDL_SetRenderLogicalPresentation(state.video.renderer, VIDEO_WIDTH, SCREEN_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX)) fail("SDL_SetRenderLogicalPresentation() error: %s", SDL_GetError());
	if (!SDL_SetTextureScaleMode(state.video.texture, SDL_SCALEMODE_PIXELART)) fail("SDL_SetTextureScaleMode() error: %s", SDL_GetError());
	SDL_HideCursor();

	// initialize audio system
	const SDL_AudioSpec have = { .format = SDL_AUDIO_S16, .freq = AUDIO_RATE, .channels = 1 };
	if (!(state.audio.device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr))) fail("SDL_OpenAudioDevice() error: %s", SDL_GetError());
	if (!(state.audio.stream = SDL_CreateAudioStream(&have, nullptr))) fail("SDL_CreateAudioStream() error: %s", SDL_GetError());
	if (!SDL_BindAudioStream(state.audio.device, state.audio.stream)) fail("SDL_BindAudioStream() error: %s", SDL_GetError());

	// start with the intro or go straight to another player
	state.net.ready = NET_Init();
	if (host || join) {
		open_modem();
		if (join) SDL_strlcpy(state.options.address, join, sizeof(state.options.address));
		if (host) net_host(host, race); else net_join(join, race);
	} else {
		flic_queue("TITLE.WAR");
		start_flics(SCREEN_TITLE);
	}
	state.time.last = SDL_GetTicks();
	return SDL_APP_CONTINUE;
}

// shutdown the whole engine
void SDL_AppQuit(void *appstate, SDL_AppResult result) {
	(void)appstate;
	if ((result == SDL_APP_FAILURE) && state.core.message[0]) {
		fprintf(stderr, "%s\n", state.core.message);
		// errors could happen before the window exists, the headless test mode must not wait for anyone
		if (!state.test.scenario) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Error!", state.core.message, state.video.window);
	}
	net_leave();
	if (state.net.ready) NET_Quit();
	if (state.audio.stream) SDL_DestroyAudioStream(state.audio.stream);
	if (state.audio.device) SDL_CloseAudioDevice(state.audio.device);
	if (state.video.texture) SDL_DestroyTexture(state.video.texture);
	if (state.video.renderer) SDL_DestroyRenderer(state.video.renderer);
	if (state.video.window) SDL_DestroyWindow(state.video.window);
	for (int i = 0; i < state.data.count; i++) {
		// uncompressed resources are part of the archive
		const uint8_t *data = state.data.entry[i].data, *file = state.data.file.data;
		if (data && (data < file || data >= file + state.data.file.size)) SDL_free((void *)data);
	}
	SDL_free((void *)state.flic.file.data);
	SDL_free((void *)state.data.file.data);
	SDL_Quit();
}

// convert a position on the 4:3 screen to video pixels
static void set_mouse(const float x, const float y) {
	state.input.x = clampi((int)floorf(x), 0, VIDEO_WIDTH - 1);
	state.input.y = clampi((int)floorf(y * VIDEO_HEIGHT / SCREEN_HEIGHT), 0, VIDEO_HEIGHT - 1);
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
			memset(state.input.scroll, 0, sizeof(state.input.scroll));
			state.input.left = state.input.right = state.ui.dragging = state.ui.mini = false;
			SDL_SetTextureColorMod(state.video.texture, 127, 127, 127);
			break;
		case SDL_EVENT_WINDOW_FOCUS_GAINED:
			state.core.paused = false;
			SDL_SetTextureColorMod(state.video.texture, 255, 255, 255);
			break;
		case SDL_EVENT_MOUSE_MOTION: {
			set_mouse(event->motion.x, event->motion.y);
			break;
		}
		case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
			const bool right = event->button.button == SDL_BUTTON_RIGHT;
			if (!right && event->button.button != SDL_BUTTON_LEFT) break;
			set_mouse(event->button.x, event->button.y);
			if (right) state.input.right = event->button.down; else state.input.left = event->button.down;
			if (event->button.down) handle_click(right);
			else if (!right) {
				state.ui.mini = false;
				if (state.ui.dragging && state.ui.screen == SCREEN_GAME) select_area(state.ui.drag_x, state.ui.drag_y, state.input.x, state.input.y);
				state.ui.dragging = false;
			}
			break;
		}
		case SDL_EVENT_TEXT_INPUT: handle_text(event->text.text); break;
		case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
			state.input.shift = event->key.mod & SDL_KMOD_SHIFT; state.input.ctrl = event->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT);
			switch (event->key.key) {
				case SDLK_UP: state.input.scroll[0] = event->key.down; break;
				case SDLK_DOWN: state.input.scroll[1] = event->key.down; break;
				case SDLK_LEFT: state.input.scroll[2] = event->key.down; break;
				case SDLK_RIGHT: state.input.scroll[3] = event->key.down; break;
				default: if (event->key.down && (!event->key.repeat || state.ui.typing)) handle_key(event->key.key); break;
			}
			break;
	}
	return SDL_APP_CONTINUE;
}

// handle a single frame
SDL_AppResult SDL_AppIterate(void *appstate) {
	(void)appstate;
	if (state.core.message[0]) return SDL_APP_FAILURE;
	if (!state.core.running) return SDL_APP_SUCCESS;
	if (setjmp(state.core.error)) return SDL_APP_FAILURE;
	update_net();
	update_ticks();
	update_audio();
	update_video();
	return SDL_APP_CONTINUE;
}
