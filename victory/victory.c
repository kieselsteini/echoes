/*
========================================================================================================================

	victory.c - a reimplementation of the MS-DOS game "Victory" published by TopWare

	All graphics, sounds, music, texts and levels are decoded directly from the files of the original game.

	The duel for two players (TCP/IP) is an addition, its maps are part of this file.

	usage: victory [path to the original game files]

	Without a path the files are searched in the current directory, ./data, next to the program and in the
	preferences directory. Save games and settings are stored in the preferences directory.

========================================================================================================================
*/
//==[[ Headers / Defines / Types / State ]]=============================================================================

// standard C headers
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>

// SDL3 headers
#include <SDL3/SDL.h>
#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL_main.h>
#include <SDL3_net/SDL_net.h>

// various defines for engine
enum {
	TICK_RATE = 50, // timer ticks per second (same as the original timer interrupt)
	TICK_TIME = 1000 / TICK_RATE, // time for a single timer tick
	TICK_LIMIT = 250, // maximum time in milliseconds to catch up

	VIDEO_WIDTH = 320, // video width in pixels
	VIDEO_HEIGHT = 200, // video height in pixels
	VIDEO_ASPECT = 240, // displayed height, the pixels of a 4:3 monitor are not square
	VIDEO_SCALE = 2, // highest resolution (multiple of the original resolution)
	VIDEO_SHADES = 4, // number of steps to the darkest color inside the fog of war
	VIDEO_DARK = 50, // brightness of the darkest step in percent
	VIDEO_FADE = 20, // ticks for a complete palette fade

	AUDIO_RATE = 22050, // audio mixing rate
	AUDIO_BUFFER = 1024, // samples per mixed chunk
	AUDIO_QUEUE = 1024 * 4, // number of bytes to keep queued
	AUDIO_SOUNDS = 56, // number of sound effects (1-55)
	AUDIO_VOICES = 8, // number of sound effects at the same time (the original has only one), the first voice is used for answers
	AUDIO_COPIES = 3, // how often the same sound effect overlaps
	AUDIO_KNEE = 20000, // louder parts of the mix are compressed

	SHEET_COUNT = 15, // number of full screen pictures
	SHEET_STRIDE = 319, // bytes per line in the picture files
	SHEET_BLOCK = 33000, // size of half a picture in GRAF.DAT
	SHEET_HEADER = 6, // size of a picture header

	MAP_SIZE = 66, // map size including the border
	MAP_MAX = 64, // last usable tile
	TILE_W = 16, TILE_H = 14, // size of a tile in pixels
	VIEW_X = 11, VIEW_Y = 8, // position of the play field on the screen
	VIEW_W = 16, VIEW_H = 13, // size of the play field in tiles (original resolution)

	MOVER_COUNT = 40, // free standing movers per side (0 is unused)
	HOUSE_COUNT = 20, // houses per side
	HOUSE_MOVERS = 6, // movers per house
	NR_FREE = HOUSE_COUNT, // "house number" of free standing movers
	HOUSE_SIGHT = 4, // houses can see this number of tiles
	SIGHT_FIGHT = 25, // steps a fight or a new building is visible inside the fog of war
	SIGHT_VISION = 125, // steps the vision of a priest lasts
	PATH_STEPS = 6, // steps calculated in advance
	PATH_LIMIT = 10, // number of path searches per side and step
	GROUP_COUNT = 10, // number of hot key groups
	MOVER_SLOTS = HOUSE_COUNT * HOUSE_MOVERS + MOVER_COUNT, // all movers of a side, houses first
	ORDER_MEMBERS = (MOVER_SLOTS + 7) / 8, // bytes for a set of movers

	LEVEL_COUNT = 25, // levels in the campaign
	LEVEL_FIRST = 15, // the first level
	SAVE_COUNT = 4, // number of save games
	SAVE_NAME = 12, // length of a save game name
	SAVE_SIZE = 45628, // size of a save game
	TEXT_LINES = 32, // maximum lines on a text screen

	NET_PORT = 7777, // TCP port for a duel
	NET_VERSION = 2, // both players need the same version
	NET_MAPS = 3, // number of maps for a duel
	NET_LATENCY = 200, // milliseconds between giving and executing an order
	NET_RING = 32, // number of steps to store (more than two times the maximum delay)
	NET_DELAY_MAX = 10, // maximum delay in steps
	NET_HEADER = 3, // type and length of a message
	NET_ORDER = 36, // size of an order message
	NET_LIMIT = 8192, // maximum size of a message
};

// important palette entries
enum {
	COL_BLACK = 0x01, COL_PLAYER = 0x26, COL_MENU = 0x4f, COL_ENEMY = 0x84, COL_YELLOW = 0xb5, COL_WHITE = 0xff,
};

// values in the "place" layer of the map
enum {
	PLACE_FREE = 0, PLACE_WATER = 1, PLACE_BRIDGE = 2, PLACE_BLOCKED = 10,
	PLACE_PLAYER = 0x100, PLACE_ENEMY = 0x200, PLACE_THING = 0x300, // side is stored in the upper byte
};

// values in the "terrain" layer of the map
enum {
	TERRAIN_GRASS = 8, TERRAIN_EARTH = 0x16, TERRAIN_ROAD = 0x23, TERRAIN_BRIDGE = 0x2e, TERRAIN_STUMP = 0x46,
	TERRAIN_WATER = 0x4a, TERRAIN_TREE = 0x71, TERRAIN_DEAD_TREE = 0x77, TERRAIN_BASE = 0x7f, TERRAIN_HEAL = 0x100, TERRAIN_RUIN = 0x101,
	TERRAIN_FENCE = 0x10a, TERRAIN_FENCE_BASE = 0x115, TERRAIN_POTION = 0x12c, TERRAIN_GOAL = 0x12d,
};

// values in the "seen" layer of the map (visibility, fire, falling trees and construction work)
enum {
	SEEN_NO = 0, SEEN_YES = 1, SEEN_ASH = 3, SEEN_FIRE_END = 0x46, SEEN_FIRE = 0x64, SEEN_FELL_END = 0xbe, SEEN_FELL = 0xc8,
	SEEN_WORK = 0xdc, SEEN_WORK_DONE = 0xe1,
};

// mover types
enum { COW, AXEMAN, ARCHER, PRIESTESS, PRIEST, SWORDSMAN, SPEARMAN, COMMANDER, BEAR, SNAKE, MOVER_TYPES };

// mover commands
enum {
	CMD_STAND = 0, CMD_MOVE = 1, CMD_ATTACK = 2, CMD_GUARD = 5, CMD_GUARD_ATTACK = 6, CMD_STORM = 7, CMD_BUILD = 8, CMD_SHIELD = 9,
	COW_GRAZE = 2, COW_HOME = 3, COW_MILK = 4, COW_FLEE = 5, COW_WAIT = 6,
};

// house types and states
enum { HOUSE_MAIN = 1, HOUSE_BARN, HOUSE_HUNTER, HOUSE_PRIEST, HOUSE_FIGHTER, HOUSE_KNIGHT };
enum { HOUSE_NONE, HOUSE_DONE, HOUSE_RUIN, HOUSE_HALF, HOUSE_BASE };

// orders of a player
enum { ORDER_HOUSE, ORDER_MOVER, ORDER_BUILD, ORDER_GROUP, ORDER_NONE = 5 };

// input modes on the play field (2-8 are the things to build)
enum { MODE_SELECT = 1, MODE_ROAD, MODE_FENCE, MODE_BARN, MODE_KNIGHT = 8, MODE_MOVE = 10, MODE_ATTACK, MODE_WORK, MODE_STORM };

// states of the network connection
enum { LINK_OFF, LINK_LISTEN, LINK_RESOLVE, LINK_CONNECT, LINK_HELLO, LINK_PLAY, LINK_CLOSE };

// network messages
enum { MSG_HELLO = 1, MSG_START, MSG_ORDER, MSG_QUIT, MSG_END, MSG_DIFF };

// scenes and text modes
enum {
	SCENE_LOGO, SCENE_TITLE, SCENE_TEXT, SCENE_MAP, SCENE_GAME, SCENE_MENU, SCENE_QUIT, SCENE_LOAD, SCENE_SAVE, SCENE_OPTIONS,
	SCENE_DUEL, SCENE_HOST, SCENE_JOIN, SCENE_WAIT,
};
enum { TEXT_BRIEFING, TEXT_VICTORY, TEXT_DEFEAT, TEXT_STORY };

// flags for drawing sprites
enum { DRAW_SOLID = 0, DRAW_MASK = 1, DRAW_FLIP = 2 };

#define WINDOW_TITLE "Victory" // default window title
#define WINDOW_SCALE 0.8f // scaling factor for window to desktop size

// a rectangle in one of the pictures
typedef struct sprite_t {
	int sheet, x, y, w, h;
} sprite_t;

// a missile or a hit on its way
typedef struct shot_t {
	int x, y, tx, ty, dx, dy; // position in pixels, target tile and speed in pixels
	int type, steps, phase, damage, frame; // frame is 0 when invisible, otherwise direction + 1
} shot_t;

// everything which moves
typedef struct mover_t {
	bool selected;
	int id, exist, side, type; // exist: 0 = no, 1 = yes, 2 = dead
	int hp, maxhp, magic, armour, shield, damage, sight, range;
	int cmd, next, target, keep; // current / next command, id of the target
	int x, y, tx, ty, dx, dy; // position, destination and direction
	int gx, gy, hx, hy; // grazing and home position
	int phase, turn, moving, acting, hurt, delay, maxdelay, wait;
	int ox, oy; // offset in pixels while walking
	int steps, path[PATH_STEPS][2];
	shot_t shot;
} mover_t;

// houses
typedef struct house_t {
	int state, side, id, x, y, type, hp, maxhp, count, capacity, anim;
	mover_t movers[HOUSE_MOVERS];
} house_t;

// order for a side, it contains everything what is necessary to execute it (also on another computer)
typedef struct order_t {
	int kind, cmd, nr, index, x, y, target; // target is the id of the attacked one
	uint8_t members[ORDER_MEMBERS]; // one bit for every mover of a group
} order_t;

// everything the player knows about a tile
typedef struct tile_t {
	int16_t terrain, place;
	uint8_t seen;
	bool known;
} tile_t;

// one side in the game
typedef struct player_t {
	int side, toggle, milk, maxmilk;
	order_t order;
	mover_t movers[MOVER_COUNT];
	house_t houses[HOUSE_COUNT];
} player_t;

// selection of the player
typedef struct select_t {
	int side, nr, index; // side is 2 when nothing is selected
	bool mover; // mover or house?
} select_t;

// single operator of the OPL2
typedef struct opl_op_t {
	uint8_t reg20, reg40, reg60, reg80, regE0;
	uint32_t phase;
	int stage, level; // envelope (0 is the loudest)
} opl_op_t;

// all global state lives in this nested structure
static struct state_t {
	struct {
		bool running, focus;
		char message[1024], path[1024];
		char settings[256]; // stored settings
		jmp_buf error;
	} core;
	struct {
		uint64_t tick, last, accu;
	} time;
	struct {
		int x, y; // mouse position
		float fx, fy; // exact mouse position
		bool inside, left, right; // mouse inside the window and button states
	} input;
	struct {
		SDL_AudioDeviceID device;
		SDL_AudioStream *stream;
		bool sound_on, music_on;
		int volume; // music volume (0-5)
		struct { uint8_t *data; size_t size; } sounds[AUDIO_SOUNDS];
		struct { const uint8_t *data; size_t size, pos; int id, x, y; } voices[AUDIO_VOICES];
	} audio;
	struct {
		uint16_t logsin[256], exp[256];
		opl_op_t ops[9][2];
		struct { int fnum, block, regC0, prev[2]; bool key; } chans[9];
		uint32_t clock, fraction;
	} opl;
	struct {
		int number; // current song
		uint8_t *data;
		size_t size;
		int orders, instruments, order, row, tick, speed, tempo, next_order, next_row;
		double samples;
		const uint8_t *line;
		struct { int instrument, volume, command, param, slide; } chans[9];
	} music;
	struct {
		SDL_Window *window;
		SDL_Renderer *renderer;
		SDL_Texture *texture;
		bool dirty; // something has changed, a new picture is necessary
		int scale; // resolution (1 = original, 2 = high resolution)
		int zoom; // size of a drawn pixel, the play field uses the full resolution and everything else is enlarged
		uint8_t screen[VIDEO_WIDTH * VIDEO_HEIGHT * VIDEO_SCALE * VIDEO_SCALE]; // the game draws with palette colors
		uint32_t pixels[VIDEO_WIDTH * VIDEO_HEIGHT * VIDEO_SCALE * VIDEO_SCALE];
		uint8_t shades[VIDEO_SHADES + 1][2][256]; // darker colors for the fog of war, two colors are mixed like a chessboard
		uint32_t palette[256];
		uint8_t colors[SHEET_COUNT - 1][256][3];
		uint8_t sheets[SHEET_COUNT][VIDEO_WIDTH * VIDEO_HEIGHT];
		int clip[4]; // drawing is only allowed inside this area
		uint8_t font[VIDEO_WIDTH * 101];
		int glyphs[128][3]; // position and width of all characters
	} video;
	struct {
		char *text, *map; // LEVEL.INI and LEVEL.DAT
		size_t text_size, map_size;
	} assets;
	struct {
		int current, next, fade, fading, timer, pressed; // pressed is the button number (0 = none)
		int mode, index, next_mode, next_index, count, shown; // text screen
		char lines[TEXT_LINES][128];
		char names[SAVE_COUNT][SAVE_NAME + 1]; // save game slots
		int edit, back; // edited slot and scene to go back to
	} scene;
	struct {
		int level, difficulty, enemy_color;
		uint8_t owner[LEVEL_COUNT], open[LEVEL_COUNT]; // owner and availability of all regions
	} campaign;
	struct {
		int16_t place[MAP_SIZE][MAP_SIZE], terrain[MAP_SIZE][MAP_SIZE];
		uint8_t seen[MAP_SIZE][MAP_SIZE], hits[MAP_SIZE][MAP_SIZE];
		uint8_t known[MAP_SIZE][MAP_SIZE]; // one bit for each side which has explored the tile (used in a duel and with the fog of war)
		bool fog; // fog of war: only the surrounding of own movers and houses is visible
		uint8_t sight[MAP_SIZE][MAP_SIZE]; // one bit for each side which can see the tile at the moment
		uint8_t glimpse[2][MAP_SIZE][MAP_SIZE]; // remaining steps a side can see the tile without a mover
		int things; // number of the next tree or fence
		int clock, fire, water; // animation counters
		int ai, goal, goal_value, next_level, guest_clock, maxmilk;
		bool wanderer, potion;
		int goal_x, goal_y, guest_x, guest_y, potion_x, potion_y, heal_x, heal_y;
		char name[20], aims[2][128];
		int searches;
	} world;
	struct {
		int house, stage, rally_x, rally_y, pasture_x, pasture_y, index, income, timer;
	} ai;
	player_t players[2];
	struct {
		bool duel; // two humans are playing against each other
		bool fog; // setting of the host
		bool ready, host, entered, over, differs, lost; // differs: both games are not equal, lost: no more data will arrive
		int mode, map; // state of the connection and selected map
		order_t order; // next order of the player
		NET_Server *server;
		NET_StreamSocket *socket;
		NET_Address *remote;
		uint64_t opened, received, stepped; // time of the connection, the last data and the last step
		uint8_t input[NET_LIMIT + NET_HEADER];
		int fill; // bytes inside the input buffer
		order_t orders[2][NET_RING]; // orders and checksums for both sides
		uint32_t sums[2][NET_RING];
		int step, sent, got, delay, speed, timer; // executed steps, number of sent and received orders
		char address[64], status[64], local[3][64];
		char lines[TEXT_LINES][128]; // result of the duel
	} net;
	struct {
		int side; // the side of the player (0 or 1)
		int cam_x, cam_y, scroll_speed, speed, step, round, result;
		float off_x, off_y; // pixels between the camera tile and the exact camera position
		select_t select;
		bool group, dragging, minimap, aims, texts, fog, god;
		tile_t memory[MAP_SIZE][MAP_SIZE]; // last known state of the tiles inside the fog of war
		int mode, slot, slot_timer, map_rows, blink, cheat;
		int drag[4];
		char message[64];
		int message_timer;
		struct { int x, y, timer; } mark;
		int answer; // requested sound effect for the first voice
		struct { select_t select; int count, members[GROUP_COUNT][2]; } groups[GROUP_COUNT];
	} game;
} state;


//==[[ Helper Routines ]]===============================================================================================

// return the minimum integer
static inline int mini(const int a, const int b) {
	return a < b ? a : b;
}

// return maximum integer
static inline int maxi(const int a, const int b) {
	return a > b ? a : b;
}

// clamp the integer to a range
static inline int clampi(const int v, const int lo, const int hi) {
	return maxi(lo, mini(v, hi));
}

// return the sign of the integer
static inline int signi(const int v) {
	return (v > 0) - (v < 0);
}

// check if a value is inside a range (inclusive)
static inline bool within(const int v, const int lo, const int hi) {
	return (v >= lo) && (v <= hi);
}

// read little endian values
static inline int get16(const uint8_t *data) {
	return data[0] | (data[1] << 8);
}

// set the error message and invoke the error handler
[[noreturn]] static void fail(const char *fmt, ...) {
	va_list va;
	va_start(va, fmt);
	vsnprintf(state.core.message, sizeof(state.core.message), fmt, va);
	va_end(va);
	longjmp(state.core.error, 1);
}

// the game takes a break without the focus, but nobody can stop a duel
static inline bool is_paused(void) {
	return !state.core.focus && !state.net.duel && (state.net.mode == LINK_OFF);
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

// return the path of a file inside the preferences directory of the user
static bool pref_file(char *path, const size_t size, const char *name) {
	char *folder = SDL_GetPrefPath("echoes", "victory");
	if (!folder) return false;
	const bool fits = SDL_snprintf(path, size, "%s%s", folder, name) < (int)size;
	SDL_free(folder);
	return fits;
}

// load a file of the original game
static uint8_t *load_file(const char *name, const size_t minimum, size_t *size) {
	char path[2048];
	size_t length = 0;
	snprintf(path, sizeof(path), "%s/%s", state.core.path, name);
	uint8_t *data = SDL_LoadFile(path, &length);
	if (!data) fail("Could not load a file of the original game.\n\n%s", SDL_GetError());
	if (length < minimum) { SDL_free(data); fail("The file \"%s\" is damaged.", path); }
	if (size) *size = length;
	return data;
}


//==[[ Video Routines ]]================================================================================================

// set the area for drawing (right and bottom border are exclusive)
static void set_clip(const int x1, const int y1, const int x2, const int y2) {
	state.video.clip[0] = x1; state.video.clip[1] = y1; state.video.clip[2] = x2; state.video.clip[3] = y2;
}

// set the size of the drawn pixels and allow drawing on the whole screen
static void set_zoom(const int zoom) {
	state.video.zoom = zoom;
	set_clip(0, 0, VIDEO_WIDTH * state.video.scale / zoom, VIDEO_HEIGHT * state.video.scale / zoom);
}

// draw single pixel
static void pset(const int x, const int y, const uint8_t color) {
	const int *clip = state.video.clip, zoom = state.video.zoom, stride = VIDEO_WIDTH * state.video.scale;
	if ((x < clip[0]) || (y < clip[1]) || (x >= clip[2]) || (y >= clip[3])) return;
	int pos = (y * stride + x) * zoom;
	for (int v = 0; v < zoom; ++v, pos += stride) for (int u = 0; u < zoom; ++u) state.video.screen[pos + u] = color;
}

// draw filled bar (right and bottom border are exclusive)
static void bar(const int x1, const int y1, const int x2, const int y2, const uint8_t color) {
	const int *clip = state.video.clip, zoom = state.video.zoom, stride = VIDEO_WIDTH * state.video.scale;
	const int left = maxi(x1, clip[0]) * zoom, right = mini(x2, clip[2]) * zoom, bottom = mini(y2, clip[3]) * zoom;
	if (left >= right) return;
	for (int y = maxi(y1, clip[1]) * zoom; y < bottom; ++y) memset(state.video.screen + y * stride + left, color, right - left);
}

// draw the outline of a rectangle
static void rect(int x1, int y1, int x2, int y2, const uint8_t color) {
	if ((x1 == x2) || (y1 == y2)) return;
	if (x1 > x2) { const int t = x1; x1 = x2; x2 = t; }
	if (y1 > y2) { const int t = y1; y1 = y2; y2 = t; }
	for (int x = x1; x <= x2; ++x) { pset(x, y1, color); pset(x, y2, color); }
	for (int y = y1; y <= y2; ++y) { pset(x1, y, color); pset(x2, y, color); }
}

// draw a sprite and replace a color
static void draw_color(const int x, const int y, const sprite_t s, const int flags, const uint8_t from, const uint8_t to) {
	const int *clip = state.video.clip, zoom = state.video.zoom, stride = VIDEO_WIDTH * state.video.scale;
	const int left = maxi(clip[0] - x, 0), right = mini(clip[2] - x, s.w), bottom = mini(clip[3] - y, s.h);
	const bool flip = flags & DRAW_FLIP, mask = flags & DRAW_MASK;
	if (left >= right) return;
	for (int v = maxi(clip[1] - y, 0); v < bottom; ++v) {
		const uint8_t *src = state.video.sheets[s.sheet] + (s.y + v) * VIDEO_WIDTH + s.x;
		uint8_t *dst = state.video.screen + ((y + v) * stride + x + left) * zoom;
		if ((zoom == 1) && !flip && !mask && (from == to)) { memcpy(dst, src + left, right - left); continue; }
		for (int u = left; u < right; ++u, dst += zoom) {
			uint8_t color = src[flip ? s.w - 1 - u : u];
			if (mask && !color) continue;
			if (color == from) color = to;
			for (int i = 0; i < zoom; ++i) for (int k = 0; k < zoom; ++k) dst[i * stride + k] = color;
		}
	}
}

// draw a sprite
static void draw(const int x, const int y, const sprite_t s, const int flags) {
	draw_color(x, y, s, flags, 0, 0);
}

// draw a sprite in the color of a side
static void draw_side(const int x, const int y, const sprite_t s, const int flags, const int side) {
	draw_color(x, y, s, flags, COL_PLAYER, side != state.game.side + 1 ? state.campaign.enemy_color : COL_PLAYER);
}

// draw a full screen picture
static void draw_sheet(const int sheet) {
	draw(0, 0, (sprite_t){ sheet, 0, 0, VIDEO_WIDTH, VIDEO_HEIGHT }, DRAW_SOLID);
}

// return the glyph for a character (umlauts from code page 437 are stored in place of special characters)
static const int *glyph(const char c) {
	uint8_t ch = c;
	switch (ch) {
		case 0x8e: ch = '<'; break; // Ae
		case 0x99: ch = '>'; break; // Oe
		case 0x9a: ch = '@'; break; // Ue
		case 0x84: ch = '['; break; // ae
		case 0x89: ch = '\\'; break; // e with diaeresis
		case 0x94: ch = ']'; break; // oe
		case 0x81: ch = '^'; break; // ue
		case 0xe1: ch = '_'; break; // sz
	}
	return state.video.glyphs[ch & 127];
}

// return width of the text in pixels
static int text_width(const char *str) {
	int w = 0;
	for (; *str; ++str) if (glyph(*str)[2]) w += glyph(*str)[2] - 1;
	return w;
}

// draw a text
static void text(int x, const int y, const char *str, const uint8_t color) {
	for (; *str; ++str) {
		const int *g = glyph(*str);
		if (!g[2]) continue;
		for (int v = 0; v < 12; ++v) for (int u = 0; u < g[2] - 1; ++u) {
			const uint8_t c = state.video.font[(g[1] + v) * VIDEO_WIDTH + g[0] + u];
			if (c) pset(x + u, y + v, c == 0xff ? color : c);
		}
		x += g[2] - 1;
	}
}

// draw a text with shadow
static void text_shadow(const int x, const int y, const char *str, const uint8_t color) {
	text(x - 1, y + 1, str, COL_BLACK);
	text(x, y, str, color);
}

// draw a centered text into a box
static void textbox(const int x1, const int y1, const int x2, const int y2, const char *str, const uint8_t color) {
	text(x1 + (x2 - x1 - text_width(str)) / 2, y1 + (y2 - y1 + 1) / 2 - 7, str, color);
}

// activate a palette (the VGA hardware uses only 6 bits per color)
static void set_palette(const int number) {
	for (int i = 0; i < 256; ++i) {
		uint32_t color = 0;
		for (int k = 0; k < 3; ++k) {
			const uint32_t c = (state.video.colors[number][i][k] >> 2) * state.scene.fade / VIDEO_FADE;
			color = (color << 8) | (c << 2) | (c >> 4);
		}
		state.video.palette[i] = (color << 8) | 255;
	}
}

// find the darker colors for the fog of war, there are only 256 colors
static void load_shades(void) {
	static const int weights[3] = { 3, 5, 2 }; // sensitivity of the eye
	int colors[256][3];
	for (int i = 0; i < 256; ++i) for (int k = 0; k < 3; ++k) colors[i][k] = state.video.colors[3][i][k] >> 2;
	for (int level = 0; level <= VIDEO_SHADES; ++level) for (int i = 0; i < 256; ++i) {
		const int light = 100 - (100 - VIDEO_DARK) * level / VIDEO_SHADES;
		int best = INT32_MAX, first = i, second = i;
		for (int a = 0; level && (a < 256); ++a) for (int b = a; b < 256; ++b) {
			int error = 0;
			for (int k = 0; k < 3; ++k) { // the mixed color should fit, but the pattern should not be too obvious
				const int mix = colors[a][k] + colors[b][k] - colors[i][k] * light / 50, contrast = colors[a][k] - colors[b][k];
				error += weights[k] * (mix * mix * 8 + contrast * contrast);
			}
			if (error < best) { best = error; first = a; second = b; }
		}
		state.video.shades[level][0][i] = first; state.video.shades[level][1][i] = second;
	}
}

// decode all pictures, palettes and the font
static void load_graphics(void) {
	// palettes are stored as plain RGB values
	uint8_t *data = load_file("PAL.DAT", sizeof(state.video.colors), nullptr);
	memcpy(state.video.colors, data, sizeof(state.video.colors));
	SDL_free(data);
	load_shades();

	// every picture is split into an upper and a lower half
	data = load_file("GRAF.DAT", SHEET_COUNT * 2 * SHEET_BLOCK, nullptr);
	for (int i = 0; i < SHEET_COUNT * 2; ++i) for (int y = 0; y < 100; ++y) {
		const uint8_t *src = data + i * SHEET_BLOCK + SHEET_HEADER + y * SHEET_STRIDE;
		uint8_t *dst = state.video.sheets[i % SHEET_COUNT] + (y + (i / SHEET_COUNT) * 100) * VIDEO_WIDTH;
		memcpy(dst, src, SHEET_STRIDE);
		dst[SHEET_STRIDE] = src[SHEET_STRIDE - 1];
	}
	SDL_free(data);

	// the font has three rows of characters with different widths
	static const uint8_t widths[] = {
		5, 3, 5, 7, 7, 9, 8, 4, 5, 5, 7, 7, 3, 5, 3, 7, 7, 6, 7, 7, 7, 7, 7, 7, 7, 7, 3, 3, 9, 7, 9, 7, 8,
		9, 8, 8, 8, 7, 7, 9, 8, 3, 6, 8, 7, 9, 8, 9, 7, 9, 8, 8, 7, 8, 9, 12, 8, 9, 8, 7, 7, 7, 7, 7,
		5, 7, 7, 7, 7, 7, 5, 7, 7, 3, 3, 6, 3, 9, 7, 7, 7, 7, 5, 7, 4, 7, 7, 11, 7, 7, 7,
	};
	data = load_file("FONT.DAT", SHEET_HEADER + 100 * SHEET_STRIDE, nullptr);
	for (int y = 0; y < 100; ++y) memcpy(state.video.font + y * VIDEO_WIDTH, data + SHEET_HEADER + y * SHEET_STRIDE, SHEET_STRIDE);
	SDL_free(data);
	for (int i = 0, x = 0; i < (int)sizeof(widths); ++i) {
		if (i == 0) x = 7; else if (i == 33) x = 8; else if (i == 64) x = 7;
		int *g = state.video.glyphs[i + 32];
		g[0] = x; g[1] = i < 33 ? 8 : i < 64 ? 32 : 56; g[2] = widths[i];
		x += widths[i] - 1;
	}
}


//==[[ Sprite Routines ]]===============================================================================================

// return the sprite for a tile
static sprite_t tile_sprite(const int i) {
	if (i < 3) return (sprite_t){ 3, 11 + i * 16, 36, 16, 14 }; // grass
	if (i < 9) return (sprite_t){ 4, 303, 28 + (i - 3) * 14, 16, 14 }; // more grass
	if (i < 22) return (sprite_t){ 3, 11 + (i - 9) * 16, 92, 16, 14 }; // rocks
	if (i < 25) return (sprite_t){ 3, 235, 134 + (i - 22) * 19, 22, 18 }; // dry earth
	if (within(i, 31, 34)) return (sprite_t){ 3, 155 + (i - 31) * 16, 134, 16, 14 }; // ends of roads
	if (within(i, 35, 45)) return (sprite_t){ 3, 11 + (i - 35) * 16, 148, 16, 14 }; // roads
	if (within(i, 46, 53)) return (sprite_t){ 3, 11 + (i - 46) * 16, 162, 16, 14 }; // bridges
	if (within(i, 54, 64)) return (sprite_t){ 3, 59 + (i - 54) * 16, 36, 16, 14 }; // small things
	if (within(i, 65, 67)) return (sprite_t){ 3, 187 + (i - 65) * 16, 148, 16, 14 };
	if (within(i, 68, 73)) return (sprite_t){ 3, 139 + (i - 68) * 16, 162, 16, 14 }; // fire places, stumps
	if (within(i, 74, 112)) return (sprite_t){ 3, 11 + ((i - 74) % 13) * 16, 50 + ((i - 74) / 13) * 14, 16, 14 }; // water
	if (within(i, 113, 119)) return (sprite_t){ 3, 11 + (i - 113) * 32, 120, 32, 14 }; // trees
	if (within(i, 120, 126)) return (sprite_t){ 3, 11 + (i - 120) * 32, 106, 32, 14 }; // tree tops
	if (within(i, 127, 135)) return (sprite_t){ 7, (i - 127) * 16, 168, 16, 14 }; // foundation
	if (within(i, 137, 256)) return (sprite_t){ 7, ((i - 137) % 20) * 16, 84 + ((i - 137) / 20) * 14, 16, 14 }; // houses
	if (within(i, 257, 265)) return (sprite_t){ 7, (i - 257) * 16, 182, 16, 14 }; // ruins
	if (within(i, 266, 277)) return (sprite_t){ 4, 287, (i - 266) * 14, 16, 14 }; // fences
	return tile_sprite(2);
}

// return sprite for the shield of a priestess
static sprite_t shield_sprite(const int i) {
	return (sprite_t){ 4, 303, 112 + (i & 3) * 14, 16, 14 };
}

// return sprite for the healing effect
static sprite_t heal_sprite(const int i) {
	return (sprite_t){ 4, 303, (i & 1) * 14, 16, 14 };
}

// return sprite for a mouse cursor
static sprite_t cursor_sprite(const int i) {
	return (sprite_t){ 3, 16 * i - 5, 8, 16, 14 };
}

// return sprite for a button
static sprite_t button_sprite(const int i) {
	if (i >= 14) return (sprite_t){ 3, i == 14 ? 251 : 235, 8, 16, 14 };
	return (sprite_t){ 3, 11 + 16 * i, 22, 16, 14 };
}

// return sprite for fire and ash
static sprite_t fire_sprite(const int i) {
	return (sprite_t){ 3, 11 + i * 16, 176, 16, 14 };
}

// return sprite for a falling tree
static sprite_t fallen_sprite(const int kind, const int i) {
	static const uint8_t pos[7][2] = { {0, 0}, {16, 0}, {0, 14}, {16, 14}, {0, 28}, {16, 28}, {16, 42} };
	return (sprite_t){ 3, 235 + pos[i][0], 22 + 56 * kind + pos[i][1], 16, 14 };
}

// return sprite for a missile
static sprite_t shot_sprite(const int type, const int dx, const int dy) {
	const int weapon = type == ARCHER ? 0 : type == PRIESTESS ? 1 : type == PRIEST ? 2 : 3;
	return (sprite_t){ 5, dx ? 240 : 256, weapon * 42 + (dy + 1) * 14, 16, 14 };
}

// check if a mover can use magic spells
static inline bool is_caster(const int type) {
	return (type == PRIESTESS) || (type == PRIEST);
}

// check if a mover needs more space for its attack
static bool mover_wide(const int type) {
	return (type == AXEMAN) || (type == SWORDSMAN) || (type >= COMMANDER);
}

// return sprite for a mover (dx has to be 0 or 1, the other direction is mirrored)
static sprite_t mover_sprite(const int phase, const int type, const int dx, const int dy) {
	const int sheet = type < 4 ? 4 : type < 8 ? 5 : 7, y = (type & 3) * 42;
	if ((phase > 2) && mover_wide(type)) {
		const int second = phase - 3;
		if (dy < 0) return (sprite_t){ sheet, dx ? 152 : 136, y + second * 21, dx ? 24 : 16, 21 };
		return (sprite_t){ sheet, (dx ? 96 : 120) + second * 80, y + (dy ? 7 : 28), dx ? 24 : 16, dy ? 21 : 14 };
	}
	return (sprite_t){ sheet, 16 * (2 * phase + 1 - dx), y + (1 - dy) * 14, 16, 14 };
}

// return sprite for a face (0-9 are movers, 10-15 are houses)
static sprite_t face_sprite(const int i) {
	if (i >= 10) return (sprite_t){ 5, (i - 10) * 32, 168, 32, 21 };
	return (sprite_t){ 4, i * 32, 168, 32, 21 };
}


//==[[ OPL2 Emulation ]]================================================================================================

enum { OPL_RATE = 49716, OPL_SILENT = 511 }; // native sampling rate and lowest level of the envelope
enum { OPL_OFF, OPL_ATTACK, OPL_DECAY, OPL_SUSTAIN, OPL_RELEASE };

// prepare the tables from the chip
static void opl_init(void) {
	for (int i = 0; i < 256; ++i) {
		state.opl.logsin[i] = (uint16_t)lround(-log2(sin((i + 0.5) * SDL_PI_D / 512.0)) * 256.0);
		state.opl.exp[i] = (uint16_t)lround((pow(2.0, i / 256.0) - 1.0) * 1024.0);
	}
}

// silence all channels
static void opl_reset(void) {
	memset(state.opl.ops, 0, sizeof(state.opl.ops));
	memset(state.opl.chans, 0, sizeof(state.opl.chans));
	for (int i = 0; i < 9; ++i) state.opl.ops[i][0].level = state.opl.ops[i][1].level = OPL_SILENT;
}

// press or release a key
static void opl_key(const int chan, const bool key) {
	if (state.opl.chans[chan].key == key) return;
	state.opl.chans[chan].key = key;
	for (int i = 0; i < 2; ++i) {
		opl_op_t *op = &state.opl.ops[chan][i];
		if (key) { op->stage = OPL_ATTACK; op->phase = 0; }
		else if (op->stage != OPL_OFF) op->stage = OPL_RELEASE;
	}
}

// set the frequency for a channel
static void opl_frequency(const int chan, const double hz) {
	int block = 0;
	double fnum = hz * (1 << 20) / OPL_RATE;
	while ((fnum >= 1023.5) && (block < 7)) { fnum /= 2.0; ++block; }
	state.opl.chans[chan].fnum = mini((int)lround(fnum), 1023);
	state.opl.chans[chan].block = block;
}

// calculate the envelope for an operator
static void opl_envelope(opl_op_t *op, const int keycode) {
	static const uint8_t steps[4][8] = { {0,1,0,1,0,1,0,1}, {0,1,0,1,1,1,0,1}, {0,1,1,1,0,1,1,1}, {0,1,1,1,1,1,1,1} };
	static const uint8_t fast[4][8] = { {1,1,1,1,1,1,1,1}, {1,1,1,2,1,1,1,2}, {1,2,1,2,1,2,1,2}, {1,2,2,2,1,2,2,2} };
	int rate = 0;
	switch (op->stage) {
		case OPL_OFF: return;
		case OPL_ATTACK: rate = op->reg60 >> 4; break;
		case OPL_DECAY: rate = op->reg60 & 15; break;
		case OPL_SUSTAIN: if (op->reg20 & 0x20) return; rate = op->reg80 & 15; break;
		case OPL_RELEASE: rate = op->reg80 & 15; break;
	}
	if (!rate) return;
	rate = mini(rate * 4 + ((op->reg20 & 0x10) ? keycode : keycode >> 2), 63);
	int step = 0;
	const int group = rate >> 2;
	if (group <= 12) {
		const int shift = 12 - group;
		if (state.opl.clock & ((1u << shift) - 1)) return;
		step = steps[rate & 3][(state.opl.clock >> shift) & 7];
	} else step = fast[rate & 3][state.opl.clock & 7] << (group - 13);
	if (op->stage == OPL_ATTACK) {
		if (rate >= 60) op->level = 0; else op->level += (~op->level * step) >> 3;
		if (op->level <= 0) { op->level = 0; op->stage = OPL_DECAY; }
		return;
	}
	op->level += step;
	const int sustain = (op->reg80 >> 4) == 15 ? 31 * 16 : (op->reg80 >> 4) * 16;
	if ((op->stage == OPL_DECAY) && (op->level >= sustain)) op->stage = OPL_SUSTAIN;
	if (op->level >= OPL_SILENT) { op->level = OPL_SILENT; if (op->stage != OPL_DECAY) op->stage = OPL_OFF; }
}

// calculate the output of an operator
static int opl_operator(opl_op_t *op, const int fnum, const int block, const int modulation) {
	static const uint8_t multiple[16] = { 1, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 20, 24, 24, 30, 30 };
	static const uint8_t scale[16] = { 0, 32, 40, 45, 48, 51, 53, 55, 56, 58, 59, 60, 61, 62, 63, 64 };
	static const uint8_t scale_shift[4] = { 8, 1, 2, 0 };

	// frequency with vibrato
	int f = fnum;
	if (op->reg20 & 0x40) {
		const int pos = (state.opl.clock >> 10) & 7;
		int range = (fnum >> 7) & 7;
		if (!(pos & 3)) range = 0; else if (pos & 1) range >>= 1;
		range >>= 1;
		f += (pos & 4) ? -range : range;
	}
	const int phase = (int)(op->phase >> 9) + modulation;
	op->phase = (op->phase + ((((uint32_t)f << block) >> 1) * multiple[op->reg20 & 15] >> 1)) & 0x7ffff;

	// attenuation from envelope, volume, key scaling and tremolo
	int level = op->level + ((op->reg40 & 63) << 2);
	level += maxi((scale[fnum >> 6] << 2) - ((8 - block) << 5), 0) >> scale_shift[op->reg40 >> 6];
	if (op->reg20 & 0x80) {
		const int pos = (state.opl.clock >> 6) % 210;
		level += (pos < 105 ? pos : 210 - pos) >> 4;
	}
	if ((op->stage == OPL_OFF) || (level >= OPL_SILENT)) return 0;

	// wave forms
	const bool negative = phase & 512;
	const int index = (phase & 256) ? 255 - (phase & 255) : (phase & 255);
	switch (op->regE0 & 3) {
		case 1: if (negative) return 0; break;
		case 3: if (phase & 256) return 0; break;
	}
	const int log = state.opl.logsin[index] + (level << 3);
	const int out = ((state.opl.exp[~log & 255] + 1024) << 1) >> mini(log >> 8, 31);
	return (negative && !(op->regE0 & 3)) ? -out : out;
}

// calculate the next sample
static int opl_sample(void) {
	int sum = 0;
	for (int i = 0; i < 9; ++i) {
		opl_op_t *mod = &state.opl.ops[i][0], *car = &state.opl.ops[i][1];
		auto ch = &state.opl.chans[i];
		if (car->stage == OPL_OFF && mod->stage == OPL_OFF) continue;
		const int keycode = (ch->block << 1) | (ch->fnum >> 9);
		opl_envelope(mod, keycode);
		opl_envelope(car, keycode);
		const int feedback = (ch->regC0 >> 1) & 7;
		const int m = opl_operator(mod, ch->fnum, ch->block, feedback ? (ch->prev[0] + ch->prev[1]) >> (9 - feedback) : 0);
		ch->prev[1] = ch->prev[0]; ch->prev[0] = m;
		if (ch->regC0 & 1) sum += m + opl_operator(car, ch->fnum, ch->block, 0);
		else sum += opl_operator(car, ch->fnum, ch->block, m);
	}
	state.opl.clock++;
	return sum;
}


//==[[ Music Routines ]]================================================================================================

// return the data for an instrument (1-n)
static const uint8_t *music_instrument(const int number) {
	if (!within(number, 1, state.music.instruments)) return nullptr;
	const size_t pos = 0x60 + state.music.orders + (number - 1) * 2;
	if (pos + 2 > state.music.size) return nullptr;
	const size_t ofs = (size_t)get16(state.music.data + pos) * 16;
	if ((ofs + 80 > state.music.size) || (state.music.data[ofs] != 2)) return nullptr;
	return state.music.data + ofs;
}

// position the player to a row
static void music_seek(int order, const int row) {
	state.music.line = nullptr;
	for (int tries = 0; tries < 2; ++tries, order = 0) {
		while ((order < state.music.orders) && (state.music.data[0x60 + order] == 254)) ++order;
		if ((order < state.music.orders) && (state.music.data[0x60 + order] != 255)) break;
	}
	if (order >= state.music.orders) return;
	state.music.order = order; state.music.row = 0;
	const size_t pos = 0x60 + state.music.orders + state.music.instruments * 2 + state.music.data[0x60 + order] * 2;
	if (pos + 2 > state.music.size) return;
	const size_t ofs = (size_t)get16(state.music.data + pos) * 16;
	if (!ofs || (ofs + 2 >= state.music.size)) return;
	const uint8_t *line = state.music.data + ofs + 2, *end = state.music.data + state.music.size;
	while ((state.music.row < row) && (line < end)) {
		const uint8_t b = *line++;
		if (!b) state.music.row++;
		else line += ((b & 32) ? 2 : 0) + ((b & 64) ? 1 : 0) + ((b & 128) ? 2 : 0);
	}
	state.music.line = line;
}

// apply the volume to a channel
static void music_volume(const int chan) {
	const uint8_t *ins = music_instrument(state.music.chans[chan].instrument);
	if (!ins) return;
	const int volume = state.music.chans[chan].volume;
	for (int i = 0; i < 2; ++i) {
		const uint8_t reg = ins[18 + i];
		const bool audible = i || (ins[26] & 1); // the modulator is only audible with additive synthesis
		state.opl.ops[chan][i].reg40 = audible ? (reg & 0xc0) | (63 - ((63 - (reg & 63)) * volume + 32) / 64) : reg;
	}
}

// play a note
static void music_note(const int chan, const int note, const int instrument, const int volume) {
	auto ch = &state.music.chans[chan];
	if (instrument) {
		const uint8_t *ins = music_instrument(instrument);
		if (ins) {
			if (ch->instrument != instrument) for (int i = 0; i < 2; ++i) {
				opl_op_t *op = &state.opl.ops[chan][i];
				op->reg20 = ins[16 + i]; op->reg60 = ins[20 + i]; op->reg80 = ins[22 + i]; op->regE0 = ins[24 + i];
			}
			state.opl.chans[chan].regC0 = ins[26];
			ch->instrument = instrument; ch->volume = mini(ins[28], 64);
		}
	}
	if (volume <= 64) ch->volume = volume;
	music_volume(chan);
	if (note == 254) opl_key(chan, false);
	else if (note < 254) {
		const uint8_t *ins = music_instrument(ch->instrument);
		if (!ins) return;
		const double c2 = ins[32] | (ins[33] << 8) | (ins[34] << 16);
		opl_key(chan, false);
		opl_frequency(chan, 261.625 * (c2 / 8363.0) * pow(2.0, (note >> 4) - 4 + (note & 15) / 12.0));
		opl_key(chan, true);
	}
}

// slide volume
static void music_slide(const int chan, const bool first) {
	auto ch = &state.music.chans[chan];
	const int up = ch->slide >> 4, down = ch->slide & 15;
	int delta = 0;
	if ((down == 15) && up) delta = first ? up : 0; // fine slides
	else if ((up == 15) && down) delta = first ? -down : 0;
	else if (!first || (state.music.data[0x26] & 0x40)) delta = up ? up : -down;
	if (!delta) return;
	ch->volume = clampi(ch->volume + delta, 0, 64);
	music_volume(chan);
}

// process a complete row
static void music_row(void) {
	const uint8_t *end = state.music.data + state.music.size;
	state.music.next_order = state.music.order; state.music.next_row = state.music.row + 1;
	if (state.music.next_row >= 64) { state.music.next_order++; state.music.next_row = 0; }
	for (int i = 0; i < 9; ++i) state.music.chans[i].command = 0;
	while (state.music.line && (state.music.line < end)) {
		const uint8_t b = *state.music.line++;
		if (!b) return;
		int note = 255, instrument = 0, volume = 255, command = 0, param = 0;
		if (b & 32) { note = *state.music.line++; instrument = *state.music.line++; }
		if (b & 64) volume = *state.music.line++;
		if (b & 128) { command = *state.music.line++; param = *state.music.line++; }
		const int chan = (state.music.data[0x40 + (b & 31)] & 127) - 16; // AdLib channels start with 16
		if (!within(chan, 0, 8)) continue;
		music_note(chan, note, instrument, volume);
		state.music.chans[chan].command = command;
		switch (command) {
			case 1: if (param) state.music.speed = param; break;
			case 2: state.music.next_order = param; state.music.next_row = 0; break;
			case 3:
				if (state.music.next_order == state.music.order) state.music.next_order++;
				state.music.next_row = mini((param >> 4) * 10 + (param & 15), 63);
				break;
			case 4: if (param) state.music.chans[chan].slide = param; break;
		}
	}
}

// advance the music by a tick
static void music_tick(void) {
	if (++state.music.tick >= state.music.speed) {
		state.music.tick = 0;
		if ((state.music.next_order != state.music.order) || !state.music.line) music_seek(state.music.next_order, state.music.next_row);
		else state.music.row = state.music.next_row;
		music_row();
	}
	for (int i = 0; i < 9; ++i) if (state.music.chans[i].command == 4) music_slide(i, state.music.tick == 0);
}

// play a song (all songs are Scream Tracker 3 modules with AdLib instruments)
static void play_music(const int number) {
	if (state.music.number == number) return;
	SDL_free(state.music.data);
	memset(&state.music, 0, sizeof(state.music));
	opl_reset();
	state.music.data = load_file(strf("GRAF/GRAF.%03d", number), 0x60, &state.music.size);
	if (memcmp(state.music.data + 0x2c, "SCRM", 4)) fail("The song GRAF.%03d has an unknown format.", number);
	state.music.number = number;
	state.music.orders = get16(state.music.data + 0x20);
	state.music.instruments = get16(state.music.data + 0x22);
	state.music.speed = maxi(state.music.data[0x31], 1);
	state.music.tempo = maxi(state.music.data[0x32], 32);
	state.music.tick = state.music.speed;
	if (0x60u + state.music.orders > state.music.size) fail("The song GRAF.%03d is damaged.", number);
	music_seek(0, 0);
	state.music.next_order = state.music.order;
}


//==[[ Audio Routines ]]================================================================================================

// load all sound effects
static void load_sounds(void) {
	for (int i = 1; i < AUDIO_SOUNDS; ++i) {
		size_t size = 0;
		uint8_t *file = load_file(strf("DATA/W%03d.DAT", i), 12, &size);
		for (size_t pos = 12; pos + 8 <= size;) { // find the sample data (8 bit unsigned, mono, 22050 Hz)
			const size_t length = (size_t)get16(file + pos + 4) | ((size_t)get16(file + pos + 6) << 16);
			if (!memcmp(file + pos, "data", 4)) {
				state.audio.sounds[i].data = file + pos + 8;
				state.audio.sounds[i].size = SDL_min(length, size - pos - 8);
				break;
			}
			pos += 8 + length + (length & 1);
		}
	}
}

// return true when a voice is playing
static inline bool is_playing(const int voice) {
	return state.audio.voices[voice].pos < state.audio.voices[voice].size;
}

// play a sound effect
static void play_sound(const int voice, const int id, const int x, const int y) {
	if (!within(id, 1, AUDIO_SOUNDS - 1) || !state.audio.sound_on) return;
	auto v = &state.audio.voices[voice];
	v->data = state.audio.sounds[id].data; v->size = state.audio.sounds[id].size; v->pos = 0;
	v->id = id; v->x = x; v->y = y;
}

// play a sound effect from the map
static void play_effect(const int id, const int x, const int y) {
	int best = 0;
	for (int i = 1; i < AUDIO_VOICES; ++i) {
		const auto v = &state.audio.voices[i];
		if (!is_playing(i)) { if (!best || is_playing(best)) best = i; continue; }
		if ((v->id == id) && (((v->x == x) && (v->y == y)) || (v->pos < v->size / AUDIO_COPIES))) return; // equal sounds need some distance
		if ((v->id < id) && (!best || (is_playing(best) && (v->id < state.audio.voices[best].id)))) best = i; // the highest number wins
	}
	if (best) play_sound(best, id, x, y);
}

// mix the next samples
static void mix_audio(int16_t *out, const int count) {
	for (int i = 0; i < count; ++i) {
		int mix = 0;
		if (state.music.data && state.audio.music_on && state.audio.volume) {
			if (state.music.samples <= 0.0) { music_tick(); state.music.samples += AUDIO_RATE * 2.5 / state.music.tempo; }
			state.music.samples -= 1.0;
			int sum = 0, samples = 0; // reduce the sampling rate of the chip
			for (state.opl.fraction += OPL_RATE; state.opl.fraction >= AUDIO_RATE; state.opl.fraction -= AUDIO_RATE) { sum += opl_sample(); ++samples; }
			if (samples) mix += sum / samples * state.audio.volume / 5;
		}
		for (int k = 0; k < AUDIO_VOICES; ++k) if (is_playing(k)) mix += (state.audio.voices[k].data[state.audio.voices[k].pos++] - 128) * 144;
		if (abs(mix) > AUDIO_KNEE) {
			const int over = abs(mix) - AUDIO_KNEE, room = INT16_MAX - AUDIO_KNEE;
			mix = signi(mix) * (AUDIO_KNEE + (int)((int64_t)over * room / (over + room)));
		}
		out[i] = clampi(mix, INT16_MIN, INT16_MAX);
	}
}


//==[[ Map Routines ]]==================================================================================================

// check if the tile is part of the map
static inline bool on_map(const int x, const int y) {
	return within(x, 0, MAP_SIZE - 1) && within(y, 0, MAP_SIZE - 1);
}

// check if the tile is part of the usable map
static inline bool in_map(const int x, const int y) {
	return within(x, 1, MAP_MAX) && within(y, 1, MAP_MAX);
}

// check for different terrains
static inline bool is_road(const int t) { return within(t, 0x1f, 0x35); } // roads and bridges
static inline bool is_bridge(const int t) { return within(t, 0x2e, 0x35); }
static inline bool is_water(const int t) { return within(t, 0x4a, 0x56); }
static inline bool is_tree(const int t) { return within(t, TERRAIN_TREE, TERRAIN_DEAD_TREE); }
static inline bool is_house(const int t) { return within(t, 0x7f, 0x100); }
static inline bool is_fence(const int t) { return within(t, 0x10a, 0x114); }

// check if there is somebody or a house on the tile
static inline bool is_owned(const int place) { return within(place, PLACE_PLAYER, PLACE_THING - 1); }

// check who controls a side (1 or 2)
static inline bool is_computer(const int side) { return (side == 2) && !state.net.duel; }
static inline bool is_mine(const int side) { return side == state.game.side + 1; }

// check if there is something of the player or of the enemy on the tile
static inline bool is_own(const int place) { return is_owned(place) && is_mine(place >> 8); }
static inline bool is_enemy(const int place) { return is_owned(place) && !is_mine(place >> 8); }

// return the player in front of this computer
static inline player_t *own_player(void) { return &state.players[state.game.side]; }

// uncover a tile for a side, the computer does not need this
static void reveal(const int side, const int x, const int y) {
	if (!on_map(x, y)) return;
	state.world.known[x][y] |= side;
	if (!state.net.duel && (side == 1) && !state.world.seen[x][y]) state.world.seen[x][y] = SEEN_YES;
}

// check if a side has already uncovered the tile
static inline bool is_known(const int side, const int x, const int y) {
	return state.net.duel || state.world.fog ? (state.world.known[x][y] & side) != 0 : state.world.seen[x][y] != SEEN_NO;
}
static inline bool visible(const int x, const int y) { return is_known(state.game.side + 1, x, y); }

// check if a side can see the tile at the moment
static inline bool in_sight(const int side, const int x, const int y) {
	return state.world.fog ? (state.world.sight[x][y] & side) != 0 : is_known(side, x, y);
}
static inline bool in_view(const int x, const int y) { return in_sight(state.game.side + 1, x, y); }

// check if a side is limited by the fog of war (the computer always knows everything like in the original)
static inline bool is_limited(const int side) { return state.world.fog && !is_computer(side); }

// call a function for all tiles around an object of the given size, the corners are left out
static void each_around(const int side, const int x, const int y, const int size, const int radius, void (*func)(int side, int x, int y)) {
	const int last = size - 1 + radius;
	for (int i = -radius; i <= last; ++i) for (int j = -radius; j <= last; ++j) {
		if (((i == -radius) || (i == last)) && ((j == -radius) || (j == last))) continue;
		func(side, x + i, y + j);
	}
}

// let a side see a tile for some time
static void give_glimpse(const int side, const int x, const int y, const int steps) {
	if (!is_limited(side) || !on_map(x, y)) return;
	uint8_t *glimpse = &state.world.glimpse[side - 1][x][y];
	*glimpse = maxi(*glimpse, steps);
	state.world.sight[x][y] |= side;
	reveal(side, x, y);
}

// return a tile as it is known by the player
static tile_t get_tile(const int x, const int y) {
	const auto w = &state.world;
	if (w->fog && !in_view(x, y)) return state.game.memory[x][y];
	return (tile_t){ .terrain = w->terrain[x][y], .place = w->place[x][y], .seen = w->seen[x][y], .known = true };
}

// return the size of the visible part of the map in tiles
static inline int view_w(void) { return VIEW_W * state.video.scale; }
static inline int view_h(void) { return VIEW_H * state.video.scale; }

// play a sound effect at a position
static void cue(const int id, const int x, const int y) {
	if (state.world.fog && on_map(x, y) && !in_view(x, y)) return;
	if (!within(x, state.game.cam_x - 4, state.game.cam_x + view_w() + 5) || !within(y, state.game.cam_y - 3, state.game.cam_y + view_h() + 4)) return;
	play_effect(id, x, y);
}

// request an answer which is always hearable (the highest number wins)
static void cue_here(const int id) {
	state.game.answer = maxi(state.game.answer, id);
}

// show a message
static void message(const char *str) {
	SDL_strlcpy(state.game.message, str, sizeof(state.game.message));
	state.game.message_timer = 20;
}

// connect roads (base 0x23) or fences (base 0x10a) with their neighbours
static void smooth_way(const int x, const int y, const int base) {
	if (!in_map(x, y)) return;
	int16_t *t = &state.world.terrain[x][y];
	if ((*t > base + 10) || (*t < base - 4)) return;
	if ((base > 200) && (*t < base - 1)) return;
	static const int dirs[4][2] = { {0, -1}, {1, 0}, {0, 1}, {-1, 0} };
	int mask = 0;
	for (int i = 0; i < 4; ++i) {
		const int n = state.world.terrain[x + dirs[i][0]][y + dirs[i][1]];
		if ((n < base + 11) && (n > base - 5)) mask |= 1 << i;
	}
	static const int ends[16] = { [0] = 0, [1] = 0x22, [2] = 0x1f, [4] = 0x21, [8] = 0x20 };
	static const int8_t shapes[16] = { 1, 1, 5, 0, 1, 1, 2, 3, 5, 4, 5, 6, 7, 8, 9, 10 };
	if ((base < 200) && ((mask == 0) || (mask == 1) || (mask == 2) || (mask == 4) || (mask == 8))) *t = ends[mask];
	else *t = base + shapes[mask];
}

// smooth a way and all direct neighbours
static void smooth_cross(const int x, const int y, const int base) {
	smooth_way(x, y, base);
	smooth_way(x - 1, y, base); smooth_way(x + 1, y, base);
	smooth_way(x, y - 1, base); smooth_way(x, y + 1, base);
}

// find the correct tile for water
static void smooth_water(const int x, const int y) {
	int16_t *t = &state.world.terrain[x][y];
	if (!is_water(*t)) return;
	static const int dirs[4][2] = { {0, -1}, {1, 0}, {0, 1}, {-1, 0} }, edges[4][2] = { {-1, -1}, {1, -1}, {1, 1}, {-1, 1} };
	static const int8_t shapes[16] = { -1, -1, -1, 0, -1, -1, 1, 2, -1, 3, -1, 4, 5, 6, 7, 8 };
	int mask = 0;
	for (int i = 0; i < 4; ++i) {
		const int n = state.world.terrain[x + dirs[i][0]][y + dirs[i][1]];
		if (is_water(n) || is_bridge(n)) mask |= 1 << i;
	}
	*t = mask == 0 ? 0x3c : shapes[mask] < 0 ? TERRAIN_GRASS : TERRAIN_WATER + shapes[mask];
	if (mask == 15) for (int i = 0; i < 4; ++i) {
		const int n = state.world.terrain[x + edges[i][0]][y + edges[i][1]];
		if (!is_water(n) && !is_bridge(n)) *t = TERRAIN_WATER + 9 + i;
	}
}

// find the nearest unit or house of the player, starting from a position
static void find_player(const int x, const int y, int *out_x, int *out_y) {
	static uint8_t queue[MAP_SIZE * MAP_SIZE][2];
	bool done[MAP_SIZE][MAP_SIZE] = {};
	int head = 0, tail = 0;
	*out_x = *out_y = 32;
	if (!in_map(x, y)) return;
	queue[tail][0] = x; queue[tail++][1] = y; done[x][y] = true;
	while (head < tail) {
		const int cx = queue[head][0], cy = queue[head++][1];
		for (int ny = cy - 1; ny <= cy + 1; ++ny) for (int nx = cx - 1; nx <= cx + 1; ++nx) {
			if (!on_map(nx, ny)) continue;
			const int place = state.world.place[nx][ny];
			if (within(place, PLACE_PLAYER, 0x1f3)) { *out_x = nx; *out_y = ny; return; }
			if (place || done[nx][ny] || !in_map(nx, ny)) continue;
			done[nx][ny] = true; queue[tail][0] = nx; queue[tail++][1] = ny;
		}
	}
}

// find a free place with grass
static void find_grass(const int x, const int y, int *out_x, int *out_y) {
	for (int r = 2; r < 16; ++r) for (int i = maxi(x - r, 1); i <= mini(x + r, MAP_MAX); ++i) for (int j = maxi(y - r, 1); j <= mini(y + r, MAP_MAX); ++j) {
		if ((i != x - r) && (i != x + r) && (j != y - r) && (j != y + r)) continue;
		if ((state.world.terrain[i][j] > TERRAIN_GRASS) || state.world.place[i][j]) continue;
		*out_x = i; *out_y = j;
		return;
	}
	*out_x = x + 5; *out_y = y + 3;
}

// finish a falling tree
static void drop_tree(const int x, const int y, const int stump) {
	state.world.seen[x][y] = SEEN_YES; state.world.place[x][y] = PLACE_FREE; state.world.terrain[x][y] = stump;
	if ((x > 0) && (state.world.terrain[x - 1][y] < TERRAIN_TREE)) state.world.hits[x - 1][y] = 40;
}

// update fires, trees, fences, bridges and grass
static void update_world(void) {
	auto w = &state.world;
	for (int y = 0; y < MAP_SIZE; ++y) for (int x = 0; x < MAP_SIZE; ++x) {
		int16_t *t = &w->terrain[x][y], *place = &w->place[x][y];
		uint8_t *seen = &w->seen[x][y], *hits = &w->hits[x][y];
		if ((*t == TERRAIN_FENCE_BASE) && (*seen > SEEN_WORK_DONE)) { // fence is finished
			*hits = 0; *t = TERRAIN_FENCE; *place = PLACE_THING + w->things++;
			smooth_cross(x, y, TERRAIN_FENCE); smooth_cross(x, y, TERRAIN_ROAD);
			*seen = SEEN_YES;
		}
		if ((*place == PLACE_BRIDGE) && (*seen > SEEN_WORK_DONE)) { // bridge is finished
			*place = PLACE_FREE; *hits = 0; *t = TERRAIN_BRIDGE + 1; *seen = SEEN_YES;
		}
		if (*place < PLACE_PLAYER) *hits = 0;
		if (within(*t, TERRAIN_FENCE, TERRAIN_FENCE_BASE) && (*hits > 30)) { // fence is destroyed
			*hits = 0; *t = TERRAIN_FENCE_BASE; *place = PLACE_FREE; *seen = SEEN_YES;
		}
		if (within(*seen, SEEN_FIRE_END + 1, SEEN_FIRE) && !(w->clock & 7)) { // fire
			if (!within(*t, 0x70, 0x77)) ++*hits;
			--*seen;
		}
		if (within(*seen, SEEN_FELL_END + 1, SEEN_FELL)) --*seen;
		if ((is_tree(*t) && (*hits > 30)) || (((*t == 0x47) || (*t == 0x49)) && (*hits > 25))) { // tree starts to fall
			*hits = 0; *seen = SEEN_FELL;
			cue(15, x, y);
		}
		if (*seen == SEEN_FIRE_END) { // fire burnt down
			*seen = SEEN_ASH;
			if (within(*t, 0x70, 0x73)) *t = 0x49; else if (within(*t, 0x74, 0x77)) *t = 0x47;
		}
		if (*seen == SEEN_FELL_END) drop_tree(x, y, *t < 0x70 ? 0x48 : 0x46);
	}

	// animation counters
	if (++w->clock & 1) w->fire++;
	if (w->fire > 3) { w->fire = 0; w->water = (w->water + 1) % 3; }
	if (w->clock <= 300) return;
	w->clock = 0;
	for (int y = 1; y <= MAP_MAX; ++y) for (int x = 1; x <= MAP_MAX; ++x) { // let the grass grow
		if (w->terrain[x][y] < TERRAIN_GRASS) w->terrain[x][y]++;
		if (within(w->seen[x][y], 2, SEEN_ASH)) w->seen[x][y]--;
	}
}


//==[[ Missile Routines ]]==============================================================================================

// let a missile move and hit its target
static void update_shot(shot_t *s) {
	if (!s->phase) return;
	if (s->phase >= 112) { s->phase = 0; return; }
	if (s->phase >= 100) { s->phase++; return; }
	if (s->phase == 2) switch (s->type) {
		case ARCHER: case SPEARMAN: cue(3, s->tx, s->ty); break;
		case PRIESTESS: cue(4, s->tx, s->ty); break;
		case PRIEST: cue(5, s->tx, s->ty); break;
	}
	if (s->phase > 1) { s->phase--; return; }
	if (s->steps) s->steps--;
	if (s->steps > 0) { s->x += s->dx; s->y += s->dy; return; }

	// hit the target
	s->phase = (s->type == PRIEST) || (s->type == SNAKE) ? 112 : 100;
	s->frame = 0;
	if (!on_map(s->tx, s->ty)) return;
	int16_t *terrain = &state.world.terrain[s->tx][s->ty];
	uint8_t *seen = &state.world.seen[s->tx][s->ty];
	state.world.hits[s->tx][s->ty] += s->damage;
	if ((s->type == PRIEST) && ((*seen < 0x32) || (*terrain < 0x70)) && !is_water(*terrain)) *seen = SEEN_FIRE;
	if ((s->type == PRIEST) && (s->damage > 15)) { // the lightning continues behind the target
		const int dx = abs(s->dx) < 3 ? 0 : signi(s->dx), dy = abs(s->dy) < 3 ? 0 : signi(s->dy);
		int x = s->tx, y = s->ty;
		for (int i = 1; i <= 2; ++i) {
			x += dx; y += dy;
			if (!on_map(x, y)) break;
			if (is_water(state.world.terrain[x][y])) continue;
			state.world.seen[x][y] = i == 1 ? 0x5a : 0x4b;
			state.world.hits[x][y] += s->damage - i * 2;
		}
	}
	switch (s->type) {
		case BEAR: cue(6, s->tx, s->ty); break;
		case SNAKE: cue(7, s->tx, s->ty); break;
		case AXEMAN: case SWORDSMAN: case COMMANDER: cue(state.world.place[s->tx][s->ty] > PLACE_THING ? 1 : 2, s->tx, s->ty); break;
	}
}

// start a missile or a hit
static void start_shot(shot_t *s, const int x, const int y, const int tx, const int ty, const int damage, const int type) {
	if (s->phase) return;
	const int vx = tx - x, vy = ty - y;
	int dx = signi(vx), dy = signi(vy);
	if (abs(vx) - abs(vy) > 1) dy = 0;
	if (abs(vy) - abs(vx) > 1) dx = 0;
	*s = (shot_t){ .tx = tx, .ty = ty, .damage = damage, .type = type, .phase = 6, .steps = 2 };
	switch (type) {
		case ARCHER: s->phase = 7; break;
		case PRIESTESS: case PRIEST: s->phase = 9; break;
		case SPEARMAN: s->phase = 8; break;
	}
	if ((type == ARCHER) || (type == PRIESTESS) || (type == PRIEST) || (type == SPEARMAN)) {
		s->frame = 1 + (dx ? 3 : 0) + dy + 1;
		s->steps = maxi(maxi(abs(vx), abs(vy)) * 2, 2);
		s->dx = vx * TILE_W / s->steps; s->dy = vy * TILE_H / s->steps;
		s->x = x * TILE_W + s->dx; s->y = y * TILE_H + s->dy;
	}
	s->steps--;
	update_shot(s);
}


//==[[ Mover Routines ]]================================================================================================

// uncover the map around a mover and occupy the tile
static void mover_reveal(mover_t *m) {
	state.world.place[m->x][m->y] = m->id;
	const int r = m->type == ARCHER ? 4 : (m->type == SPEARMAN) || (m->type == PRIESTESS) ? 3 : 2;
	each_around(m->side, m->x, m->y, 1, r, reveal);
}

// create a new mover
static void mover_create(mover_t *m, const int id, const int side, const int type, const int x, const int y, const int delay) {
	static const struct { int8_t sight, range, damage, armour, hp, delay, magic; } stats[MOVER_TYPES] = {
		[COW] = { 2, 0, 0, 0, 30, 12, 0 }, [AXEMAN] = { 3, 1, 3, 0, 30, 10, 0 },
		[ARCHER] = { 4, 3, 2, 0, 25, 8, 0 }, [PRIESTESS] = { 4, 3, 6, 0, 18, 14, 50 },
		[PRIEST] = { 4, 4, 16, 0, 25, 16, 50 }, [SWORDSMAN] = { 4, 1, 5, 1, 30, 10, 0 },
		[SPEARMAN] = { 5, 4, 4, 1, 25, 10, 0 }, [COMMANDER] = { 4, 1, 5, 2, 40, 10, 0 },
		[BEAR] = { 4, 1, 6, 1, 60, 16, 0 }, [SNAKE] = { 4, 1, 4, 1, 35, 6, 100 },
	};
	const int bonus = is_computer(side) ? (state.campaign.difficulty - 1) * 5 : 0; // the enemy depends on the difficulty
	*m = (mover_t){
		.id = id, .side = side, .type = type, .exist = 1, .x = x, .y = y, .tx = x, .ty = y, .hx = x, .hy = y,
		.sight = stats[type].sight, .range = stats[type].range, .damage = stats[type].damage, .armour = stats[type].armour,
		.hp = stats[type].hp + bonus, .maxhp = stats[type].hp + bonus, .magic = stats[type].magic,
		.maxdelay = stats[type].delay, .delay = delay,
	};
	mover_reveal(m);
}

// give a command to a mover
static void mover_command(mover_t *m, const int cmd) {
	if ((cmd == CMD_BUILD) && (m->type != AXEMAN)) return;
	if (cmd == CMD_BUILD) { m->hx = m->tx; m->hy = m->ty; }
	if (cmd == CMD_ATTACK) m->steps = 0;
	if (cmd == CMD_GUARD) m->keep = 0;
	m->next = cmd;
}

// set the destination for a mover
static void mover_goto(mover_t *m, int x, int y) {
	x = clampi(x, 1, MAP_MAX); y = clampi(y, 1, MAP_MAX);
	if (m->type == COW) { // a cow gets a new home when sent to a barn, otherwise a new pasture
		const int place = state.world.place[x][y - 1];
		if ((state.world.terrain[x][y] == 0xa3) && (state.net.duel ? (place >> 8) == m->side : place < PLACE_ENEMY)) { m->hx = x; m->hy = y; }
		else { m->gx = x; m->gy = y; }
	}
	m->tx = x; m->ty = y;
	if ((m->next == CMD_BUILD) || (m->cmd == CMD_BUILD)) { m->hx = x; m->hy = y; }
	m->steps = 0;
}

// return the distance to the destination
static int mover_distance(const mover_t *m) {
	return maxi(abs(m->x - m->tx), abs(m->y - m->ty));
}

// calculate the next steps to the destination
static void mover_path(mover_t *m) {
	enum { FREE = 1000, WALL = 9999 };
	static int16_t cost[MAP_SIZE][MAP_SIZE];
	static uint8_t queue[MAP_SIZE * MAP_SIZE][2];
	m->delay = m->maxdelay;
	if ((state.world.searches > PATH_LIMIT) && (m->type != COW)) return;
	state.world.searches++;

	// spread from the destination until the mover is reached
	for (int x = 0; x < MAP_SIZE; ++x) for (int y = 0; y < MAP_SIZE; ++y) {
		cost[x][y] = state.world.place[x][y] || within(state.world.seen[x][y], 11, 99) ? WALL : FREE;
	}
	int head = 0, tail = 0;
	cost[m->tx][m->ty] = 0;
	queue[tail][0] = m->tx; queue[tail++][1] = m->ty;
	while ((head < tail) && (cost[m->x][m->y] == FREE)) {
		const int cx = queue[head][0], cy = queue[head++][1], next = cost[cx][cy] + 1;
		for (int y = cy - 1; y <= cy + 1; ++y) for (int x = cx - 1; x <= cx + 1; ++x) {
			if (!in_map(x, y) || (cost[x][y] != FREE)) continue;
			cost[x][y] = next;
			queue[tail][0] = x; queue[tail++][1] = y;
		}
	}

	// no way found: walk straight on and move the destination nearer
	if (cost[m->x][m->y] == FREE) {
		if (m->type == COW) return;
		const int dx = signi(m->x - m->tx), dy = signi(m->y - m->ty);
		m->path[0][0] = dx; m->path[0][1] = dy; m->steps = 1;
		m->tx += dx; m->ty += dy;
		return;
	}

	// follow the lowest costs
	static const int dirs[8][2] = { {-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {-1, 1}, {1, -1}, {1, 1} };
	int x = m->x, y = m->y, count = 0, steps[PATH_STEPS][2];
	while (count < PATH_STEPS) {
		int best = FREE, dir = -1;
		cost[x][y] = FREE;
		for (int i = 0; i < 8; ++i) {
			if (!on_map(x + dirs[i][0], y + dirs[i][1])) continue;
			const int c = cost[x + dirs[i][0]][y + dirs[i][1]];
			if (c < best) { best = c; dir = i; }
		}
		if (dir < 0) break;
		steps[count][0] = -dirs[dir][0]; steps[count++][1] = -dirs[dir][1];
		x += dirs[dir][0]; y += dirs[dir][1];
		if (!best) break;
	}
	for (int i = 0; i < count; ++i) { m->path[i][0] = steps[count - 1 - i][0]; m->path[i][1] = steps[count - 1 - i][1]; }
	m->steps = count;
}

// walk to the destination
static void mover_walk(mover_t *m) {
	m->moving = 0;
	if ((m->x == m->tx) && (m->y == m->ty)) { m->next = CMD_STAND; return; }
	state.world.place[m->x][m->y] = PLACE_FREE;
	if (!m->steps) mover_path(m);
	state.world.place[m->x][m->y] = m->id;
	if (!m->steps) return;
	m->dx = m->path[m->steps - 1][0]; m->dy = m->path[m->steps - 1][1];
	const int nx = m->x - m->dx, ny = m->y - m->dy;
	if (!on_map(nx, ny) || state.world.place[nx][ny]) { // the way is blocked
		if ((m->type != COW) && (mover_distance(m) < 2)) m->next = CMD_STAND;
		if (m->type == COW) { m->steps = 0; return; }
		if (m->wait > 3) { m->wait = 0; m->steps = 0; return; }
		m->wait++; m->delay = m->maxdelay;
		return;
	}
	m->steps--;
	state.world.place[m->x][m->y] = PLACE_FREE;
	m->x = nx; m->y = ny;
	mover_reveal(m);
	m->delay = m->maxdelay; m->moving = 1;
	if ((m->x == m->tx) && (m->y == m->ty)) m->steps = 0;
}

// look for an enemy in the surrounding
static bool mover_look(mover_t *m) {
	m->steps = 0; m->target = 0;
	for (int r = 1; r <= m->sight; ++r) for (int pass = 0; pass < 2; ++pass) {
		const int length = pass ? r - 1 : r;
		for (int i = -length; i <= length; ++i) for (int side = -1; side <= 1; side += 2) {
			const int x = m->x + (pass ? side * r : i), y = m->y + (pass ? i : side * r);
			if (!in_map(x, y)) continue;
			const int place = state.world.place[x][y];
			if (!is_owned(place) || ((place >> 8) == m->side)) continue;
			if (is_limited(m->side)) {
				if (!in_sight(m->side, x, y)) continue;
				m->tx = x; m->ty = y;
			}
			m->target = place;
			return true;
		}
	}
	return false;
}

// find the position of the current target
static bool mover_find(mover_t *m) {
	if (!m->target) return false;
	if (on_map(m->tx, m->ty) && (state.world.place[m->tx][m->ty] == m->target)) return true;
	for (int x = 1; x <= MAP_MAX; ++x) for (int y = 1; y <= MAP_MAX; ++y) {
		if (state.world.place[x][y] != m->target) continue;
		if (is_limited(m->side) && !in_sight(m->side, x, y)) return false;
		m->tx = x; m->ty = y;
		return true;
	}
	return false;
}

// check if the target could still be at its last known position inside the fog of war
static bool mover_search(const mover_t *m) {
	if (!is_limited(m->side) || (m->cmd != CMD_ATTACK) || !mover_distance(m)) return false;
	if (!in_sight(m->side, m->tx, m->ty)) return true;
	for (int x = 1; x <= MAP_MAX; ++x) for (int y = 1; y <= MAP_MAX; ++y) if (state.world.place[x][y] == m->target) return true; // it has escaped
	return false;
}

// attack the current target
static void mover_attack(mover_t *m) {
	const bool priestess = m->type == PRIESTESS, priest = m->type == PRIEST;
	m->moving = 0; m->steps = 0;
	if ((m->target > PLACE_THING) && (m->type != AXEMAN) && !priest) { m->target = 0; m->keep = 0; }
	if (!m->target) { m->phase = 0; m->delay = m->maxdelay; return; }
	if (!mover_find(m)) {
		if (mover_search(m)) { mover_walk(m); return; }
		m->target = 0; m->keep = 0; m->phase = 0;
		m->next = m->cmd == CMD_ATTACK ? CMD_STAND : CMD_GUARD;
		m->delay = m->maxdelay;
		return;
	}
	if (mover_distance(m) > m->range) { // out of range
		if (m->cmd == CMD_ATTACK) { mover_walk(m); return; }
		m->target = 0; m->next = CMD_GUARD; m->delay = m->maxdelay;
		return;
	}
	if (m->shot.phase) { m->delay = m->maxdelay; return; }
	m->dx = m->x - m->tx; m->dy = m->y - m->ty;
	const bool tired = (priestess && (m->magic < 11)) || (priest && (m->magic < 21));
	if (is_computer(m->side) && tired) { mover_goto(m, m->x + m->dx, m->y + m->dy); mover_walk(m); return; } // run away
	m->delay = m->maxdelay;
	if (tired) { m->phase = 0; m->dx = m->dy = 0; return; }
	if (is_computer(m->side) && (priest || priestess) && (m->magic > 80)) {
		m->phase = 0; m->dx = m->dy = 0; m->next = CMD_STORM; m->delay = 0;
		return;
	}
	if (priestess) m->magic -= 10;
	if (priest) m->magic -= 20;
	start_shot(&m->shot, m->x, m->y, m->tx, m->ty, m->damage, m->type);
	if (priest && (m->target > PLACE_THING)) m->keep = 0;
	m->acting = 1;
	m->dx = signi(m->dx); m->dy = signi(m->dy);
	for (int side = 1; side <= 2; ++side) { // both sides can see a fight
		reveal(side, m->x, m->y); reveal(side, m->tx, m->ty);
		give_glimpse(side, m->x, m->y, SIGHT_FIGHT); give_glimpse(side, m->tx, m->ty, SIGHT_FIGHT);
	}
	if ((m->type == COMMANDER) && (state.world.terrain[m->tx][m->ty] < 0x89) && (m->magic < 100)) m->magic++;
	if (!m->keep) { m->target = 0; m->next = m->cmd == CMD_ATTACK ? CMD_STAND : CMD_GUARD; }
}

// build or repair something
static void mover_work(mover_t *m) {
	m->moving = 0; m->acting = 0;
	uint8_t *seen = &state.world.seen[m->tx][m->ty];
	const int terrain = state.world.terrain[m->tx][m->ty];
	if ((*seen > 0xe2) || (terrain == TERRAIN_BRIDGE + 1) || is_fence(terrain)) { // work is done
		m->next = CMD_STAND; m->delay = m->maxdelay; *seen = SEEN_YES;
		return;
	}
	if (mover_distance(m) != 1) { m->tx = m->hx; m->ty = m->hy; mover_walk(m); return; }
	m->steps = 0; m->delay = m->maxdelay;
	if ((terrain == TERRAIN_FENCE_BASE) && state.world.place[m->tx][m->ty]) return;
	m->dx = signi(m->x - m->tx); m->dy = signi(m->y - m->ty); m->acting = 1;
	if (*seen < SEEN_WORK) *seen = SEEN_WORK; else ++*seen;
	cue(1, m->x, m->y);
}

// use the most powerful spell
static void mover_storm(mover_t *m) {
	m->moving = 0;
	if (m->magic <= 80) { m->next = CMD_STAND; m->delay = m->maxdelay; return; }
	if (mover_distance(m) > 6) { mover_walk(m); return; }
	m->acting = 1; m->dx = m->dy = 0;
	start_shot(&m->shot, m->tx + 1, m->ty - 4, m->tx, m->ty, m->damage - 3, m->type);
	m->magic -= 4;
	m->tx += (m->magic & 1) ? 1 : -1;
	if (m->magic & 2) m->ty--;
	if (m->magic & 4) m->ty++;
	m->tx = clampi(m->tx, 1, MAP_MAX); m->ty = clampi(m->ty, 1, MAP_MAX);
	m->delay = m->maxdelay;
}

// use the shield of a priestess or the vision of a priest
static void mover_shield(mover_t *m) {
	m->next = CMD_STAND;
	if ((m->type == PRIESTESS) && (m->magic >= 50)) {
		m->acting = 1; m->magic -= 50; m->shield = is_computer(m->side) ? 100 : 200;
		cue(16, m->x, m->y);
	}
	if ((m->type == PRIEST) && (m->magic >= 25)) {
		m->acting = 1; m->magic -= 25; m->shield = 5;
		cue(12, m->x, m->y);
		for (int x = 1; x < MAP_SIZE; ++x) for (int y = 1; y < MAP_SIZE; ++y) {
			const int dx = abs(m->x - x), dy = abs(m->y - y);
			if ((dx + dy < 14) && (dx < 10) && (dy < 10)) { reveal(m->side, x, y); give_glimpse(m->side, x, y, SIGHT_VISION); }
		}
	}
	m->moving = 0; m->delay = m->maxdelay;
}

// remove a dead mover from the map
static void mover_die(mover_t *m) {
	static const uint8_t sounds[MOVER_TYPES] = { 8, 9, 9, 11, 10, 9, 9, 9, 13, 14 };
	m->exist = 2; m->dx = m->dy = 0; m->steps = 0; m->delay = 200; m->moving = 0;
	state.world.place[m->x][m->y] = PLACE_FREE;
	cue(sounds[m->type], m->x, m->y);
}

// update a cow
static void update_cow(mover_t *m) {
	uint8_t *hits = &state.world.hits[m->x][m->y];
	if (state.game.god && !state.net.duel && (m->side == 1)) *hits = 0; // cheat
	int16_t *terrain = &state.world.terrain[m->x][m->y];
	if (*hits) {
		const int damage = *hits - m->armour;
		m->next = COW_FLEE; *hits = 0;
		if (damage > 0) m->hp -= damage;
		m->hurt = damage > 4 ? 4 : 3;
		if (m->hp <= 0) { mover_die(m); return; }
	}
	if (m->delay) return;
	m->acting = 0; m->phase = 0;
	if ((*terrain == TERRAIN_HEAL) && (m->hp < m->maxhp)) m->hp++;
	m->cmd = m->next;
	switch (m->cmd) {
		case CMD_MOVE:
			if ((m->x != m->tx) || (m->y != m->ty)) { mover_walk(m); return; }
			m->next = (m->x == m->hx) && (m->y == m->hy) ? COW_WAIT : COW_GRAZE;
			m->moving = 0;
			return;
		case COW_GRAZE:
			m->moving = 0; m->delay = m->maxdelay;
			if (!within(*terrain, 1, TERRAIN_GRASS)) { // look for more grass
				int best = 0, bx = 0, by = 0;
				const int dir = (m->x & 1) ? 1 : -1; // odd cows start at the upper left corner
				for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) {
					const int x = m->x + i * dir, y = m->y + j * dir;
					if (!on_map(x, y) || state.world.place[x][y]) continue;
					const int grass = state.world.terrain[x][y];
					if ((grass > best) && (grass < 9)) { best = grass; bx = x; by = y; }
				}
				if (best) { m->next = CMD_MOVE; mover_goto(m, bx, by); }
				return;
			}
			m->acting = 1; m->wait = mini(m->wait + *terrain, 100); --*terrain;
			if (m->wait >= 100) { m->tx = m->hx; m->ty = m->hy; m->next = COW_HOME; }
			return;
		case COW_HOME:
			if ((m->x != m->hx) || (m->y != m->hy)) { mover_walk(m); return; }
			m->next = COW_MILK; m->moving = 0;
			return;
		case COW_FLEE:
			m->tx = m->hx; m->ty = m->hy; m->next = CMD_MOVE;
			return;
	}
	m->moving = 0; m->delay = m->maxdelay;
}

// milk a cow
static int milk_cow(mover_t *m) {
	if ((m->type != COW) || (m->cmd != COW_MILK) || (m->exist != 1)) return 0;
	if (--m->wait <= 0) { m->wait = 0; m->tx = m->gx; m->ty = m->gy; m->next = CMD_MOVE; }
	return 1;
}

// update a mover
static void update_mover(mover_t *m) {
	if (!m->exist) return;
	if (m->exist == 2) { if (m->delay < 1) m->exist = 0; else m->delay--; return; }
	if (m->type == COW) { update_cow(m); return; }

	// check for hits
	uint8_t *hits = &state.world.hits[m->x][m->y];
	if (state.game.god && !state.net.duel && (m->side == 1)) *hits = 0; // cheat
	if (*hits) {
		const int damage = *hits - m->armour - m->shield;
		*hits = 0;
		if (damage > 0) {
			if (!m->keep && (m->cmd == CMD_ATTACK)) m->next = CMD_STAND;
			if ((m->cmd == CMD_MOVE) || (m->cmd == CMD_BUILD)) m->next = CMD_STAND;
			if (state.world.seen[m->x][m->y] > 60) { // run away from fire
				const int x = m->x, y = m->y;
				for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) {
					if (!on_map(x + i, y + j) || state.world.place[x + i][y + j] || (state.world.seen[x + i][y + j] >= 2)) continue;
					mover_goto(m, x + i, y + j); mover_command(m, CMD_MOVE);
				}
			}
			if ((m->type == PRIESTESS) && (m->magic > 49) && is_computer(m->side)) m->next = CMD_SHIELD;
			m->hp -= damage; m->hurt = 5;
			if (m->hp <= 0) { mover_die(m); return; }
		}
	}
	if (m->shield) m->shield--;
	if (m->delay) return;

	// commanders become stronger with experience
	if (m->type == COMMANDER) {
		if (m->magic > 30) m->damage = 7;
		if (m->magic > 55) m->armour = 3;
		if (m->magic > 70) m->damage = 8;
		if (m->magic > 99) m->armour = 4;
		m->magic = mini(m->magic, 100);
	}

	// automatic behaviour of the enemy
	const int terrain = state.world.terrain[m->x][m->y];
	if (is_computer(m->side)) {
		if ((m->cmd == CMD_STAND) && (terrain == 0xa3)) { mover_goto(m, m->x + 2, m->y - 3); mover_command(m, CMD_MOVE); } // leave the barn
		if ((m->hp < 6) && state.campaign.difficulty && (m->cmd != CMD_MOVE) && state.world.heal_x) {
			mover_goto(m, state.world.heal_x, state.world.heal_y); mover_command(m, CMD_MOVE);
		}
		if ((m->hp == m->maxhp) && (m->cmd == CMD_STAND) && (m->x == state.world.heal_x) && (m->y == state.world.heal_y)) {
			mover_goto(m, m->x + 5, m->y + 5); mover_command(m, CMD_MOVE);
		}
	}

	// regeneration
	m->acting = 0; m->phase = 0;
	if ((terrain == TERRAIN_HEAL) && (m->hp < m->maxhp)) m->hp++;
	if ((is_caster(m->type) || (m->type == SNAKE)) && (m->magic < 100)) m->magic++;
	if ((m->type == SNAKE) && (m->magic > 9) && (m->hp < 25)) { m->hp++; m->magic -= 10; }

	// execute the command
	if ((m->cmd == CMD_BUILD) && (m->next != CMD_BUILD)) state.world.seen[m->tx][m->ty] = SEEN_YES;
	m->cmd = m->next;
	switch (m->cmd) {
		case CMD_STAND: if (mover_look(m)) { m->next = CMD_ATTACK; return; } break;
		case CMD_MOVE:
			if ((m->x == m->tx) && (m->y == m->ty)) { m->next = CMD_STAND; m->moving = 0; return; }
			mover_walk(m);
			return;
		case CMD_ATTACK: case CMD_GUARD_ATTACK: mover_attack(m); return;
		case CMD_GUARD: if (mover_look(m)) { m->next = CMD_GUARD_ATTACK; return; } break;
		case CMD_STORM: mover_storm(m); return;
		case CMD_BUILD: mover_work(m); return;
		case CMD_SHIELD: mover_shield(m); return;
	}
	m->moving = 0; m->delay = m->maxdelay;
}

// animate a mover
static void animate_mover(mover_t *m) {
	static const uint8_t offset_x[MOVER_TYPES][17] = {
		{0,1,2,3,5,6,8,9,11,12,13,14,16,15,15,15,15}, {0,1,2,3,4,6,8,10,12,14,16,25,15,15,15,15,15},
		{0,2,4,6,8,10,12,14,16,15,15,15,15,15,15,15,15}, {0,1,2,3,4,5,6,7,8,10,11,12,13,14,16,15,15},
		{0,1,2,3,4,5,6,7,7,8,9,10,11,12,13,14,15}, {0,1,3,5,6,8,9,11,12,14,16,15,15,15,15,15,15},
		{0,1,3,5,6,8,9,11,12,14,16,15,15,15,15,15,15}, {0,1,3,5,6,8,9,11,12,14,15,15,15,15,15,15,15},
		{0,1,2,3,4,5,6,7,7,8,9,10,11,12,13,14,15}, {0,3,5,7,9,12,14,15,15,8,9,10,11,12,13,14,15},
	};
	static const uint8_t offset_y[MOVER_TYPES][17] = {
		{0,1,2,3,5,6,8,9,11,12,13,14,15,15,15,15,15}, {0,1,2,5,6,7,8,10,11,12,14,25,15,15,15,15,15},
		{0,1,3,5,7,9,11,13,14,15,15,15,15,15,15,15,15}, {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,15},
		{0,1,2,3,4,5,6,7,7,8,9,10,11,12,13,14,14}, {0,1,2,5,6,7,8,10,11,12,14,25,15,15,15,15,15},
		{0,1,2,5,6,7,8,10,11,12,14,25,15,15,15,15,15}, {0,1,2,5,6,7,8,10,11,12,14,25,15,15,15,15,15},
		{0,1,2,3,4,5,6,7,7,8,9,10,11,12,13,14,14}, {0,3,5,7,9,12,14,14,14,8,9,10,11,12,13,14,14},
	};
	static const uint8_t phases[MOVER_TYPES][19] = { // the last two entries are the delays for the attack phases
		{0,0,0,1,1,1,0,0,0,2,2,2,0,0,1,1,0,8,4}, {0,0,1,1,1,0,0,2,2,2,0,0,0,0,0,0,0,6,3}, {0,0,2,2,0,0,1,1,1,0,0,0,0,0,0,0,0,4,2},
		{0,0,1,1,1,1,0,0,0,0,2,2,2,2,0,0,0,11,8}, {0,0,2,2,2,2,0,0,0,0,0,1,1,1,1,0,0,13,9}, {0,0,2,2,2,0,0,0,1,1,1,0,0,0,0,0,0,6,3},
		{0,0,2,2,2,0,0,0,1,1,1,0,0,0,0,0,0,6,3}, {0,0,2,2,2,0,0,1,1,1,1,0,0,0,1,1,0,5,2}, {0,0,1,1,1,1,0,0,0,0,0,2,2,2,2,0,0,8,2},
		{0,1,1,0,2,2,0,0,0,0,0,2,2,2,2,0,0,4,2},
	};
	update_shot(&m->shot);
	const int delay = clampi(m->delay, 0, 16);
	if ((m->phase > 2) && !m->acting) m->phase = 0;
	if (m->moving) m->phase = phases[m->type][delay];
	else if (m->acting) {
		if (m->delay > m->maxdelay - 2) m->phase = 3;
		if (m->delay == phases[m->type][17]) m->phase = 4;
		if (m->delay == phases[m->type][18]) m->phase = m->type == COW ? 0 : 1;
		if (!m->dx && !m->dy) m->dy = -1;
	}
	if (m->cmd == CMD_STAND) m->moving = 0;

	// look around while standing
	if ((m->exist == 1) && (m->delay == 3) && ((m->cmd == CMD_STAND) || (m->cmd == CMD_GUARD))) {
		if (m->turn < 4) m->turn++;
		else {
			m->turn = 0;
			if (++m->dx > 1) { m->dx = -1; m->dy--; }
			if (m->dy < -1) m->dy = 1;
		}
	}
	m->ox = m->moving ? signi(m->dx) * offset_x[m->type][delay] : 0;
	m->oy = m->moving ? signi(m->dy) * offset_y[m->type][delay] : 0;
	if (m->acting && (m->phase > 2) && mover_wide(m->type)) {
		if (m->dy > 0) m->oy -= 7;
		if (m->dx > 0) m->ox -= 8;
	}
	if (m->hurt) m->hurt--;
	if (m->delay) m->delay--;
}


//==[[ House Routines ]]================================================================================================

// set all tiles of a house
static void house_tiles(const house_t *h, const int first) {
	for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i) state.world.terrain[h->x + i][h->y + j] = first + j * 3 + i;
}

// create a new house or its foundation
static void house_create(house_t *h, const int x, const int y, const int type, const bool done, const int side, const int nr) {
	static const uint8_t capacity[] = { 0, 0, 3, 6, 3, 4, 1 };
	if (!in_map(x, y) || !in_map(x + 2, y + 2)) return;
	*h = (house_t){ .state = done ? HOUSE_DONE : HOUSE_BASE, .side = side, .id = (side << 8) + nr * 10, .x = x, .y = y, .type = type, .capacity = capacity[type] };
	h->maxhp = 200 - type * 10 + (is_computer(side) ? 100 : 0);
	h->hp = done ? h->maxhp : 30;
	house_tiles(h, done ? type * 20 + 0x75 : TERRAIN_BASE);
	for (int i = -2; i < 5; ++i) for (int j = -2; j < 5; ++j) reveal(side, x + i, y + j);
	auto place = state.world.place;
	place[x][y] = place[x + 1][y] = h->id;
	place[x + 2][y] = place[x + 2][y + 1] = h->id + 1;
	place[x][y + 1] = place[x + 1][y + 1] = h->id + 2;
	if (type != HOUSE_KNIGHT) place[x + 1][y + 2] = h->id + 3;
	place[x + 2][y + 2] = h->id + 3;
	place[x][y + 2] = PLACE_FREE;
}

// destroy a house
static void house_destroy(house_t *h) {
	static const uint8_t fire[3][3] = { {0x51, 0x5f, 0x4f}, {0x58, 0x58, 0x58}, {0x51, 0x58, 0x53} };
	h->hp = 0; h->state = HOUSE_RUIN;
	house_tiles(h, TERRAIN_RUIN);
	for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) {
		const bool door = (j == 2) && ((i == 0) || ((i == 1) && (h->type == HOUSE_KNIGHT)));
		if (!door) state.world.place[h->x + i][h->y + j] = PLACE_FREE;
		state.world.seen[h->x + i][h->y + j] = fire[i][j];
	}
	cue(17, h->x, h->y);
}

// update a house
static void update_house(house_t *h) {
	if (h->state == HOUSE_NONE) return;

	// collect the work of all axemen
	if (h->hp < h->maxhp) {
		int work = 0;
		for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) {
			uint8_t *seen = &state.world.seen[h->x + i][h->y + j];
			if (*seen < SEEN_WORK) continue;
			work += *seen * 2 - 438 + (is_computer(h->side) ? 3 : 0);
			*seen = SEEN_YES;
		}
		h->hp = mini(h->hp + work, h->maxhp);
	}
	if ((h->state == HOUSE_BASE) && (h->hp > h->maxhp / 2)) { h->state = HOUSE_HALF; house_tiles(h, h->type * 20 + 0x7f); }
	if ((h->state == HOUSE_HALF) && (h->hp >= h->maxhp)) {
		h->state = HOUSE_DONE; house_tiles(h, h->type * 20 + 0x75);
		state.world.place[h->x + 1][h->y + 1] = h->id;
		cue(18, h->x, h->y);
	}

	// update all inhabitants
	h->count = 0;
	for (int i = 0; i < HOUSE_MOVERS; ++i) { update_mover(&h->movers[i]); if (h->movers[i].exist) h->count++; }
	if ((h->state == HOUSE_RUIN) && !h->count) { h->state = HOUSE_NONE; return; }
	if (h->state != HOUSE_DONE) h->count = h->capacity;

	// check for hits
	if (h->state != HOUSE_RUIN) {
		int damage = 0;
		state.world.hits[h->x + 1][h->y + 1] = 0;
		for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) {
			if ((i == 0) && (j == 2)) continue; // door
			damage += state.world.hits[h->x + i][h->y + j]; state.world.hits[h->x + i][h->y + j] = 0;
		}
		if (damage) {
			if (is_mine(h->side)) message("Das Dorf wird angegriffen !!!");
			h->hp -= damage;
			if (h->hp <= 0) house_destroy(h);
		}
	}
	if (h->state != HOUSE_DONE) return;

	// damaged houses are visible and burning
	uint8_t *seen = &state.world.seen[h->x + 1][h->y + 1];
	if (h->hp < h->maxhp) *seen = SEEN_YES;
	if (h->hp < 120) *seen = h->hp < 35 ? 0x64 : h->hp < 70 ? 0x4e : 0x4a;

	// animation
	static const struct { uint8_t x, y, first, second; } frames[] = { {}, {1, 0, 0x8a, 0x92}, {2, 1, 0xa2, 0xa6}, {2, 0, 0xb3, 0xba}, {1, 1, 0xc9, 0xce}, {1, 1, 0xdd, 0xe2}, {2, 0, 0xef, 0xf6} };
	if (++h->anim > 4) h->anim = 0;
	auto frame = &frames[h->type];
	if (h->anim == 1) state.world.terrain[h->x + frame->x][h->y + frame->y] = frame->second;
	if (h->anim == 3) state.world.terrain[h->x + frame->x][h->y + frame->y] = frame->first;
}

// what a house offers in one of its slots: something to build or a new mover
typedef struct slot_t {
	uint8_t build, icon; // input mode and button for building
	bool produce;
	uint8_t mover; // type of the produced mover
} slot_t;

// the five slots of every house, the house for a build mode is MODE_BARN + type - HOUSE_BARN
static const slot_t house_slots[HOUSE_KNIGHT + 1][6] = {
	[HOUSE_MAIN] = {
		[1] = { .build = MODE_ROAD }, // drawn with a road tile instead of a button
		[3] = { .build = MODE_BARN, .icon = 9 },
		[4] = { .build = MODE_BARN + HOUSE_HUNTER - HOUSE_BARN, .icon = 10 },
		[5] = { .build = MODE_BARN + HOUSE_PRIEST - HOUSE_BARN, .icon = 11 },
	},
	[HOUSE_BARN] = { [2] = { .produce = true, .mover = COW } },
	[HOUSE_HUNTER] = {
		[2] = { .produce = true, .mover = AXEMAN },
		[3] = { .produce = true, .mover = ARCHER },
		[5] = { .build = MODE_BARN + HOUSE_FIGHTER - HOUSE_BARN, .icon = 12 },
	},
	[HOUSE_PRIEST] = { [3] = { .produce = true, .mover = PRIESTESS }, [5] = { .produce = true, .mover = PRIEST } },
	[HOUSE_FIGHTER] = {
		[1] = { .build = MODE_FENCE, .icon = 14 },
		[3] = { .produce = true, .mover = SWORDSMAN },
		[4] = { .produce = true, .mover = SPEARMAN },
		[5] = { .build = MODE_KNIGHT, .icon = 13 },
	},
	[HOUSE_KNIGHT] = { [5] = { .produce = true, .mover = COMMANDER } },
};

// return a slot of the house, it is empty when there is nothing to offer
static slot_t house_slot(const house_t *h, const int slot) {
	if (!within(h->type, HOUSE_MAIN, HOUSE_KNIGHT) || !within(slot, 1, 5)) return (slot_t){};
	return house_slots[h->type][slot];
}

// return the build mode for a slot of the house (0 = produce a mover)
static int house_action(const house_t *h, const int slot) {
	const slot_t s = house_slot(h, slot);
	return s.produce ? 0 : s.build ? s.build : MODE_SELECT;
}

// return the milk which is necessary for a slot of a house (also used for buildings)
static inline int slot_cost(const int slot) {
	return slot * 200 + 50;
}

// produce a new mover and return its costs
static int house_produce(house_t *h, const int slot) {
	if ((h->state != HOUSE_DONE) || (h->count >= h->capacity)) return 0;
	const slot_t product = house_slot(h, slot);
	int nr = -1;
	for (int i = HOUSE_MOVERS - 1; i >= 0; --i) if (!h->movers[i].exist) nr = i;
	if ((nr < 0) || !product.produce) return 0;

	// find a place next to the house
	int px = 0, py = 0;
	if (!state.world.place[h->x][h->y + 2]) { px = h->x; py = h->y + 2; }
	else for (int x = h->x - 1; x < h->x + 4; ++x) for (int y = h->y - 1; y < h->y + 4; ++y) {
		if (on_map(x, y) && !state.world.place[x][y]) { px = x; py = y; }
	}
	if (!px || !py) return 0;
	mover_t *m = &h->movers[nr];
	mover_create(m, h->id + 4 + nr, h->side, product.mover, px, py, 0);
	if (product.mover == COW) { m->hx = h->x; m->hy = h->y + 2; }
	if (!is_computer(h->side)) { mover_command(m, CMD_MOVE); mover_goto(m, h->x - 2, h->y + 4); }
	return slot_cost(slot);
}


//==[[ Player Routines ]]===============================================================================================

// return the selected mover
static mover_t *get_mover(player_t *p, const int nr, const int index) {
	return nr < NR_FREE ? &p->houses[nr].movers[index] : &p->movers[index];
}

// return the "house number" and the index for a number between 0 and MOVER_SLOTS
static inline int slot_nr(const int slot) { return mini(slot / HOUSE_MOVERS, NR_FREE); }
static inline int slot_index(const int slot) { return slot - slot_nr(slot) * HOUSE_MOVERS; }
static inline mover_t *slot_mover(player_t *p, const int slot) { return get_mover(p, slot_nr(slot), slot_index(slot)); }

// find the mover which belongs to a value of the "place" layer, houses and things are no movers
static bool place_mover(const int place, select_t *s) {
	if (!is_owned(place)) return false;
	const int number = place & 255, nr = number / 10, rest = number % 10;
	if ((nr < HOUSE_COUNT) && (rest < 4)) return false;
	*s = (select_t){ .side = (place >> 8) - 1, .mover = true, .nr = mini(nr, NR_FREE), .index = nr < HOUSE_COUNT ? rest - 4 : clampi(number - 200, 0, MOVER_COUNT - 1) };
	return true;
}

// call a function for all movers of a side
static void each_mover(player_t *p, void (*func)(mover_t *m)) {
	for (int i = 0; i < HOUSE_COUNT; ++i) for (int k = 0; k < HOUSE_MOVERS; ++k) func(&p->houses[i].movers[k]);
	for (int i = 1; i < MOVER_COUNT; ++i) func(&p->movers[i]);
}

// check if something can be built at this place, a preview does not tell anything about the fog of war
static bool can_build(const int side, const int mode, const int x, const int y, const bool preview) {
	const int size = mode >= MODE_BARN ? 3 : 1;
	if (!in_map(x, y) || !in_map(x + size - 1, y + size - 1)) return false;
	bool road = mode == MODE_FENCE;
	for (int i = -1; i <= size; ++i) for (int k = 0; k < size; ++k) { // a road is necessary next to it
		if (preview) road |= is_road(get_tile(x + i, y + k).terrain) || is_road(get_tile(x + k, y + i).terrain);
		else road |= is_road(state.world.terrain[x + i][y + k]) || is_road(state.world.terrain[x + k][y + i]);
	}
	if (!road) return false;
	for (int i = 0; i < size; ++i) for (int k = 0; k < size; ++k) {
		int terrain = state.world.terrain[x + i][y + k], place = state.world.place[x + i][y + k];
		if (preview) { const tile_t tile = get_tile(x + i, y + k); terrain = tile.terrain; place = tile.place; }
		if ((place > (mode == MODE_ROAD ? PLACE_WATER : PLACE_FREE)) || !is_known(side, x + i, y + k)) return false;
		if (is_bridge(terrain) || is_house(terrain)) return false;
	}
	return true;
}

// give the current order to a single mover
static void order_mover(player_t *p, mover_t *m) {
	const int cmd = p->order.cmd;
	mover_command(m, cmd);
	if ((cmd == CMD_MOVE) || (cmd == CMD_STORM) || (cmd == CMD_BUILD)) mover_goto(m, p->order.x, p->order.y);
	if (cmd == CMD_ATTACK) {
		m->target = p->order.target; m->keep = 1;
		if (is_limited(p->side)) { m->tx = p->order.x; m->ty = p->order.y; } // the target may have left this place
	}
}

// show and play that something new was built
static void show_building(const player_t *p, const int x, const int y, const int size) {
	for (int i = -1; i <= size; ++i) for (int j = -1; j <= size; ++j) give_glimpse(p->side, x + i, y + j, SIGHT_FIGHT);
	cue(20, x, y);
}

// build something new
static void order_build(player_t *p) {
	const int x = p->order.x, y = p->order.y;
	int16_t *terrain = &state.world.terrain[x][y], *place = &state.world.place[x][y];
	if ((state.net.duel || is_limited(p->side)) && !can_build(p->side, p->order.cmd, x, y, false)) { // the place could be occupied in the meantime
		if (state.world.fog && is_mine(p->side)) message("Hier ist kein Platz !");
		return;
	}
	if (p->order.cmd == MODE_ROAD) {
		if ((p->milk >= 45) && (*place == PLACE_FREE)) {
			*terrain = TERRAIN_ROAD; smooth_cross(x, y, TERRAIN_ROAD);
			p->milk -= 45; show_building(p, x, y, 1);
		} else if ((p->milk >= 45) && (*place == PLACE_WATER)) {
			*place = PLACE_BRIDGE; p->milk = maxi(p->milk - 80, 0); show_building(p, x, y, 1);
		}
	} else if (p->order.cmd == MODE_FENCE) {
		if (p->milk < 50) return;
		*terrain = TERRAIN_FENCE_BASE; p->milk = maxi(p->milk - 60, 0);
		smooth_way(x - 1, y, TERRAIN_ROAD); smooth_way(x + 1, y, TERRAIN_ROAD);
		smooth_way(x, y - 1, TERRAIN_ROAD); smooth_way(x, y + 1, TERRAIN_ROAD);
		show_building(p, x, y, 1);
	} else {
		int nr = -1;
		for (int i = 0; i < HOUSE_COUNT; ++i) if (p->houses[i].state == HOUSE_NONE) nr = i;
		const int cost = slot_cost(mini(p->order.cmd - 1, 5));
		if ((nr < 0) || (p->milk < cost)) return;
		house_create(&p->houses[nr], x, y, p->order.cmd - 2, false, p->side, nr);
		p->milk -= cost; show_building(p, x, y, 3);
		for (int i = -1; i < 4; ++i) for (int j = -1; j < 4; ++j) smooth_way(x + i, y + j, TERRAIN_ROAD);
	}
}

// update a side
static void update_player(player_t *p) {
	house_t *h = &p->houses[clampi(p->order.nr, 0, HOUSE_COUNT - 1)];
	switch (p->order.kind) {
		case ORDER_HOUSE:
			if (state.net.duel && house_action(h, p->order.cmd)) break;
			if (p->order.cmd == 1) { // repair
				if (p->milk < 250) break;
				if (h->hp < h->maxhp) { p->milk -= 250; h->hp = mini(h->hp + 30, h->maxhp); }
			} else if (p->milk >= slot_cost(p->order.cmd)) p->milk -= house_produce(h, p->order.cmd);
			break;
		case ORDER_MOVER: order_mover(p, get_mover(p, p->order.nr, p->order.index)); break;
		case ORDER_BUILD: order_build(p); break;
		case ORDER_GROUP:
			for (int slot = 0; slot < MOVER_SLOTS; ++slot) {
				if (p->order.members[slot >> 3] & (1 << (slot & 7))) order_mover(p, slot_mover(p, slot));
			}
			break;
	}
	p->order.kind = ORDER_NONE; p->order.cmd = 0;

	// collect the milk
	for (int i = 0; i < HOUSE_COUNT; ++i) if (p->houses[i].type == HOUSE_BARN) for (int k = 0; k < HOUSE_MOVERS; ++k) p->milk += milk_cow(&p->houses[i].movers[k]);
	for (int i = 1; i < MOVER_COUNT; ++i) p->milk += milk_cow(&p->movers[i]);
	p->milk = mini(p->milk, p->maxmilk);

	// only one half is updated in a single step
	p->toggle = !p->toggle;
	for (int i = p->toggle ? 1 : MOVER_COUNT / 2; i < (p->toggle ? MOVER_COUNT / 2 : MOVER_COUNT); ++i) update_mover(&p->movers[i]);
	for (int i = p->toggle ? 0 : HOUSE_COUNT / 2; i < (p->toggle ? HOUSE_COUNT / 2 : HOUSE_COUNT); ++i) update_house(&p->houses[i]);
	state.world.searches = 0;
}


//==[[ Fog Of War Routines ]]===========================================================================================

/*
	Every step calculates which tiles are visible for a side (world.sight). Tiles which were explored (world.known), but
	are not visible anymore are shown as they were seen the last time (game.memory). The memory is only used for the
	display and for the mouse, it never has an influence on the game itself.
*/

// mark a tile as visible at the moment
static void see_tile(const int side, const int x, const int y) {
	if (on_map(x, y)) state.world.sight[x][y] |= side;
}

// let a mover see its surrounding
static void see_mover(mover_t *m) {
	if (m->exist == 1) each_around(m->side, m->x, m->y, 1, m->sight, see_tile);
}

// let a house see its surrounding
static void see_house(const house_t *h) {
	if ((h->state == HOUSE_NONE) || (h->state == HOUSE_RUIN)) return;
	each_around(h->side, h->x, h->y, 3, HOUSE_SIGHT, see_tile);
}

// calculate the visible tiles for all human players
static void update_sight(void) {
	auto w = &state.world;
	if (!w->fog) return;
	memset(w->sight, 0, sizeof(w->sight));
	for (int side = 1; side <= 2; ++side) {
		if (!is_limited(side)) continue;
		player_t *p = &state.players[side - 1];
		each_mover(p, see_mover);
		for (int i = 0; i < HOUSE_COUNT; ++i) see_house(&p->houses[i]);
		for (int x = 0; x < MAP_SIZE; ++x) for (int y = 0; y < MAP_SIZE; ++y) {
			if (w->glimpse[side - 1][x][y]) w->sight[x][y] |= side;
			if (w->sight[x][y] & side) reveal(side, x, y);
		}
	}
}

// remember the current state of a tile, but no movers and no fire
static void remember(const int x, const int y) {
	const auto w = &state.world;
	const int place = w->place[x][y], seen = w->seen[x][y];
	select_t found;
	const bool mover = place_mover(place, &found);
	state.game.memory[x][y] = (tile_t){ .terrain = w->terrain[x][y], .place = mover ? PLACE_FREE : place, .seen = seen > SEEN_ASH ? SEEN_YES : seen, .known = true };
}

// remember all visible tiles
static void update_memory(void) {
	const auto w = &state.world;
	if (!w->fog) return;
	for (int x = 0; x < MAP_SIZE; ++x) for (int y = 0; y < MAP_SIZE; ++y) {
		const tile_t *tile = &state.game.memory[x][y];
		if (!in_view(x, y)) { if (!tile->known && visible(x, y)) remember(x, y); continue; }
		const int place = tile->place, nr = (place & 255) / 10;
		remember(x, y);
		if (!is_owned(place) || (nr >= HOUSE_COUNT) || (w->place[x][y] == place)) continue;
		const house_t *h = &state.players[(place >> 8) - 1].houses[nr]; // forget the complete house when a destroyed part is visible
		if (((h->state != HOUSE_NONE) && (h->state != HOUSE_RUIN)) || !within(x, h->x, h->x + 2) || !within(y, h->y, h->y + 2)) continue;
		for (int i = 0; i < 9; ++i) if (visible(h->x + i % 3, h->y + i / 3)) remember(h->x + i % 3, h->y + i / 3);
	}
}

// let time go by
static void update_fog(void) {
	auto w = &state.world;
	if (!w->fog) return;
	for (int side = 0; side < 2; ++side) for (int x = 0; x < MAP_SIZE; ++x) for (int y = 0; y < MAP_SIZE; ++y) {
		if (w->glimpse[side][x][y]) w->glimpse[side][x][y]--;
	}
	update_sight();
	update_memory();
}

// start with the fog of war, all explored tiles are remembered with their current state
static void start_fog(const bool fog) {
	auto w = &state.world;
	w->fog = fog;
	memset(w->glimpse, 0, sizeof(w->glimpse));
	memset(state.game.memory, 0, sizeof(state.game.memory));
	if (!state.net.duel) for (int x = 0; x < MAP_SIZE; ++x) for (int y = 0; y < MAP_SIZE; ++y) w->known[x][y] = w->seen[x][y] != SEEN_NO;
	update_sight();
	update_memory();
}


//==[[ Computer Player Routines ]]======================================================================================

// send a mover to a position
static void ai_send(mover_t *m, const int x, const int y) {
	mover_goto(m, x, y); mover_command(m, CMD_MOVE);
}

// send a mover to the unit of the player which is the nearest one to a position
static void ai_hunt_from(mover_t *m, const int from_x, const int from_y) {
	int x, y;
	find_player(from_x, from_y, &x, &y);
	ai_send(m, x, y);
}

// send a mover to the nearest unit of the player
static void ai_hunt(mover_t *m) { ai_hunt_from(m, m->x, m->y); }

// repair damaged houses and defend them
static void ai_repair(player_t *p) {
	for (int i = 0; i < HOUSE_COUNT; ++i) {
		house_t *h = &p->houses[i];
		if (!h->hp || (h->hp >= h->maxhp)) continue;
		p->order.kind = ORDER_HOUSE; p->order.nr = i; p->order.cmd = 1;
		int x, y;
		find_player(h->x, h->y, &x, &y);
		for (int k = 0; k < HOUSE_MOVERS; ++k) for (int own = 0; own < 2; ++own) {
			mover_t *m = own ? &h->movers[k] : &p->movers[k + 1];
			if ((m->type == AXEMAN) && (m->cmd != CMD_BUILD)) { mover_goto(m, h->x + (k & 2), h->y); mover_command(m, CMD_BUILD); }
			if ((m->type <= AXEMAN) || (m->cmd != CMD_STAND)) continue;
			if (own) { m->target = state.world.place[x][y]; m->keep = 1; mover_command(m, CMD_ATTACK); }
			else ai_send(m, x, y);
		}
	}
}

// control a complete village
static void ai_village(player_t *p) {
	auto ai = &state.ai;
	if (!ai->stage) { ai->income = state.campaign.difficulty * 10 + 4; ai->stage = 1; ai->timer = 0; ai->house = 0; }
	p->milk += ai->income;
	ai_repair(p);
	if (ai->stage < 4 && ai->house >= HOUSE_COUNT) ai->house = 0;
	house_t *h = &p->houses[clampi(ai->house, 0, HOUSE_COUNT - 1)];
	const int chance = SDL_rand(4);
	switch (ai->stage) {
		case 1: // produce something
			if (h->state != HOUSE_DONE) { ai->stage = 2; return; }
			if (p->milk < 1050) return;
			p->order.kind = ORDER_HOUSE; p->order.nr = ai->house; p->order.cmd = 0;
			switch (h->type) {
				case HOUSE_MAIN: p->order.cmd = 1; break;
				case HOUSE_BARN: p->order.cmd = 2; break;
				case HOUSE_HUNTER: p->order.cmd = 2 + (chance & 1); break;
				case HOUSE_PRIEST: p->order.cmd = 3 + (chance & 2); break;
				case HOUSE_FIGHTER: p->order.cmd = 3 + (chance & 1); break;
				case HOUSE_KNIGHT: p->order.cmd = 5; break;
			}
			ai->stage = 2;
			return;
		case 2: // send new movers to their positions
			ai->stage = 3;
			if ((h->state == HOUSE_NONE) || (h->type <= HOUSE_MAIN)) return;
			if (h->type == HOUSE_BARN) {
				int x, y;
				find_grass(ai->pasture_x, ai->pasture_y, &x, &y);
				for (int i = 0; i < 3; ++i) if ((h->movers[i].cmd == CMD_STAND) || (h->movers[i].cmd == COW_WAIT)) ai_send(&h->movers[i], x, y);
				return;
			}
			for (int i = 0; i < HOUSE_MOVERS; ++i) {
				static const int guard[3][2] = { {-1, -1}, {3, -1}, {3, 3} };
				mover_t *m = &h->movers[i];
				if ((m->cmd != CMD_STAND) || (m->hp <= 5)) continue;
				if ((i == 3) && state.campaign.difficulty && (ai->house & 1)) ai_hunt(m);
				else if (i & 1) ai_send(m, ai->rally_x, ai->rally_y);
				else ai_send(m, h->x + guard[i / 2][0], h->y + guard[i / 2][1]);
			}
			return;
		case 3: // wait until there are enough fighters
			int spare = 0;
			for (int i = 0; i < HOUSE_COUNT; ++i) if (p->houses[i].state == HOUSE_DONE) spare += p->houses[i].capacity - p->houses[i].count;
			ai->timer++;
			if ((spare > 5) || (80 - state.campaign.difficulty * 20 > ai->timer)) { ai->house++; ai->stage = 1; return; }
			ai->timer = 0; ai->stage = 4; ai->house = 0;
			return;
		case 4: // attack
			if (ai->house >= HOUSE_COUNT) { ai->stage = 5; ai->timer = 0; return; }
			ai->house++;
			if ((h->state == HOUSE_NONE) || (h->type < HOUSE_HUNTER)) return;
			for (int i = 0; i < HOUSE_MOVERS; ++i) if ((i != 2) && (i != 4) && (h->movers[i].exist == 1)) ai_hunt(&h->movers[i]);
			return;
		case 5: // take a break
			if (++ai->timer >= 500) { ai->house = 0; ai->stage = 1; ai->timer = 0; }
			return;
	}
}

// guards are always returning to their positions
static void ai_guards(player_t *p) {
	auto ai = &state.ai;
	switch (ai->stage) {
		case 0: ai->stage = 1; ai->index = 1; ai->timer = 0; return;
		case 1:
			if (ai->index >= MOVER_COUNT - 1) { ai->timer = 20; ai->stage = 2; return; }
			mover_t *m = &p->movers[ai->index];
			if (m->exist == 1) {
				p->order.kind = ORDER_MOVER; p->order.cmd = CMD_MOVE; p->order.nr = NR_FREE; p->order.index = ai->index;
				p->order.x = m->hx; p->order.y = m->hy;
			}
			ai->index++;
			return;
		case 2: if (ai->timer > 0) ai->timer--; else { ai->stage = 3; ai->index = 1; } return;
		case 3: ai->stage = 1; return;
	}
}

// from time to time a wanderer shows up
static void ai_wanderer(player_t *p) {
	mover_t *m = &p->movers[1];
	if ((state.world.guest_clock == 25) && (m->exist == 1)) ai_hunt_from(m, 1, 5); // always seen from the starting point
	if (state.world.guest_clock < 150 - state.campaign.difficulty * 50) { state.world.guest_clock++; return; }
	state.world.guest_clock = 0;
	if (m->exist || state.world.place[1][5]) return;
	mover_create(m, PLACE_ENEMY + 201, 2, 1 + SDL_rand(8), 1, 5, 0);
	m->hx = m->hy = 10; // guards are sending the wanderer to this place
	ai_hunt(m);
}


//==[[ Level Routines ]]================================================================================================

// return the start of a section in one of the text files (sections are separated by $)
static const char *find_section(const char *data, const size_t size, const int number, const char **end) {
	const char *pos = data, *stop = data + size;
	for (int i = 0; i < number; ++i) {
		pos = memchr(pos, '$', stop - pos);
		if (!pos) return nullptr;
		++pos;
	}
	const char *next = memchr(pos, '$', stop - pos);
	*end = next ? next : stop;
	return pos;
}

// load the text for a level and optionally the aims, return the number of lines
static int load_text(const int mode, const int number, char lines[TEXT_LINES][128], char aims[2][128]) {
	const char *end = nullptr, *pos = find_section(state.assets.text, state.assets.text_size, mode * 30 + number, &end);
	int count = 0, aim = -1;
	if (aims) aims[0][0] = aims[1][0] = 0;
	while (pos && (pos < end)) {
		const char *start = memchr(pos, '!', end - pos);
		if (!start) break;
		++start;
		const char *stop = memchr(start, '%', end - start);
		if (!stop) break;
		const size_t length = SDL_min((size_t)(stop - start), 127);
		const bool last = memchr(start, '~', length); // marks the end of the text
		char *dst = nullptr;
		if (!last && (aim < 0) && (count < TEXT_LINES)) dst = lines[count++];
		if (!last && aims && within(aim, 0, 1)) dst = aims[aim++];
		if (dst) { memcpy(dst, start, length); dst[length] = 0; }
		if (last) { if (!aims) break; aim = 0; }
		pos = stop + 1;
		// some texts are finished without a complete line
		if (aim < 0) for (const char *c = pos; (c < end) && (*c != '!'); ++c) if (*c == '~') { aim = 0; break; }
		if ((aim == 0) && !aims) break;
	}
	return count;
}

// translate a character from the level file into terrain, returns false for unknown characters
static bool level_terrain(const uint8_t ch, int *terrain, int *place) {
	static const struct { uint8_t ch; int16_t terrain; int8_t blocked; } tiles[] = { // blocked: -1 = keep the current value
		{'a',54,-1}, {'b',55,-1}, {'c',56,-1}, {'d',57,-1}, {'e',58,1}, {'f',59,0}, {'g',60,1}, {'h',61,1}, {'i',62,1}, {'j',63,1},
		{'k',64,1}, {'l',65,1}, {'m',66,1}, {'n',67,-1}, {'o',68,1}, {'p',69,1}, {0xd3,9,1}, {0xc9,10,1}, {0xba,11,1}, {0xd9,12,1},
		{0xc4,13,1}, {0xb8,14,1}, {0xb3,15,1}, {0xcd,16,1}, {'s',17,0}, {0xbc,18,1}, {0xd4,19,1}, {0xda,20,1}, {0xb7,21,1},
		{'u',TERRAIN_HEAL,-1}, {'.',TERRAIN_HEAL,-1}, {'/',TERRAIN_POTION,-1}, {'^',TERRAIN_GOAL,-1}, {'q',TERRAIN_EARTH,-1}, {'t',TERRAIN_ROAD,-1},
	};
	for (int i = 0; i < (int)SDL_arraysize(tiles); ++i) if (tiles[i].ch == ch) {
		*terrain = tiles[i].terrain;
		if (tiles[i].blocked >= 0) *place = tiles[i].blocked ? PLACE_BLOCKED : PLACE_FREE;
		return true;
	}
	if (within(ch, '1', '8')) { *terrain = TERRAIN_BRIDGE + ch - '1'; return true; }
	if (within(ch, 'A', 'G')) { *terrain = TERRAIN_TREE + ch - 'A'; *place = PLACE_THING + state.world.things++; return true; }
	if (ch == 'r') { *terrain = TERRAIN_FENCE; *place = PLACE_THING + state.world.things++; return true; }
	if (ch == 'w') { *terrain = TERRAIN_WATER; *place = PLACE_WATER; return true; }
	return false;
}

// parse the settings of a level
static const char *level_header(const char *pos, const char *end) {
	auto w = &state.world;
	const char *map = memchr(pos, '!', end - pos);
	if (map) end = map; // never read settings from the map
	for (; pos < end; ++pos) {
		const int a = pos + 1 < end ? pos[1] - '0' : 0, b = pos + 2 < end ? pos[2] - '0' : 0;
		switch (*pos) {
			case 'D': w->ai = a; ++pos; break;
			case 'E': w->goal = a; ++pos; break;
			case 'G': w->wanderer = true; break;
			case 'P': w->potion = a != 0; ++pos; break;
			case 'M': w->maxmilk = a ? a * 200 + 50 : 0; ++pos; break;
			case 'T': w->goal_value = a * 10 + b; pos += 2; break;
			case 'N': w->next_level = a * 10 + b; pos += 2; break;
			case '*': {
				const char *stop = memchr(pos + 1, '*', end - pos - 1);
				if (!stop) break;
				SDL_strlcpy(w->name, pos + 1, SDL_min(sizeof(w->name), (size_t)(stop - pos)));
				pos = stop;
			} break;
		}
	}
	return end;
}

// reset everything which does not belong to a saved game
static void reset_game(void) {
	auto g = &state.game;
	g->select = (select_t){ .side = 2 };
	g->group = g->dragging = false;
	g->mode = MODE_SELECT; g->slot = 0; g->slot_timer = 0; g->step = 0; g->round = 3; g->result = 0; g->message_timer = 0;
	g->mark.timer = 0; g->answer = 0;
	state.net.order = (order_t){ .kind = ORDER_NONE };
	for (int i = 0; i < GROUP_COUNT; ++i) g->groups[i].select.side = 2;
	for (int i = 0; i < 2; ++i) state.players[i].order.kind = ORDER_NONE;
	load_text(TEXT_BRIEFING, state.campaign.level, state.scene.lines, state.world.aims);
}

// return the last position of the camera
static inline int cam_max_x(void) { return MAP_MAX + 1 - view_w(); }
static inline int cam_max_y(void) { return MAP_MAX + 1 - view_h(); }

// return the additional tiles left and above of the original view (levels and save games use the original resolution)
static inline int margin_x(void) { return (view_w() - VIEW_W) / 2; }
static inline int margin_y(void) { return (view_h() - VIEW_H) / 2; }

// set the camera to a position in pixels
static void set_camera(const float x, const float y) {
	auto g = &state.game;
	const float px = SDL_clamp(x, (float)TILE_W, (float)cam_max_x() * TILE_W), py = SDL_clamp(y, (float)TILE_H, (float)cam_max_y() * TILE_H);
	g->cam_x = (int)px / TILE_W; g->off_x = px - g->cam_x * TILE_W;
	g->cam_y = (int)py / TILE_H; g->off_y = py - g->cam_y * TILE_H;
}

// change the resolution and keep the center of the visible map
static void set_scale(const int scale) {
	auto v = &state.video;
	auto g = &state.game;
	if (v->scale == scale) return;
	if (v->renderer) {
		SDL_Texture *texture = SDL_CreateTexture(v->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, VIDEO_WIDTH * scale, VIDEO_HEIGHT * scale);
		if (!texture) fail("SDL_CreateTexture() error: %s", SDL_GetError());
		if (v->texture) SDL_DestroyTexture(v->texture);
		v->texture = texture;
		if (!SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_PIXELART)) fail("SDL_SetTextureScaleMode() error: %s", SDL_GetError());
	}
	const float x = g->cam_x * TILE_W + g->off_x + view_w() * TILE_W * 0.5f, y = g->cam_y * TILE_H + g->off_y + view_h() * TILE_H * 0.5f;
	v->scale = scale;
	set_camera(x - view_w() * TILE_W * 0.5f, y - view_h() * TILE_H * 0.5f);
}

// return the tile at a position on the screen
static void screen_tile(const int px, const int py, int *x, int *y) {
	*x = (clampi(px - VIEW_X, 0, VIEW_W * TILE_W - 1) * state.video.scale + (int)state.game.off_x) / TILE_W + state.game.cam_x;
	*y = (clampi(py - VIEW_Y, 0, VIEW_H * TILE_H - 1) * state.video.scale + (int)state.game.off_y) / TILE_H + state.game.cam_y;
}

// set the color of the enemy
static void set_enemy(void) {
	static const uint8_t colors[] = { 0xd4, 0xd4, 0x0f, 0xbb, 0xd4, 0xb5 };
	const int level = state.campaign.level;
	state.campaign.enemy_color = within(level, 1, LEVEL_COUNT) ? colors[mini(state.campaign.owner[level - 1], 5)] : 1;
}

// load a map with all units and houses
static void load_map(const char *pos, const char *end) {
	auto w = &state.world;
	const int level = state.campaign.level;
	memset(w, 0, sizeof(*w));
	memset(&state.ai, 0, sizeof(state.ai));
	memset(state.players, 0, sizeof(state.players));
	for (int i = 0; i < 2; ++i) { state.players[i].side = i + 1; state.players[i].milk = 2000; }
	w->things = 1;
	state.game.cam_x = state.game.cam_y = 10;
	if (state.net.duel) memset(w->seen, SEEN_YES, sizeof(w->seen)); // both sides have their own fog
	pos = level_header(pos, end);
	if (state.net.duel) { w->ai = 3; w->goal = 0; w->wanderer = false; }
	state.players[0].maxmilk = w->maxmilk;
	state.players[1].maxmilk = state.net.duel ? w->maxmilk : 1800;
	for (int i = 0; i < 2; ++i) state.players[i].milk = mini(state.players[i].milk, state.players[i].maxmilk);
	int movers[2] = { 1, 1 }, houses[2] = { 1, 1 };
	for (int y = 0; y < MAP_SIZE; ++y) {
		pos = pos < end ? memchr(pos, '!', end - pos) : nullptr;
		if (!pos || (end - pos <= MAP_SIZE)) fail("Level %d in LEVEL.DAT is damaged.", level);
		++pos;
		for (int x = 0; x < MAP_SIZE; ++x) {
			const uint8_t ch = *pos++;
			const bool border = (x == 0) || (x == MAP_SIZE - 1) || (y == 0) || (y == MAP_SIZE - 1);
			int terrain = TERRAIN_GRASS, place = border ? PLACE_BLOCKED : PLACE_FREE;
			const bool known = level_terrain(ch, &terrain, &place);
			if ((ch == '*') && (w->goal == 1)) { place = PLACE_BLOCKED; w->guest_x = x; w->guest_y = y; }
			w->terrain[x][y] = terrain; w->place[x][y] = place;
			switch (ch) {
				case 'u': w->heal_x = x; w->heal_y = y; continue;
				case '/': w->potion_x = x; w->potion_y = y; continue;
				case '^': w->goal_x = x; w->goal_y = y; continue;
				case '?': state.ai.rally_x = x; state.ai.rally_y = y; continue;
				case '-': state.ai.pasture_x = x; state.ai.pasture_y = y; continue;
				case '=': state.game.cam_x = x; state.game.cam_y = y; continue;
				case '+': for (int i = 0; i < 4; ++i) if (on_map(x + (i & 1), y + (i >> 1))) w->seen[x + (i & 1)][y + (i >> 1)] = SEEN_YES; continue;
				case '*':
					if (w->goal == 4) { w->guest_x = x; w->guest_y = y; mover_create(&state.players[1].movers[1], PLACE_ENEMY + 201, 2, clampi(w->goal_value, 0, MOVER_TYPES - 1), x, y, 5); }
					continue;
			}
			if (known || !ch) continue;

			// units and houses of both sides
			static const char *units[2] = { "xyz90:;<>,", "TUWXYZ#\"%&" }, *buildings[2] = { "HIJKLM", "NOPQRS" };
			for (int side = 0; side < 2; ++side) {
				const char *u = strchr(units[side], ch), *h = strchr(buildings[side], ch);
				if (u && (movers[side] < MOVER_COUNT - 1)) {
					const int nr = ++movers[side];
					mover_create(&state.players[side].movers[nr], ((side + 1) << 8) + 200 + nr, side + 1, u - units[side], x, y, 5);
				}
				if (h && (houses[side] < HOUSE_COUNT - 1)) {
					const int nr = houses[side]++;
					house_create(&state.players[side].houses[nr], x - 2, y - 2, h - buildings[side] + 1, true, side + 1, nr);
				}
			}
		}
	}
	for (int x = 1; x <= MAP_MAX; ++x) for (int y = 1; y <= MAP_MAX; ++y) {
		int16_t *t = &w->terrain[x][y];
		if (within(*t, 0x1f, 0x2d)) smooth_way(x, y, TERRAIN_ROAD);
		if (is_fence(*t)) smooth_way(x, y, TERRAIN_FENCE);
		smooth_water(x, y);
		if (*t == TERRAIN_EARTH) *t += (x & 1) + (y & 1);
	}
	set_camera((state.game.cam_x - margin_x()) * TILE_W, (state.game.cam_y - margin_y()) * TILE_H);
	start_fog(state.net.duel ? state.net.fog : state.game.fog);
	reset_game();
}

// load a level of the campaign
static void load_level(void) {
	const int level = state.campaign.level;
	set_enemy();
	if (level == LEVEL_FIRST) { // these regions are available from the beginning
		static const uint8_t first[] = { 11, 14, 16, 19 };
		for (int i = 0; i < 4; ++i) state.campaign.open[first[i] - 1] = 1;
	}
	const char *end = nullptr, *pos = find_section(state.assets.map, state.assets.map_size, level, &end);
	if (!pos) fail("Level %d is missing in LEVEL.DAT.", level);
	load_map(pos, end);
}


//==[[ Save Game Routines ]]============================================================================================

// position inside a save game
typedef struct stream_t { uint8_t *data; size_t pos; bool write; } stream_t;

// read or write values
static void sync8(stream_t *s, uint8_t *value) {
	if (s->pos >= SAVE_SIZE) return;
	if (s->write) s->data[s->pos] = *value; else *value = s->data[s->pos];
	s->pos++;
}
static void sync16(stream_t *s, int *value) {
	if (s->pos + 2 > SAVE_SIZE) return;
	if (s->write) { s->data[s->pos] = *value & 255; s->data[s->pos + 1] = (*value >> 8) & 255; }
	else *value = (int16_t)get16(s->data + s->pos);
	s->pos += 2;
}
static void sync_byte(stream_t *s, int *value) {
	uint8_t v = *value;
	sync8(s, &v); *value = v;
}

// read or write a mover
static void sync_mover(stream_t *s, mover_t *m) {
	if (!s->write) *m = (mover_t){};
	int *fields[] = {
		&m->id, &m->x, &m->y, &m->type, &m->cmd, &m->next, &m->tx, &m->ty, &m->gx, &m->gy, &m->hx, &m->hy, &m->delay, &m->maxdelay,
		&m->hp, &m->maxhp, &m->target, &m->exist, &m->moving, &m->damage, &m->wait, &m->magic, &m->sight, &m->range, &m->armour,
		&m->hurt, &m->id, &m->side, &m->keep,
	};
	for (size_t i = 0; i < SDL_arraysize(fields); ++i) sync16(s, fields[i]);
	if (s->write) return;
	if (!within(m->type, 0, MOVER_TYPES - 1) || (m->exist && (!in_map(m->x, m->y) || !on_map(m->tx, m->ty) || !within(m->side, 1, 2)))) fail("The save game is damaged.");
}

// read or write the complete game (the format is compatible with the original)
static void sync_game(stream_t *s, char name[SAVE_NAME + 1]) {
	auto w = &state.world; auto ai = &state.ai; auto g = &state.game;
	int unused = 0, enemy = 0x84;
	for (int i = 0; i < SAVE_NAME; ++i) sync8(s, (uint8_t *)&name[i]);

	// level settings
	int wanderer = w->wanderer, potion = w->potion, zero = 0;
	sync_byte(s, &w->ai); sync_byte(s, &wanderer); sync_byte(s, &w->goal); sync_byte(s, &w->goal_value);
	sync16(s, &w->goal_x); sync16(s, &w->goal_y); sync16(s, &w->guest_x); sync16(s, &w->guest_y);
	sync16(s, &w->potion_x); sync16(s, &w->potion_y); sync16(s, &potion); sync16(s, &w->guest_clock); sync16(s, &w->maxmilk);
	for (int i = 0; i < 20; ++i) sync8(s, (uint8_t *)&w->name[i]);
	w->name[19] = 0;
	sync_byte(s, &enemy); sync_byte(s, &zero); sync_byte(s, &zero); sync_byte(s, &zero); sync_byte(s, &w->next_level); sync_byte(s, &zero);
	w->wanderer = wanderer; w->potion = potion;

	// campaign
	sync16(s, &state.campaign.enemy_color); sync16(s, &state.campaign.level); sync16(s, &state.campaign.difficulty);
	for (int i = 0; i < LEVEL_COUNT; ++i) sync8(s, &state.campaign.owner[i]);
	for (int i = 0; i < LEVEL_COUNT; ++i) sync8(s, &state.campaign.open[i]);
	state.campaign.enemy_color &= 255;

	// map
	for (int layer = 0; layer < 2; ++layer) for (int x = 0; x < MAP_SIZE; ++x) for (int y = 0; y < MAP_SIZE; ++y) {
		int16_t *tile = layer ? &w->terrain[x][y] : &w->place[x][y];
		int value = *tile;
		sync16(s, &value); *tile = value;
	}
	for (int i = 0; i < MAP_SIZE * MAP_SIZE; ++i) { // the original stores every byte twice
		uint8_t next = i + 1 < MAP_SIZE * MAP_SIZE ? w->seen[(i + 1) / MAP_SIZE][(i + 1) % MAP_SIZE] : 0;
		sync8(s, &w->seen[i / MAP_SIZE][i % MAP_SIZE]); sync8(s, &next);
	}
	int cam_x = g->cam_x + margin_x(), cam_y = g->cam_y + margin_y();
	sync16(s, &cam_x); sync16(s, &cam_y); sync16(s, &w->things);
	g->cam_x = cam_x - margin_x(); g->cam_y = cam_y - margin_y();

	// computer player
	sync_byte(s, &ai->house); sync_byte(s, &zero); sync16(s, &ai->stage); sync16(s, &ai->rally_x); sync16(s, &ai->rally_y); sync16(s, &ai->index);
	for (int i = 0; i < 3; ++i) sync16(s, &unused);
	sync16(s, &ai->pasture_x); sync16(s, &ai->pasture_y); sync16(s, &unused); sync16(s, &ai->income); sync16(s, &ai->timer);
	sync16(s, &unused); sync16(s, &unused);

	// both sides
	for (int side = 0; side < 2; ++side) {
		player_t *p = &state.players[side];
		sync16(s, &p->milk); sync16(s, &p->maxmilk); sync16(s, &p->side); sync16(s, &p->toggle);
		for (int i = 1; i < MOVER_COUNT; ++i) sync_mover(s, &p->movers[i]);
		for (int i = 0; i < HOUSE_COUNT; ++i) {
			house_t *h = &p->houses[i];
			int *fields[] = { &h->state, &h->side, &h->id, &h->x, &h->y, &h->type, &h->hp, &h->maxhp, &h->count, &h->capacity, &h->anim };
			for (size_t k = 0; k < SDL_arraysize(fields); ++k) sync16(s, fields[k]);
			if (!s->write && h->state && (!in_map(h->x, h->y) || !in_map(h->x + 2, h->y + 2) || !within(h->type, 1, 6))) fail("The save game is damaged.");
			for (int k = 0; k < HOUSE_MOVERS; ++k) sync_mover(s, &h->movers[k]);
		}
	}
}

// return the file name for a save game inside the directory of the user
static const char *save_path(const int slot) {
	static char path[2048];
	return pref_file(path, sizeof(path), strf("SAVE.%03d", slot + 1)) ? path : "";
}

// read the names of all save games
static void load_names(void) {
	for (int i = 0; i < SAVE_COUNT; ++i) {
		size_t size = 0;
		char *data = SDL_LoadFile(save_path(i), &size);
		memset(state.scene.names[i], 0, sizeof(state.scene.names[i]));
		if (data && (size >= SAVE_SIZE)) memcpy(state.scene.names[i], data, SAVE_NAME);
		SDL_free(data);
	}
}

// save the current game
static void save_game(const int slot) {
	static uint8_t buffer[SAVE_SIZE];
	stream_t s = { .data = buffer, .write = true };
	sync_game(&s, state.scene.names[slot]);
	if (!SDL_SaveFile(save_path(slot), buffer, SAVE_SIZE)) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, WINDOW_TITLE, SDL_GetError(), state.video.window);
}

// load a saved game
static bool load_game(const int slot) {
	size_t size = 0;
	uint8_t *data = SDL_LoadFile(save_path(slot), &size);
	if (!data || (size < SAVE_SIZE)) { SDL_free(data); return false; }
	static uint8_t buffer[SAVE_SIZE];
	memcpy(buffer, data, SAVE_SIZE);
	SDL_free(data);
	memset(&state.world, 0, sizeof(state.world));
	memset(&state.ai, 0, sizeof(state.ai));
	memset(state.players, 0, sizeof(state.players));
	stream_t s = { .data = buffer };
	char name[SAVE_NAME + 1] = {};
	sync_game(&s, name);
	for (int x = 1; x <= MAP_MAX; ++x) for (int y = 1; y <= MAP_MAX; ++y) { // not part of the save game
		if (state.world.terrain[x][y] == TERRAIN_HEAL) { state.world.heal_x = x; state.world.heal_y = y; }
	}
	set_camera(state.game.cam_x * TILE_W, state.game.cam_y * TILE_H);
	start_fog(state.game.fog);
	reset_game();
	return true;
}


//==[[ Selection Routines ]]============================================================================================

// return the selected mover of the player or the enemy
static mover_t *selected_mover(void) {
	const select_t *s = &state.game.select;
	return (s->side < 2) && s->mover ? get_mover(&state.players[s->side], s->nr, s->index) : nullptr;
}

// return the selected house
static house_t *selected_house(void) {
	const select_t *s = &state.game.select;
	return (s->side < 2) && !s->mover ? &state.players[s->side].houses[s->nr] : nullptr;
}

// check if the player can give commands to a mover
static bool can_command(void) {
	return (state.game.select.side == state.game.side) && state.game.select.mover;
}

// return the slot which belongs to the command of the selected mover
static int command_slot(const mover_t *m) {
	if (!is_mine(m->side)) return 0;
	if ((m->type == AXEMAN) && (m->cmd == CMD_BUILD)) return 2;
	if (is_caster(m->type) && (m->cmd == CMD_STORM)) return 2;
	return (m->type != COW) && (m->cmd == CMD_GUARD) ? 1 : 0;
}

// unselect everything
static void unselect_mover(mover_t *m) {
	m->selected = false;
}
static void unselect(void) {
	for (int i = 0; i < 2; ++i) each_mover(&state.players[i], unselect_mover);
	state.game.select = (select_t){ .side = 2 };
	state.game.group = false;
}

// select a single place on the map
static void select_place(int x, int y) {
	if (!on_map(x, y)) return;
	if (!is_owned(get_tile(x, y).place)) { // look around for a moving unit
		if (get_tile(x, y).place > PLACE_THING) return;
		int fx = x, fy = y;
		for (int i = x - 1; i <= x + 1; ++i) for (int j = y - 1; j <= y + 1; ++j) {
			if (on_map(i, j) && is_owned(get_tile(i, j).place)) { fx = i; fy = j; }
		}
		x = fx; y = fy;
	}
	const int place = state.world.place[x][y];
	if (!is_owned(place) || !in_view(x, y)) return;
	const int side = (place >> 8) - 1;
	unselect();
	state.game.mode = MODE_SELECT;
	select_t found;
	if (place_mover(place, &found)) {
		state.game.select = found;
		mover_t *m = selected_mover();
		m->selected = true;
		if (side == state.game.side) {
			static const char *texts[MOVER_TYPES] = { "Muuu ?", "Ja ?", "Was ?", "Ja ?", "Ja ?", "Ja ?", "Was ?", "Zu Diensten !", "Grrh?", "Ssss?" };
			static const uint8_t sounds[MOVER_TYPES] = { 8, 28, 29, 30, 31, 28, 29, 32, 0, 33 };
			message(texts[m->type]); cue_here(sounds[m->type]);
		} else if (within(m->type, AXEMAN, COMMANDER)) cue_here(m->type == PRIESTESS ? 34 : 35 + (x & 3));
		state.game.slot = command_slot(m);
	} else {
		state.game.select = (select_t){ .side = side, .nr = (place & 255) / 10 };
		state.game.slot = 0;
		cue_here(19);
	}
}

// select all movers inside a rectangle
static void select_box(void) {
	const int *d = state.game.drag;
	int x1, y1, x2, y2;
	screen_tile(mini(d[0], d[2]), mini(d[1], d[3]), &x1, &y1);
	screen_tile(maxi(d[0], d[2]), maxi(d[1], d[3]), &x2, &y2);
	if ((x1 == x2) && (y1 == y2)) return;
	int count = 0;
	for (int x = maxi(x1, 1); x <= mini(x2, MAP_MAX); ++x) for (int y = maxi(y1, 1); y <= mini(y2, MAP_MAX); ++y) {
		const int place = state.world.place[x][y];
		select_t found;
		if (!is_own(place) || !place_mover(place, &found)) continue;
		if (!count++) unselect();
		state.game.select = found;
		selected_mover()->selected = true;
	}
	if (!count) return;
	const mover_t *m = selected_mover();
	state.game.group = count > 1;
	state.game.slot = command_slot(m);
	if (state.game.group && within(m->type, AXEMAN, COMMANDER)) cue_here(27);
}

// store the selection as group
static void store_group(const int number) {
	if (!can_command()) return;
	auto group = &state.game.groups[number];
	group->select = state.game.select; group->count = 0;
	player_t *p = own_player();
	for (int slot = 0; slot < MOVER_SLOTS; ++slot) {
		if (!slot_mover(p, slot)->selected || (group->count >= GROUP_COUNT)) continue;
		group->members[group->count][0] = slot_nr(slot); group->members[group->count++][1] = slot_index(slot);
	}
}

// select a stored group
static void recall_group(const int number) {
	auto group = &state.game.groups[number];
	if (group->select.side == 2) return;
	int count = 0;
	unselect();
	state.game.mode = MODE_SELECT;
	for (int i = 0; i < group->count; ++i) {
		mover_t *m = get_mover(own_player(), group->members[i][0], group->members[i][1]);
		if (m->exist != 1) continue;
		m->selected = true; ++count;
		state.game.select = (select_t){ .side = state.game.side, .mover = true, .nr = group->members[i][0], .index = group->members[i][1] };
	}
	state.game.group = count > 1;
	if (count) state.game.slot = command_slot(selected_mover());
}


//==[[ Control Routines ]]==============================================================================================

// check if the mouse is inside an area
static bool mouse_in(const int x1, const int y1, const int x2, const int y2) {
	return within(state.input.x, x1, x2) && within(state.input.y, y1, y2);
}

// check if the mouse is on the minimap
static bool mouse_on_minimap(void) {
	return state.game.minimap && mouse_in(11, 8, 76, 74);
}

// return the tile under the mouse
static void mouse_tile(int *x, int *y) {
	screen_tile(state.input.x, state.input.y, x, y);
}

// store the next order, in a duel it has to be sent to the other computer first
static void set_order(const order_t order) {
	if (state.net.duel) state.net.order = order; else own_player()->order = order;
}

// give an order to the selected mover or group
static void give_order(const int cmd, const int x, const int y) {
	order_t order = {
		.kind = state.game.group ? ORDER_GROUP : ORDER_MOVER, .cmd = cmd, .nr = state.game.select.nr, .index = state.game.select.index,
		.x = x, .y = y, .target = get_tile(x, y).place,
	};
	for (int slot = 0; slot < MOVER_SLOTS; ++slot) {
		if (slot_mover(own_player(), slot)->selected) order.members[slot >> 3] |= 1 << (slot & 7);
	}
	set_order(order);
}

// mark the destination on the map
static void mark_place(const int x, const int y, const int timer) {
	state.game.mark.x = x; state.game.mark.y = y; state.game.mark.timer = timer;
}

// show the text for a command, animals have their own language
static void answer(const mover_t *m, const char *str, const char *cow) {
	message(m->type == BEAR ? "GROARRR !" : m->type == SNAKE ? "Ssssss..." : m->type == COW ? cow : str);
}

// the selected movers have to stop
static void command_stop(void) {
	const mover_t *m = selected_mover();
	if (!m || !is_mine(m->side) || (m->type == COW)) return;
	give_order(CMD_GUARD, m->x, m->y);
	answer(m, state.game.group ? "Stehen!" : "Stehe !", "");
	cue_here(state.game.group ? (m->type < BEAR ? 26 : 0) : m->type == PRIESTESS ? 53 : 0);
	state.game.slot = 1;
}

// select the destination for a spell
static void command_storm(void) {
	const mover_t *m = selected_mover();
	if (!m || !is_mine(m->side) || !is_caster(m->type) || (m->magic < 80)) return;
	state.game.slot = 2; state.game.mode = MODE_STORM;
}

// use the shield or vision
static void command_shield(void) {
	const mover_t *m = selected_mover();
	if (!m || !is_mine(m->side) || !is_caster(m->type)) return;
	give_order(CMD_SHIELD, m->x, m->y);
	state.game.slot = 3; state.game.slot_timer = 10;
}

// use a slot of a house
static void command_house(const int button) {
	const house_t *h = selected_house();
	const int slot = 6 - button;
	if (own_player()->milk < slot_cost(slot)) return;
	state.game.slot = button; state.game.slot_timer = 0;
	state.game.mode = house_action(h, slot);
	cue_here(19);
	if (state.game.mode) return;
	set_order((order_t){ .kind = ORDER_HOUSE, .cmd = slot, .nr = state.game.select.nr });
	state.game.mode = MODE_SELECT; state.game.slot_timer = 10;
}

// move to a place
static void click_move(int x, int y) {
	const mover_t *m = selected_mover();
	while (get_tile(x, y).place && (x != m->x) && (y != m->y)) { x += signi(m->x - x); y += signi(m->y - y); } // find a free place on the way
	give_order(CMD_MOVE, x, y);
	answer(m, state.game.group ? "Wir gehen !" : "Ich gehe !", "MUUUU !");
	static const uint8_t sounds[MOVER_TYPES] = { 0, 39, 40, 41, 42, 39, 40, 43, 0, 44 };
	cue_here(state.game.group ? (within(m->type, AXEMAN, COMMANDER) ? 45 : 0) : sounds[m->type]);
	mark_place(x, y, 5);
}

// attack somebody
static void click_attack(const int x, const int y) {
	const mover_t *m = selected_mover();
	if ((m->type == COW) || !visible(x, y) || (get_tile(x, y).place < PLACE_PLAYER)) return;
	give_order(CMD_ATTACK, x, y);
	answer(m, "in den Kampf!", "MUUUU !");
	static const uint8_t sounds[MOVER_TYPES] = { 0, 46, 47, 48, 49, 46, 47, 50, 0, 51 };
	const bool thing = (m->type == AXEMAN) && (get_tile(x, y).place > PLACE_THING);
	cue_here(state.game.group ? (m->type < BEAR ? 52 : 0) : thing ? 39 : sounds[m->type]);
	mark_place(x, y, 11);
}

// find out what to do with the tile under the mouse
static int guess_mode(int *px, int *py) {
	const mover_t *m = selected_mover();
	int x = *px, y = *py, mode = MODE_SELECT;
	const int first = get_tile(x, y).place;
	if (is_enemy(first) || (first >= PLACE_THING)) mode = MODE_ATTACK;
	if (!first) for (int i = x - 1; i <= x + 1; ++i) for (int j = y - 1; j <= y + 1; ++j) { // enemy next to the tile
		if (on_map(i, j) && is_enemy(get_tile(i, j).place)) { *px = i; *py = j; mode = MODE_ATTACK; }
	}
	x = *px; y = *py;
	const tile_t tile = get_tile(x, y);
	const int place = tile.place, terrain = tile.terrain;
	if ((place >= PLACE_THING) && (m->type != PRIEST) && ((m->type != AXEMAN) || (is_tree(terrain) && (terrain != TERRAIN_DEAD_TREE)))) mode = MODE_SELECT; // axemen can only fell dead and burnt trees
	if (!place || !visible(x, y)) mode = MODE_MOVE;
	if ((m->type == AXEMAN) && visible(x, y)) {
		const bool damaged = is_own(place) && is_house(terrain);
		if ((terrain == TERRAIN_FENCE_BASE) || (place == PLACE_BRIDGE) || damaged) mode = MODE_WORK;
	}
	if (place && mouse_on_minimap()) mode = MODE_MOVE;
	return mode;
}

// handle a click on the play field
static void click_field(const bool right) {
	int x, y, mode = state.game.mode;
	mouse_tile(&x, &y);
	if (mouse_on_minimap()) {
		if (!can_command()) return;
		x = clampi(state.input.x - 11, 1, MAP_MAX); y = clampi(state.input.y - 8, 1, MAP_MAX);
	}
	if (can_command() && right) mode = guess_mode(&x, &y);
	if (right) switch (mode) {
		case MODE_MOVE: click_move(x, y); break;
		case MODE_ATTACK: click_attack(x, y); break;
		case MODE_WORK:
			give_order(CMD_BUILD, x, y);
			message("zur Arbeit!"); cue_here(39); mark_place(x, y, 11);
			break;
	} else switch (mode) {
		case MODE_SELECT: select_place(x, y); return;
		case MODE_STORM:
			give_order(CMD_STORM, x, y);
			message("Alartuan !"); cue_here(selected_mover()->type + 45); mark_place(x, y, 11);
			break;
		default: // build something
			if (!within(mode, MODE_ROAD, MODE_KNIGHT) || !can_build(state.game.side + 1, mode, x, y, true)) return;
			set_order((order_t){ .kind = ORDER_BUILD, .cmd = mode, .x = x, .y = y });
			if (mode < MODE_BARN) return; // keep on building roads and fences
			state.game.slot = 0;
			break;
	}
	state.game.mode = MODE_SELECT;
}


//==[[ Drawing Routines ]]==============================================================================================

// return the screen position of a tile
static int tile_x(const int x) { return VIEW_X * state.video.scale + (x - state.game.cam_x) * TILE_W - (int)state.game.off_x; }
static int tile_y(const int y) { return VIEW_Y * state.video.scale + (y - state.game.cam_y) * TILE_H - (int)state.game.off_y; }

// draw the terrain of a single tile
static void draw_tile(const int x, const int y) {
	static const uint8_t grass[16] = { 2, 3, 4, 6, 7, 5, 8, 4, 3, 4, 8, 4, 2, 3, 3, 5 };
	static const uint8_t flash[4] = { 211, 189, 187, 189 };
	const tile_t tile = get_tile(x, y);
	const int px = tile_x(x), py = tile_y(y), t = tile.terrain, place = tile.place, seen = tile.seen, fire = state.world.fire, water = state.world.water;
	const bool solid = within(t, 9, 0x15) || within(t, 0x1f, 0x2d) || within(t, 0x36, 0x43) || within(t, TERRAIN_FENCE, TERRAIN_FENCE_BASE);
	if (t < 9) {
		draw(px, py, tile_sprite(grass[(x + 5 * y) & 15]), DRAW_SOLID);
		if (t < 6) draw(px, py, tile_sprite(1), DRAW_MASK);
		if (t < 3) draw(px, py, tile_sprite(0), DRAW_MASK);
	} else if (solid) draw(px, py, tile_sprite(t), DRAW_SOLID);
	else if (is_bridge(t)) { draw(px, py, tile_sprite(82 + 13 * water), DRAW_SOLID); draw(px, py, tile_sprite(t), DRAW_MASK); }
	else if ((t == 0x44) || (t == 0x45)) {
		draw(px, py, tile_sprite(68), DRAW_SOLID);
		draw(px, py, fire_sprite((t == 0x44 ? 8 : 4) + ((fire + x + y) & 3)), DRAW_MASK);
	} else if (is_water(t)) draw(px, py, tile_sprite(t + 13 * water), DRAW_SOLID);
	else if (within(t, TERRAIN_BASE, 0x109) && (t != TERRAIN_HEAL)) draw_side(px, py, tile_sprite(t), DRAW_SOLID, within(place, PLACE_ENEMY, PLACE_THING - 1) ? 2 : 1);
	else draw(px, py, tile_sprite(2), DRAW_SOLID);
	if (place == PLACE_BRIDGE) draw(px, py, tile_sprite(156), DRAW_MASK);
	if (t == TERRAIN_GOAL) draw_color(px, py, tile_sprite(69), DRAW_MASK, COL_PLAYER, flash[fire & 3]);
	if (t == TERRAIN_POTION) draw_color(px, py, heal_sprite(water), DRAW_MASK, COL_PLAYER, COL_ENEMY);
	if (seen == SEEN_ASH) draw(px, py, fire_sprite(12), DRAW_MASK);
	if (seen == SEEN_ASH - 1) draw(px, py, fire_sprite(13), DRAW_MASK);
	if ((t == 0x46) || (t == 0x48)) draw(px, py, fallen_sprite(t == 0x48, 1), DRAW_MASK);
	const int right = x + 1 < MAP_SIZE ? get_tile(x + 1, y).terrain : 0;
	if ((right == 0x46) || (right == 0x48)) draw(px, py, fallen_sprite(right == 0x48, 0), DRAW_MASK);
}

// draw the complete ground
static void draw_ground(void) {
	const int cx = state.game.cam_x, cy = state.game.cam_y;
	bar(0, 0, VIDEO_WIDTH * state.video.scale, VIDEO_HEIGHT * state.video.scale, 0);
	for (int y = cy; y <= cy + view_h(); ++y) for (int x = cx; x <= cx + view_w(); ++x) if (visible(x, y)) draw_tile(x, y);
	for (int y = maxi(cy - 1, 1); y <= mini(cy + view_h() + 1, MAP_MAX); ++y) for (int x = maxi(cx - 1, 1); x <= mini(cx + view_w() + 1, MAP_MAX); ++x) {
		const int t = get_tile(x, y).terrain;
		if (visible(x, y) && within(t, 0x16, 0x18)) draw(tile_x(x) - 3, tile_y(y) - 2, tile_sprite(t), DRAW_MASK);
	}
}

// draw the border of the unknown area
static void draw_fog(void) {
	const int cx = state.game.cam_x, cy = state.game.cam_y;
	for (int y = maxi(cy - 1, 1); y <= mini(cy + view_h() + 1, MAP_MAX); ++y) for (int x = maxi(cx - 1, 1); x <= mini(cx + view_w() + 1, MAP_MAX); ++x) {
		if (!visible(x, y)) draw(tile_x(x) - 9, tile_y(y) - 7, (sprite_t){ 5, 192, 168, 32, 29 }, DRAW_MASK);
	}
}

// darken all tiles inside the fog of war, the border between the tiles is smooth
static void draw_shade(void) {
	if (!state.world.fog) return;
	const int scale = state.video.scale, stride = VIDEO_WIDTH * scale;
	for (int v = 0; v < VIEW_H * TILE_H * scale; ++v) {
		const int my = state.game.cam_y * TILE_H + (int)state.game.off_y + v - TILE_H / 2, y = my / TILE_H, fy = my % TILE_H;
		uint8_t *dst = state.video.screen + (VIEW_Y * scale + v) * stride + VIEW_X * scale;
		int last = -1, left = 0, right = 0;
		for (int u = 0; u < VIEW_W * TILE_W * scale; ++u) {
			const int mx = state.game.cam_x * TILE_W + (int)state.game.off_x + u - TILE_W / 2, x = mx / TILE_W, fx = mx % TILE_W;
			if (x != last) { // the centers of four tiles are around the pixel
				left = !in_view(x, y) * (TILE_H - fy) + !in_view(x, y + 1) * fy;
				right = !in_view(x + 1, y) * (TILE_H - fy) + !in_view(x + 1, y + 1) * fy;
				last = x;
			}
			const int level = ((left * (TILE_W - fx) + right * fx) * VIDEO_SHADES + TILE_W * TILE_H / 2) / (TILE_W * TILE_H);
			dst[u] = state.video.shades[level][(mx + my) & 1][dst[u]]; // the pattern moves together with the map
		}
	}
}

// draw the mark at the destination of an order
static void draw_mark(void) {
	static const uint8_t colors[] = { 0, 0x76, 0x76, 0xb5, 0xff, 0xff, 0, 0x26, 0x26, 0x84, 0xbd, 0xbd };
	static const int8_t rects[4][4] = { {1, 4, 6, 9}, {-1, 2, 8, 11}, {-4, 0, 11, 13}, {-7, -2, 14, 15} };
	const int timer = state.game.mark.timer, step = timer > 6 ? timer - 6 : timer;
	if (!within(timer, 1, 11) || !within(step, 1, 4)) return;
	const int px = tile_x(state.game.mark.x), py = tile_y(state.game.mark.y);
	const int8_t *r = rects[step - 1];
	rect(px + r[0], py + r[1], px + r[2], py + r[3], colors[timer]);
}

// check if a mover is visible and return its position on the screen
static bool mover_position(const mover_t *m, int *x, int *y) {
	if (!m->exist || !within(m->x, state.game.cam_x - 1, state.game.cam_x + view_w() + 1) || !within(m->y, state.game.cam_y - 1, state.game.cam_y + view_h() + 1)) return false;
	*x = tile_x(m->x) + m->ox; *y = tile_y(m->y) + m->oy;
	return in_view(m->x, m->y);
}

// draw the sprite of a mover
static void draw_figure(const int x, const int y, const mover_t *m, const int phase) {
	const bool flip = m->dx < 0;
	draw_side(x, y, mover_sprite(phase, m->type, m->dx != 0, m->dy), DRAW_MASK | (flip ? DRAW_FLIP : 0), m->side);
}

// draw the bracket around a selected mover
static void draw_bracket(const mover_t *m, int x, int y, const uint8_t color) {
	if (m->acting && (m->phase > 2) && mover_wide(m->type)) { // the big sprites are moved
		if (m->dy > 0) y += 7;
		if (m->dx > 0) x += 8;
	}
	draw_color(x, y, cursor_sprite(5), DRAW_MASK, COL_PLAYER, color);
}

// draw a dead mover
static void draw_dead(mover_t *m) {
	int x, y;
	if ((m->exist != 2) || !mover_position(m, &x, &y)) return;
	if (m->delay >= 70) {
		const sprite_t s = mover_sprite(m->delay >= 130 ? 3 : 4, m->type, 0, 0);
		draw_side(x, y, s, DRAW_MASK, m->side);
	} else draw(x, y, (sprite_t){ 3, 219, 50 + (within(m->type, AXEMAN, COMMANDER) ? 0 : 14), 16, 14 }, DRAW_MASK);
}

// draw a living mover
static void draw_mover(mover_t *m) {
	int x, y;
	if ((m->exist != 1) || !mover_position(m, &x, &y)) return;
	if (m->selected) draw_bracket(m, x, y, is_mine(m->side) ? COL_YELLOW : COL_ENEMY);
	draw_figure(x, y, m, m->phase);
	if (m->shield) draw(x, y, shield_sprite(m->shield), DRAW_MASK);
	if ((state.world.terrain[m->x][m->y] == TERRAIN_HEAL) && (m->hp < m->maxhp)) draw_color(x, y, heal_sprite(m->delay), DRAW_MASK, COL_PLAYER, 0xd7);
	if (m->hurt > 2) draw(x, y, (sprite_t){ 3, 219, 8, 16, 13 }, DRAW_MASK);
	else if (m->hurt > 0) draw(x, y, (sprite_t){ 3, 203, 8, 16, 13 }, DRAW_MASK);
}

// draw the missile of a mover
static void draw_shot(mover_t *m) {
	const shot_t *s = &m->shot;
	if ((s->phase != 1) || !s->frame) return;
	const int x = tile_x(0) + s->x, y = tile_y(0) + s->y, tx = (s->x + TILE_W / 2) / TILE_W, ty = (s->y + TILE_H / 2) / TILE_H;
	if (state.world.fog && (!on_map(tx, ty) || !in_view(tx, ty))) return;
	draw(x, y, shot_sprite(s->type, s->frame > 3, (s->frame - 1) % 3 - 1), DRAW_MASK | (s->dx > 0 ? DRAW_FLIP : 0));
}

// draw trees and fire
static void draw_trees(void) {
	const int cx = state.game.cam_x, cy = state.game.cam_y, fire = state.world.fire;
	for (int y = cy; y <= mini(cy + view_h() + 1, MAP_SIZE - 1); ++y) for (int x = maxi(cx - 1, 1); x <= mini(cx + view_w() + 1, MAP_MAX); ++x) {
		const tile_t tile = get_tile(x, y);
		const int t = tile.terrain, seen = tile.seen, px = tile_x(x), py = tile_y(y);
		if (!visible(x, y)) continue;
		const bool tree = is_tree(t), burnt = (t == 0x47) || (t == 0x49);
		const int flame = (fire + x + y) & 3, next = (fire + x + y + 1) & 3;
		if ((tree || burnt) && (seen < SEEN_FELL_END)) {
			if (tree) { draw(px - 8, py, tile_sprite(t), DRAW_MASK); draw(px - 8, py - TILE_H, tile_sprite(t + 7), DRAW_MASK); }
			else { draw(px, py, tile_sprite(t == 0x47 ? 70 : 72), DRAW_MASK); draw(px, py - TILE_H, tile_sprite(t - 1), DRAW_MASK); }
			if (within(seen, 0x4b, 0x5a)) draw(px, py - 6, fire_sprite(next), DRAW_MASK);
			if (within(seen, 0x47, 0x4a)) { draw(px, py - 21, fire_sprite(8 + flame), DRAW_MASK); draw(px, py - 10, fire_sprite(flame), DRAW_MASK); }
		} else if (tree || burnt) { // falling
			if (within(seen, 0xc3, 0xc8)) {
				draw(px - TILE_W, py - TILE_H, fallen_sprite(burnt, 4), DRAW_MASK);
				draw(px, py - TILE_H, fallen_sprite(burnt, 5), DRAW_MASK);
				draw(px, py, fallen_sprite(burnt, 6), DRAW_MASK);
			} else if (within(seen, 0xbf, 0xc2)) {
				draw(px, py, fallen_sprite(burnt, 3), DRAW_MASK);
				draw(px - TILE_W, py, fallen_sprite(burnt, 2), DRAW_MASK);
			}
		}
		if (within(seen, 0x4b, 0x5a)) { draw(px, py, fire_sprite(12), DRAW_MASK); draw(px, py, fire_sprite(4 + flame), DRAW_MASK); }
		if (within(seen, 0x5b, 0x64)) draw(px, py, fire_sprite(flame), DRAW_MASK);
		if (within(seen, 0x46, 0x4a)) {
			if (!tree) draw(px, py, fire_sprite(12), DRAW_MASK);
			draw(px, py, fire_sprite((tree ? 4 : 8) + flame), DRAW_MASK);
		}
	}
}

// draw the four corners of a frame, dx and dy are the distances between them
static void draw_frame(const int x, const int y, const int dx, const int dy, const uint8_t color) {
	draw_color(x, y, button_sprite(1), DRAW_MASK, COL_PLAYER, color);
	draw_color(x + dx, y, button_sprite(2), DRAW_MASK, COL_PLAYER, color);
	draw_color(x + dx, y + dy, button_sprite(4), DRAW_MASK, COL_PLAYER, color);
	draw_color(x, y + dy, button_sprite(3), DRAW_MASK, COL_PLAYER, color);
}

// draw the current selection
static void draw_selection(void) {
	const uint8_t color = state.game.select.side != state.game.side ? COL_ENEMY : COL_WHITE;
	int x, y;
	const mover_t *m = selected_mover();
	if (m && (m->exist == 1) && mover_position(m, &x, &y)) draw_bracket(m, x, y, color);
	const house_t *h = selected_house();
	if (h) draw_frame(tile_x(h->x), tile_y(h->y), 32, 28, color);
}

// copy an area from the background picture
static void draw_back(const int x1, const int y1, const int x2, const int y2) {
	draw(x1, y1, (sprite_t){ 3, x1, y1, x2 - x1, y2 - y1 }, DRAW_SOLID);
}

// draw the buttons for a mover
static void draw_mover_slots(const mover_t *m) {
	if (m->type == COW) return;
	draw(275, 39, button_sprite(0), DRAW_MASK);
	if (is_caster(m->type)) {
		const int y = m->type == PRIEST ? 61 : 60;
		const sprite_t s = shot_sprite(m->type, 0, 1);
		if (m->magic >= 80) { draw(275, y, s, DRAW_MASK); draw(271, 59, s, DRAW_MASK); draw(279, 59, s, DRAW_MASK); }
		if ((m->type == PRIEST) && (m->magic > 25)) draw(275, 79, button_sprite(15), DRAW_SOLID);
		if ((m->type == PRIESTESS) && (m->magic > 49)) draw(275, 79, shield_sprite(0), DRAW_MASK);
	}
	if ((m->type == AXEMAN) && (state.game.slot == 2)) draw(275, 59, button_sprite(8), DRAW_MASK);
}

// draw the buttons for a house
static void draw_house_slots(const house_t *h) {
	const int milk = own_player()->milk;
	const bool spare = h->count < h->capacity;
	if (h->state != HOUSE_DONE) return;
	for (int button = 1; button <= 5; ++button) {
		const int slot = 6 - button, y = 19 + button * 20;
		if (milk < slot_cost(slot)) continue;
		const slot_t s = house_slot(h, slot);
		if (s.build == MODE_ROAD) draw(275, y, tile_sprite(40), DRAW_SOLID);
		if (s.icon) draw(275, y, button_sprite(s.icon), DRAW_SOLID);
		if (s.produce && spare) draw(275, y, mover_sprite(0, s.mover, 0, 0), DRAW_MASK);
	}
}

// draw a status bar
static void draw_status(const int x, const int value, const int maximum, const uint8_t color) {
	const int h = clampi(value * 20 / maxi(maximum, 1), 0, 20);
	bar(x, 27 - h, x + 3, 28, color);
}

// draw the frame and the sidebar
static void draw_sidebar(void) {
	draw_back(0, 0, VIDEO_WIDTH, VIEW_Y);
	draw_back(0, VIEW_Y, VIEW_X, VIDEO_HEIGHT);
	draw_back(VIEW_X + VIEW_W * TILE_W, VIEW_Y, VIDEO_WIDTH, VIDEO_HEIGHT);
	draw_back(VIEW_X, VIEW_Y + VIEW_H * TILE_H, VIEW_X + VIEW_W * TILE_W, VIDEO_HEIGHT);
	const sprite_t normal = { 3, 274, 58, 18, 16 }, active = { 3, 274, 38, 18, 16 };
	for (int i = 0; i < 5; ++i) draw(274, 38 + 20 * i, normal, DRAW_SOLID);

	// milk
	const player_t *p = own_player();
	draw_back(299, 41, 314, 150);
	bar(299, 150 - clampi(p->milk, 0, 1090) / 10, 314, 150, COL_WHITE);
	if (p->maxmilk <= 1090) bar(299, 150 - p->maxmilk / 10, 314, 151 - p->maxmilk / 10, COL_ENEMY);

	// switch for the minimap
	draw(274, 138, state.game.minimap ? active : normal, DRAW_SOLID);
	draw(275, 139, button_sprite(7), DRAW_MASK);

	// selection
	const mover_t *m = selected_mover();
	const house_t *h = selected_house();
	if (!m && !h) return;
	const int side = m ? m->side : h->side, hp = m ? m->hp : h->hp, maxhp = m ? m->maxhp : h->maxhp, level = hp * 20 / maxi(maxhp, 1);
	draw_side(278, 7, face_sprite(m ? m->type : h->type + 9), DRAW_SOLID, side);
	draw_status(272, hp, maxhp, level < 5 ? COL_ENEMY : level < 10 ? 0xbd : 0xaf);
	if (!is_mine(side)) return;
	if (state.game.slot) draw(274, 18 + 20 * state.game.slot, active, DRAW_SOLID);
	if (m) {
		if (m->type == COW) draw_status(313, m->wait, 100, COL_WHITE);
		else draw_status(313, m->magic, 100, m->type == COMMANDER ? COL_ENEMY : 0xd5);
		draw_mover_slots(m);
	} else {
		if (h->type > HOUSE_MAIN) draw_status(313, h->capacity - h->count, h->capacity, 0xbd);
		draw_house_slots(h);
	}
}

// draw the minimap
static void draw_minimap(void) {
	const int rows = state.game.map_rows;
	if (rows <= 0) return;
	bar(11, 8, 77, 10 + rows, 0x31);
	for (int y = 0; y <= rows; ++y) for (int x = 0; x < MAP_SIZE - 1; ++x) {
		const tile_t tile = get_tile(x, y);
		const int t = tile.terrain, place = tile.place;
		uint8_t color = 0x43;
		if (within(t, 9, 0x15)) color = 0x76;
		else if (within(t, 0x16, 0x18)) color = 0x31;
		else if (is_road(t)) color = 0x2a;
		else if ((t == 0x44) || (t == 0x45)) color = 0xbd;
		else if ((t == 0x47) || (t == 0x49)) color = 0;
		else if (is_water(t)) color = 0xd5;
		else if (is_tree(t)) color = 0x0f;
		else if (is_fence(t)) color = 0x0a;
		else if (within(t, TERRAIN_RUIN, 0x109)) color = 0x31;
		if (is_own(place)) color = COL_WHITE;
		if (is_enemy(place)) color = COL_ENEMY;
		pset(x + 11, y + 8, visible(x, y) ? color : 0);
	}
	if (rows < MAP_MAX) return;
	for (int i = 0; i < 4; ++i) { // the frame consists of four corners
		sprite_t s = cursor_sprite(5);
		s.w /= 2; s.h /= 2;
		int x = state.game.cam_x + 11, y = state.game.cam_y + 8;
		if (i & 1) { s.x += s.w; x += view_w() - s.w; }
		if (i & 2) { s.y += s.h; y += view_h() + 1 - s.h; }
		draw_color(x, y, s, DRAW_MASK, COL_PLAYER, COL_WHITE);
	}
}

// draw all texts
static void draw_texts(void) {
	static const char *builds[] = { "Weg bauen", "Zaun bauen", "Scheune bauen", "Haus der J[ger bauen", "Haus der Priester bauen", "Haus der K[mpfer bauen", "Haus der Ritter bauen" };
	static const char *houses[] = { "Hauptgeb[ude", " Scheune", "Haus der J[ger", "Haus der Priester", "Haus der K[mpfer", "Haus der Ritter" };
	auto g = &state.game;
	if (state.net.duel && !state.net.over && (SDL_GetTicks() > state.net.stepped + 1000)) text_shadow(80, 90, "Warte auf Gegner ...", COL_WHITE);
	if (!g->texts) return;
	if (g->message_timer > 0) text_shadow(30, 170, g->message, COL_WHITE);
	if (within(g->mode, MODE_ROAD, MODE_KNIGHT)) text_shadow(50, 23, builds[g->mode - MODE_ROAD], COL_WHITE);
	const house_t *h = selected_house();
	if (h && is_mine(h->side)) text_shadow(50, 12, houses[h->type - 1], COL_YELLOW);
	if (g->select.mover && (g->select.nr == NR_FREE) && (g->select.index == 1)) { // somebody special
		if ((state.world.goal == 1) && (g->select.side == 0)) text_shadow(101, 30, state.world.name, COL_YELLOW);
		if ((state.world.goal == 4) && (g->select.side == 1)) text_shadow(101, 30, state.world.name, COL_ENEMY);
	}
	if (g->aims) for (int i = 0; i < 2; ++i) text_shadow(20, 75 + i * 10, state.world.aims[i], COL_YELLOW);
}

// draw the cursor for building something
static void draw_build_cursor(const int mode) {
	int x, y;
	mouse_tile(&x, &y);
	const bool house = mode >= MODE_BARN;
	const uint8_t color = can_build(state.game.side + 1, mode, x, y, true) ? COL_WHITE : COL_ENEMY;
	draw_frame(tile_x(x), tile_y(y), house ? 32 : 0, house ? 28 : 0, color);
}

// draw the cursor inside the game
static void draw_game_cursor(void) {
	const int mx = state.input.x, my = state.input.y, cx = state.game.cam_x, cy = state.game.cam_y, mode = state.game.mode;
	const float ox = state.game.off_x, oy = state.game.off_y;
	const bool light = state.game.blink <= 1;
	const uint8_t color = light ? COL_WHITE : COL_YELLOW;
	int cursor = 1, x = 0, y = 0;

	// scroll borders
	if (my >= 0xc0) { draw_color(mx - 8, 0xb9, cursor_sprite(cy < cam_max_y() ? 9 : 12), DRAW_MASK, COL_PLAYER, color); return; }
	if (my < 8) { draw_color(mx - 8, 0, cursor_sprite((cy > 1) || (oy > 0.0f) ? 8 : 12), DRAW_MASK, COL_PLAYER, color); return; }
	if (mx < 11) { draw_color(0, my - 7, cursor_sprite((cx > 1) || (ox > 0.0f) ? 10 : 12), DRAW_MASK, COL_PLAYER, color); return; }
	if (mx > 0x132) { draw_color(VIDEO_WIDTH - 16, my - 7, cursor_sprite(cx < cam_max_x() ? 11 : 12), DRAW_MASK, COL_PLAYER, color); return; }

	const bool field = mouse_in(12, 10, 0x105, 187);
	if (field && within(mode, MODE_ROAD, MODE_KNIGHT)) { set_zoom(1); draw_build_cursor(mode); set_zoom(state.video.scale); return; }
	if (field && (mode == MODE_STORM)) {
		const mover_t *m = selected_mover();
		const sprite_t s = shot_sprite(m ? m->type : PRIEST, 0, 1);
		draw(mx - 8, my - 7, s, DRAW_MASK); draw(mx - 5, my - 8, s, DRAW_MASK); draw(mx - 11, my - 8, s, DRAW_MASK);
		return;
	}
	if (field && !state.game.dragging) {
		mouse_tile(&x, &y);
		const int place = get_tile(x, y).place;
		const bool seen = in_view(x, y);
		if (mouse_on_minimap()) cursor = can_command() ? 4 : 15;
		else if (can_command()) {
			const int guess = guess_mode(&x, &y);
			cursor = guess == MODE_MOVE ? 2 : guess == MODE_ATTACK ? 3 : guess == MODE_WORK ? 13 : 12;
			if (is_own(place) && seen && (cursor == 12)) cursor = 5;
			if ((guess == MODE_ATTACK) && (selected_mover()->type == COW)) cursor = 12;
		} else if (is_owned(place) && seen) cursor = 5;
	}
	if ((cursor == 2) && !light) cursor = 7;
	if ((cursor == 3) && !light) cursor = 6;
	if (cursor == 1) draw_color(mx - 2, my - 2, cursor_sprite(1), DRAW_MASK, 0, 0);
	else if (cursor == 5) { // the frame has the size of a mover
		set_zoom(1);
		draw_color(mx * state.video.scale - 8, my * state.video.scale - 7, cursor_sprite(5), DRAW_MASK, COL_PLAYER, color);
		set_zoom(state.video.scale);
	} else if (cursor == 13) draw(mx - 8, my - 7, button_sprite(8), DRAW_MASK);
	else if (cursor == 15) draw_color(mx - 8, my - 7, cursor_sprite(5), DRAW_MASK, COL_PLAYER, color);
	else draw_color(mx - 8, my - 7, cursor_sprite(cursor), DRAW_MASK, COL_PLAYER, cursor == 12 ? COL_PLAYER : color);
}

// draw the arrow for the menus (it is independent from the palette)
static void draw_cursor(void) {
	static const uint16_t rows[13] = { 0x0001, 0x0006, 0x001e, 0x000c, 0x0014, 0x0020, 0x0040, 0x0080, 0x0100, 0x0200, 0x0400, 0x0800, 0x1000 };
	const int scale = state.video.scale;
	const uint32_t white = 0x01010100u * (255 * state.scene.fade / VIDEO_FADE) | 255;
	for (int pass = 0; pass < 2; ++pass) for (int y = 0; y < 13; ++y) for (int x = 0; x < 13; ++x) { // shadow first
		const int px = state.input.x + x - (pass ? 0 : 1), py = state.input.y + y + (pass ? 0 : 1);
		if (!(rows[y] & (1 << x)) || !within(px, 0, VIDEO_WIDTH - 1) || !within(py, 0, VIDEO_HEIGHT - 1)) continue;
		for (int i = 0; i < scale * scale; ++i) state.video.pixels[(py * scale + i / scale) * VIDEO_WIDTH * scale + px * scale + i % scale] = pass ? white : 255;
	}
}

// draw the complete game
static void draw_game(void) {
	const int scale = state.video.scale, *drag = state.game.drag;
	set_zoom(1); // the map uses the full resolution
	set_clip(VIEW_X * scale, VIEW_Y * scale, (VIEW_X + VIEW_W * TILE_W) * scale, (VIEW_Y + VIEW_H * TILE_H) * scale);
	draw_ground();
	for (int i = 0; i < 2; ++i) each_mover(&state.players[i], draw_dead);
	for (int i = 0; i < 2; ++i) each_mover(&state.players[i], draw_mover);
	for (int i = 0; i < 2; ++i) each_mover(&state.players[i], draw_shot);
	draw_trees();
	draw_shade();
	draw_fog();
	draw_mark();
	draw_selection();
	set_zoom(scale);
	set_clip(VIEW_X, VIEW_Y, VIEW_X + VIEW_W * TILE_W, VIEW_Y + VIEW_H * TILE_H);
	draw_minimap();
	set_zoom(scale);
	draw_sidebar();
	draw_texts();
	if (state.game.dragging) {
		set_zoom(1);
		rect(drag[0] * scale, drag[1] * scale, drag[2] * scale, drag[3] * scale, COL_WHITE);
		set_zoom(scale);
	}
	draw_game_cursor();
}


//==[[ Game Routines ]]=================================================================================================

// check if the level is won (1) or lost (2)
static int check_goal(void) {
	const auto w = &state.world;
	const player_t *own = &state.players[0], *enemy = &state.players[1];
	int own_movers = 0, own_houses = 0, enemies = 0;
	for (int i = 1; i < MOVER_COUNT; ++i) { own_movers += own->movers[i].exist != 0; if (w->goal == 0) enemies += enemy->movers[i].exist == 1; }
	for (int i = 0; i < HOUSE_COUNT; ++i) {
		own_houses += own->houses[i].state != HOUSE_NONE;
		enemies += enemy->houses[i].state != HOUSE_NONE;
	}
	const bool guest_seen = on_map(w->guest_x, w->guest_y) && w->seen[w->guest_x][w->guest_y];
	switch (w->goal) {
		case 1: // bring somebody to a place
			if (!w->guest_x && !own->movers[1].exist) return 2;
			if (w->place[w->goal_x][w->goal_y] == PLACE_PLAYER + 201) return 1;
			return own_movers ? 0 : 2;
		case 2: // build a village
			if (own_houses >= w->goal_value) return 1; // ruins are counted as long as somebody of the house is alive
			return own_movers || own_houses ? 0 : 2;
		case 4: // kill somebody
			if (guest_seen && !enemy->movers[1].exist) return 1;
			return own_movers ? 0 : 2;
		default: // destroy everything or a single house
			if ((w->goal_value < HOUSE_COUNT) && (enemy->houses[w->goal_value].state == HOUSE_NONE) && w->goal_value) return 1;
			if (!enemies) return 1;
			return own_movers || own_houses ? 0 : 2;
	}
}

// check if a duel is won (1), lost (2) or a draw (3)
static int check_duel(void) {
	bool alive[2] = {};
	for (int side = 0; side < 2; ++side) { // cows cannot win
		for (int slot = 0; slot < MOVER_SLOTS; ++slot) {
			const mover_t *m = slot_mover(&state.players[side], slot);
			alive[side] |= (m->exist == 1) && (m->type != COW);
		}
		for (int i = 0; i < HOUSE_COUNT; ++i) alive[side] |= state.players[side].houses[i].state == HOUSE_DONE;
	}
	if (alive[0] && alive[1]) return 0;
	return alive[state.game.side] ? 1 : alive[!state.game.side] ? 2 : 3;
}

// handle guests and potions
static void update_specials(void) {
	auto w = &state.world;
	if ((w->goal == 1) && w->guest_x && w->seen[w->guest_x][w->guest_y]) { // guest was found
		mover_create(&state.players[0].movers[1], PLACE_PLAYER + 201, 1, clampi(w->goal_value, 0, MOVER_TYPES - 1), w->guest_x, w->guest_y, 5);
		w->guest_x = 0;
	}
	select_t found;
	if (!w->potion || !place_mover(w->place[w->potion_x][w->potion_y], &found)) return;
	mover_t *m = get_mover(&state.players[found.side], found.nr, found.index);
	if (m->type == BEAR) return;
	m->type = BEAR; m->sight = 4; m->range = 1; m->damage = 5; m->armour = 1; m->maxhp = 50; m->hp = mini(m->hp, 50); m->maxdelay = 16; // you become a bear
}

// play the requested answer after the current one
static void update_answer(void) {
	int id = state.game.answer;
	if (!id || is_playing(0)) return;
	if (state.input.x & 1) id = id == 0x1c ? 0x17 : id == 0x1d ? 0x18 : id == 0x1f ? 0x19 : id; // alternative voices
	play_sound(0, id, -1, -1);
	state.game.answer = 0;
}

// remove the selection when it does not exist anymore
static void check_selection(void) {
	const mover_t *m = selected_mover();
	const house_t *h = selected_house();
	if (m && (m->exist != 1)) {
		const select_t old = state.game.select;
		if (state.game.group) { // take another member of the group
			for (int slot = 0; slot < MOVER_SLOTS; ++slot) {
				const mover_t *other = slot_mover(own_player(), slot);
				if (other->selected && (other->exist == 1)) state.game.select = (select_t){ .side = state.game.side, .mover = true, .nr = slot_nr(slot), .index = slot_index(slot) };
			}
		}
		if ((old.nr == state.game.select.nr) && (old.index == state.game.select.index)) { unselect(); if (state.game.mode >= MODE_MOVE) state.game.mode = MODE_SELECT; }
	}
	if (h && ((h->state == HOUSE_NONE) || (h->state == HOUSE_RUIN))) { unselect(); state.game.mode = MODE_SELECT; }
	if (state.world.fog && (state.game.select.side == !state.game.side)) { // the enemy has disappeared
		bool view = m && in_view(m->x, m->y);
		if (h) for (int i = 0; i < 9; ++i) view |= in_view(h->x + i % 3, h->y + i / 3);
		if (!view) unselect();
	}
	if (state.game.slot_timer && !--state.game.slot_timer) state.game.slot = 0;
	if ((m = selected_mover()) && !state.game.slot_timer && (state.game.mode != MODE_STORM)) state.game.slot = command_slot(m);
}

// a single step of the game
static void update_game(void) {
	auto g = &state.game;
	if (++g->round >= 6) {
		if (state.world.ai == 0) ai_village(&state.players[1]);
		if (state.world.ai == 2) ai_guards(&state.players[1]);
		if (state.world.wanderer) ai_wanderer(&state.players[1]);
		g->round = 0;
	}
	for (int i = 0; i < 2; ++i) update_player(&state.players[i]);
	for (int i = 0; i < 2; ++i) each_mover(&state.players[i], animate_mover);
	update_world();
	update_specials();
	update_fog();
	check_selection();
	update_answer();
	if (++g->blink > 4) g->blink = 0;
	if (g->mark.timer) { if (g->mark.timer == 6) g->mark.timer = 0; else g->mark.timer--; }
	g->map_rows = clampi(g->map_rows + (g->minimap ? 4 : -4), 0, MAP_MAX);
	if (g->message_timer) g->message_timer--;
	if (g->round == 2) g->result = state.net.duel ? check_duel() : check_goal();
}

// scroll the map with the mouse or keyboard (independent from the game speed)
static void update_scroll(const float seconds) {
	auto g = &state.game;
	const float distance = TILE_W * state.video.scale * seconds / (0.04f + 0.03f * g->scroll_speed); // seconds per tile, depends on the option
	float dx = 0.0f, dy = 0.0f;
	const bool *keys = SDL_GetKeyboardState(nullptr);
	const bool mouse = state.input.inside && !g->dragging;
	const int mx = state.input.x, my = state.input.y;
	if ((mouse && (mx < 11)) || keys[SDL_SCANCODE_LEFT]) dx -= distance;
	if ((mouse && (mx > 0x132)) || keys[SDL_SCANCODE_RIGHT]) dx += distance;
	if ((mouse && (my < 8)) || keys[SDL_SCANCODE_UP]) dy -= distance;
	if ((mouse && (my >= 0xc0)) || keys[SDL_SCANCODE_DOWN]) dy += distance;
	if ((dx == 0.0f) && (dy == 0.0f)) return;
	set_camera(g->cam_x * TILE_W + g->off_x + dx, g->cam_y * TILE_H + g->off_y + dy);
	state.video.dirty = true;
}


// return the settings as text
static const char *settings_text(void) {
	return strf("highres=%d\ntexts=%d\nsound=%d\nmusic=%d\nvolume=%d\nscroll=%d\nspeed=%d\nfog=%d\n", state.video.scale - 1, state.game.texts,
		state.audio.sound_on, state.audio.music_on, state.audio.volume, state.game.scroll_speed, state.game.speed, state.game.fog);
}

// store the settings when something was changed, the game does not depend on it
static void save_settings(void) {
	char path[2048];
	const char *str = settings_text();
	if (!state.core.settings[0] || !strcmp(state.core.settings, str)) return;
	SDL_strlcpy(state.core.settings, str, sizeof(state.core.settings));
	if (!pref_file(path, sizeof(path), "victory.ini") || !SDL_SaveFile(path, state.core.settings, strlen(state.core.settings))) SDL_Log("Could not store the settings: %s", SDL_GetError());
}

// load the settings, missing or invalid values are ignored
static void load_settings(void) {
	char path[2048];
	int values[] = { state.video.scale - 1, state.game.texts, state.audio.sound_on, state.audio.music_on, state.audio.volume, state.game.scroll_speed, state.game.speed, state.game.fog };
	static const struct { const char *name; int maximum; } keys[] = { {"highres=", VIDEO_SCALE - 1}, {"texts=", 1}, {"sound=", 1}, {"music=", 1}, {"volume=", 5}, {"scroll=", 5}, {"speed=", 5}, {"fog=", 1} };
	char *data = pref_file(path, sizeof(path), "victory.ini") ? SDL_LoadFile(path, nullptr) : nullptr;
	for (const char *line = data; line; line = strchr(line, '\n')) {
		if (*line == '\n') ++line;
		for (size_t i = 0; i < SDL_arraysize(keys); ++i) {
			const size_t length = strlen(keys[i].name);
			if (strncmp(line, keys[i].name, length)) continue;
			char *end;
			const long value = strtol(line + length, &end, 10);
			if (end != line + length) values[i] = (int)SDL_clamp(value, 0L, (long)keys[i].maximum);
		}
	}
	SDL_free(data);
	set_scale(values[0] + 1);
	state.game.texts = values[1]; state.audio.sound_on = values[2]; state.audio.music_on = values[3];
	state.audio.volume = values[4]; state.game.scroll_speed = values[5]; state.game.speed = values[6]; state.game.fog = values[7];
	SDL_strlcpy(state.core.settings, settings_text(), sizeof(state.core.settings));
}

// switch to another scene
static void go_scene(const int scene) {
	if (state.scene.current == SCENE_OPTIONS) save_settings();
	state.scene.next = scene; state.scene.fading = -1;
}

// switch to a text screen
static void go_text(const int mode, const int index) {
	state.scene.next_mode = mode; state.scene.next_index = index;
	go_scene(SCENE_TEXT);
}


//==[[ Network Routines ]]==============================================================================================

/*
	Both computers execute the same game step by step, only the orders are transferred. An order is sent some steps
	before its execution. A step has to wait until the orders of both sides are available. Every order message contains
	a checksum of the game to detect differences.

	message: type (1 byte), length (2 bytes), content
		MSG_HELLO: "VICT", version
		MSG_START: speed, delay, fog of war, text of the map
		MSG_ORDER: step (4 bytes), checksum (4 bytes), order (28 bytes)
		MSG_QUIT: the player gives up
		MSG_END: the duel is decided or the connection is lost
		MSG_DIFF: the games are different
*/

// calculate the checksum of an integer
static inline uint32_t sum32(const uint32_t sum, const int value) {
	return (sum ^ (uint32_t)value) * 16777619u + (sum >> 15);
}

// calculate the checksum of the complete game
static uint32_t game_sum(void) {
	const auto w = &state.world;
	uint32_t sum = 2166136261u;
	sum = sum32(sum32(sum32(sum, w->clock), w->things), state.game.round);
	for (int x = 0; x < MAP_SIZE; ++x) for (int y = 0; y < MAP_SIZE; ++y) {
		sum = sum32(sum32(sum, w->place[x][y] | (w->terrain[x][y] << 16)), w->seen[x][y] | (w->hits[x][y] << 8) | (w->known[x][y] << 16));
		sum = sum32(sum, w->sight[x][y] | (w->glimpse[0][x][y] << 8) | (w->glimpse[1][x][y] << 16));
	}
	for (int side = 0; side < 2; ++side) {
		player_t *p = &state.players[side];
		sum = sum32(sum32(sum, p->milk), p->toggle);
		for (int i = 0; i < HOUSE_COUNT; ++i) {
			const house_t *h = &p->houses[i];
			sum = sum32(sum32(sum32(sum32(sum32(sum, h->state), h->type), h->hp), h->x), h->y);
		}
		for (int slot = 0; slot < MOVER_SLOTS; ++slot) {
			const mover_t *m = slot_mover(p, slot);
			if (!m->exist) continue;
			const int values[] = {
				m->id, m->exist, m->type, m->x, m->y, m->tx, m->ty, m->hp, m->magic, m->shield, m->cmd, m->next, m->target, m->keep, m->delay,
				m->wait, m->steps, m->gx, m->gy, m->hx, m->hy, m->shot.phase, m->shot.steps, m->shot.tx, m->shot.ty,
			};
			for (size_t k = 0; k < SDL_arraysize(values); ++k) sum = sum32(sum, values[k]);
		}
	}
	return sum;
}

// write and read big endian values
static void put32(uint8_t *data, const uint32_t value) {
	for (int i = 0; i < 4; ++i) data[i] = value >> (24 - i * 8);
}
static uint32_t get32(const uint8_t *data) {
	return ((uint32_t)data[0] << 24) | (data[1] << 16) | (data[2] << 8) | data[3];
}

// convert an order for the network
static void write_order(uint8_t *data, const order_t *order) {
	const uint8_t values[8] = { order->kind, order->cmd, order->nr, order->index, order->x, order->y, order->target >> 8, order->target };
	memcpy(data, values, sizeof(values));
	memcpy(data + sizeof(values), order->members, ORDER_MEMBERS);
}

// convert an order from the network, never trust the values
static bool read_order(const uint8_t *data, order_t *order) {
	*order = (order_t){ .kind = data[0], .cmd = data[1], .nr = data[2], .index = data[3], .x = data[4], .y = data[5], .target = (data[6] << 8) | data[7] };
	memcpy(order->members, data + 8, ORDER_MEMBERS);
	const int cmd = order->cmd;
	if (!on_map(order->x, order->y) || (order->nr > NR_FREE) || (order->index >= (order->nr < NR_FREE ? HOUSE_MOVERS : MOVER_COUNT))) return false;
	switch (order->kind) {
		case ORDER_NONE: return true;
		case ORDER_HOUSE: return (order->nr < HOUSE_COUNT) && within(cmd, 1, 5);
		case ORDER_BUILD: return within(cmd, MODE_ROAD, MODE_KNIGHT);
		case ORDER_MOVER: case ORDER_GROUP:
			return (cmd == CMD_MOVE) || (cmd == CMD_ATTACK) || (cmd == CMD_GUARD) || (cmd == CMD_STORM) || (cmd == CMD_BUILD) || (cmd == CMD_SHIELD);
	}
	return false;
}

// close the connection
static void close_link(void) {
	auto n = &state.net;
	if (n->socket) NET_DestroyStreamSocket(n->socket);
	if (n->server) NET_DestroyServer(n->server);
	if (n->remote) NET_UnrefAddress(n->remote);
	n->socket = nullptr; n->server = nullptr; n->remote = nullptr;
	n->mode = LINK_OFF; n->fill = 0;
}

// change the state of the connection
static void set_link(const int mode) {
	state.net.mode = mode; state.net.opened = state.net.received = SDL_GetTicks();
}

// prepare a new connection
static bool open_link(void) {
	auto n = &state.net;
	close_link();
	if (!n->ready && !(n->ready = NET_Init())) { SDL_strlcpy(n->status, "Kein Netzwerk vorhanden.", sizeof(n->status)); return false; }
	return true;
}

// send a message (a broken connection is detected while reading)
static void send_message(const int type, const void *data, const size_t size) {
	uint8_t buffer[NET_LIMIT + NET_HEADER] = { type, size >> 8, size };
	if (!state.net.socket || (size > NET_LIMIT)) return;
	if (size) memcpy(buffer + NET_HEADER, data, size);
	NET_WriteToStreamSocket(state.net.socket, buffer, size + NET_HEADER);
}

// introduce ourself to the other computer
static void send_hello(void) {
	static const uint8_t hello[5] = { 'V', 'I', 'C', 'T', NET_VERSION };
	send_message(MSG_HELLO, hello, sizeof(hello));
	state.net.fill = 0;
	set_link(LINK_HELLO);
}

// send the order for a later step
static void send_order(void) {
	auto n = &state.net;
	uint8_t data[NET_ORDER];
	n->orders[state.game.side][n->sent % NET_RING] = n->order;
	put32(data, n->sent); put32(data + 4, n->sums[state.game.side][n->step % NET_RING]);
	write_order(data + 8, &n->order);
	send_message(MSG_ORDER, data, sizeof(data));
	n->order = (order_t){ .kind = ORDER_NONE };
	n->sent++;
}

// the duel is over: show some lines
static void end_duel(const int mode, const int message, const char *title, const char *first, const char *second) {
	auto n = &state.net;
	if (n->over) return;
	n->over = true;
	memset(n->lines, 0, sizeof(n->lines));
	SDL_strlcpy(n->lines[3], title, sizeof(n->lines[0]));
	SDL_strlcpy(n->lines[6], first, sizeof(n->lines[0]));
	SDL_strlcpy(n->lines[8], second, sizeof(n->lines[0]));
	send_message(message, nullptr, 0);
	set_link(LINK_CLOSE); // the remaining orders have to reach the other computer
	go_text(mode, 0);
}

// show the result and return to the normal rules
static void finish_duel(void) {
	auto s = &state.scene;
	memcpy(s->lines, state.net.lines, sizeof(s->lines));
	s->count = 9;
	state.net.duel = false; state.game.side = 0;
	play_music(s->mode == TEXT_VICTORY ? 6 : s->mode == TEXT_DEFEAT ? 7 : 5);
}

// the player does not want to continue
static void give_up(void) {
	end_duel(TEXT_DEFEAT, MSG_QUIT, "Aufgegeben!", "Du hast das Schlachtfeld verlassen", "und Dein Dorf dem Gegner ^berlassen.");
}

// the duel cannot be continued
static void cancel_duel(const char *reason) {
	end_duel(TEXT_BRIEFING, state.net.differs ? MSG_DIFF : MSG_END, "Duell abgebrochen", reason, "Keine Seite hat gewonnen.");
}

// compare the checksums of both computers after a step
static bool check_sum(const int step) {
	const auto n = &state.net;
	if ((step > n->step) || (step >= n->got - n->delay) || (n->sums[0][step % NET_RING] == n->sums[1][step % NET_RING])) return true;
	SDL_Log("The checksums of step %d are different: %08x %08x", step, n->sums[0][step % NET_RING], n->sums[1][step % NET_RING]);
	state.net.differs = true;
	cancel_duel("Die beiden Spiele sind nicht mehr gleich.");
	return false;
}

// check if the text contains a complete map
static bool is_map(const char *pos, const char *end) {
	for (int y = 0; y < MAP_SIZE; ++y) {
		pos = pos < end ? memchr(pos, '!', end - pos) : nullptr;
		if (!pos || (end - pos <= MAP_SIZE)) return false;
		pos += MAP_SIZE + 1;
	}
	return true;
}

// maps for the duel, every map starts with '$' and has its name between '*'
static const char duel_maps[] =
	"$D3 E0 T00 M9 *Grasland*\n"
	"!aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"
	"!a       ACABBF                                          AAB      a\n"
	"!a       FAACAABC                                       CBA    n  a\n"
	"!aB       BBCFF                        AA               F         a\n"
	"!aCF       F                          BCF             A C         a\n"
	"!aAA                                   BB            BBF          a\n"
	"!a                                                    B           a\n"
	"!a                                          n B             n     a\n"
	"!a  FA                                      n C                   a\n"
	"!a   A                                       AFF                  a\n"
	"!a AAC        t                               AnA                 a\n"
	"!a BABd       t                                AF                 a\n"
	"!a CAA       Ht     I                                             a\n"
	"!a  B     tttttttttttttt                                          a\n"
	"!a  FF        t               A           c      c   c            a\n"
	"!a FACBb      t y y         CBBC                                  a\n"
	"!a BCC        t             AC BA                 A     A         a\n"
	"!a CCB        t z z            BF                ACB n  A    d    a\n"
	"!a   B                         AB                FCA   AA         a\n"
	"!a    c                                    b     BA B   F         a\n"
	"!a      d            C      d       B          CA      A          a\n"
	"!a    n       F   ABCBA            AAFBA      B      AA           a\n"
	"!a            A   ABAF             B  F A    B                    a\n"
	"!a           FC AFF  dAF                 F    C           A       a\n"
	"!a          AAFFFFB   ABCB                              A CF      a\n"
	"!a            C  B F  A BA                              BAAAC     a\n"
	"!a               CCF      B     c c    F AB           A AACAC     a\n"
	"!a   AA          FA     AABF       ABFFAAAAcn          B   B      a\n"
	"!a  ABF   b             AAF        CCABAAA                 CC     a\n"
	"!a  dCF        FBA     A  F          F CBBB                AA     a\n"
	"!a   C Cc      BAA       C              ACCB               AA     a\n"
	"!a    AA     b CF       A              BAA AA                     a\n"
	"!a   AAC         C     A    c    ..     A               b         a\n"
	"!a         b               A     ..    c    A     C         CAA   a\n"
	"!a                     AA AAB              A       FC b     AA    a\n"
	"!a     AA               BCCA              C       AAB      cC C   a\n"
	"!a     AA                BBBC F          F  A     ABF        FCd  a\n"
	"!a     CC                 AAABACC        FAA             b   FBA  a\n"
	"!a      B   B          ncAAAAFFBA       FBAA     AF          AA   a\n"
	"!a     CACAA A           BA F    c c     B      FCC               a\n"
	"!a     CAAAB                              AB A  F B  C            a\n"
	"!a      FC A                              BCBA   BFFFFAA          a\n"
	"!a       A           C    F                 FAd  FFA CF           a\n"
	"!a                    B    A F  B             FABA   A            a\n"
	"!a           AA      B      ABFAA            ABCBA   F       n    a\n"
	"!a          A      AC          B       d      C            d      a\n"
	"!a         F   B AB     b                                    c    a\n"
	"!a         AA   ACF                BA                         B   a\n"
	"!a    d    A  n BCA                FB            W W t        BCC a\n"
	"!a         A     A                 AB CA             t        CCB a\n"
	"!a                                  CBBC         U U t      bBCAF a\n"
	"!a            c   c      c           A               t        FF  a\n"
	"!a                                          tttttttttttttt     B  a\n"
	"!a                                                   t        AAC a\n"
	"!a                 FA                                t       dBAB a\n"
	"!a                 AnA                           O   t  N     CAA a\n"
	"!a                  FFA                                       A   a\n"
	"!a                   C n                                      AF  a\n"
	"!a     n             B n                                          a\n"
	"!a           B                                                    a\n"
	"!a          FBB            BB                                   AAa\n"
	"!a         C A             FCB                          F       FCa\n"
	"!a         F               AA                        FFCBB       Ba\n"
	"!a  n    ABC                                       CBAACAAF       a\n"
	"!a      BAA                                          FBBACA       a\n"
	"!aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"
	"$D3 E0 T00 M9 *Am Fluss*\n"
	"!aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"
	"!a                                                  A             a\n"
	"!a                               A A             CC A             a\n"
	"!a                                FCACBF       AC  A              a\n"
	"!a                              CACF    AA     ABF        A AA    a\n"
	"!a                              BBC A   B              BC  B  FC  a\n"
	"!a                               FCBF    AA          nFCFF  FF A  a\n"
	"!a                                FFA    BA            CB B  FA C a\n"
	"!a                               B A AF    AA           BB    CB  a\n"
	"!a            t                  CCCAB     A              AC   b  a\n"
	"!a            t                  A  AA     FF             C       a\n"
	"!a c  n      Ht     I                n     C     b n      F       a\n"
	"!a        tttttttttttttt  C             AA                F BA    a\n"
	"!a            t          BF      n   F ABA           F     AFA    a\n"
	"!a            t y y       A          ABAB        d  BAB     A     a\n"
	"!a            t            AC b     C CACC        b  F B          a\n"
	"!a     n      t z z       AC    F   FBFAB           AA   c n      a\n"
	"!a    b  F               BAA AFF    CAA B                       b a\n"
	"!a     AFc             A    A       AFA  FF            n          a\n"
	"!a     BB  F         C BAA FA      B    F  C              n       a\n"
	"!a      AAF           B B BBB   B  C n FACB    c                  a\n"
	"!a    ACBB B          CC  A    A   CA ACA                   n     a\n"
	"!a     B CC          FC   C   A   F  FAFA                         a\n"
	"!a      CA            A  ACABF    ABC  CB A                       a\n"
	"!a      AA                FAC    ACC BAABC                        a\n"
	"!a   C                  FAB       FA ABCC                    d    a\n"
	"!a   FA  A           wwwwAB      A   FFA                         wa\n"
	"!a     AAAF       wwwwwwwwww   AB     CcA                     wwwwa\n"
	"!a       A     222wwwwwwwwwwwwwAAA F                       wwwwwwwa\n"
	"!a       C    w222wwwwwwwwwwwwwwF Fn                      wwwwwwwwa\n"
	"!a        d www222wwwwwwwwwwwwwwww      b               wwwwwwwwwwa\n"
	"!a        wwwww222wwwwwwwwwwwwwwwwwwc                 wwwwwwwwwwwwa\n"
	"!a      wwwwwww222    ACB   wwwwwwwwww            222wwwwwwwww    a\n"
	"!a    wwwwwwwww222            wwwwwwwwww   BCA    222wwwwwww      a\n"
	"!awwwwwwwwwwww                 cwwwwwwwwwwwwwwwwww222wwwww        a\n"
	"!awwwwwwwwww               b      wwwwwwwwwwwwwwww222www d        a\n"
	"!awwwwwwww                      nF Fwwwwwwwwwwwwww222w    C       a\n"
	"!awwwwwww                       F AAAwwwwwwwwwwwww222     A       a\n"
	"!awwww                     AcC     BA   wwwwwwwwww       FAAA     a\n"
	"!aw                         AFF   A      BAwwww           A  AF   a\n"
	"!a    d                    CCBA AF       BAF                  C   a\n"
	"!a                        CBAAB CCA    CAF                AA      a\n"
	"!a                       A BC  CBA    FBACA  A            AC      a\n"
	"!a                         AFAF  F   A   C   CF          CC B     a\n"
	"!a     n                   ACA AC   A    A  CC          B BBCA    a\n"
	"!a                  c    BCAF n C  B   BBB B B           FAA      a\n"
	"!a       n              C  F    B      AF AAB C         F  BB     a\n"
	"!a          n            FF  AFA       A    A             cFA     a\n"
	"!a b                       B AAC    FFA AAB               F  b    a\n"
	"!a      n c   AA           BAFBF   F    CA       W W t      n     a\n"
	"!a          B F  b        CCAC C     b CA            t            a\n"
	"!a     A     BAB  d        BABA          A       U U t            a\n"
	"!a    AFA     F           ABA F   n      FB          t            a\n"
	"!a    AB F                AA             C  tttttttttttttt        a\n"
	"!a       F      n b     C     n                      t       n  c a\n"
	"!a       C             FF     AA  A                  t            a\n"
	"!a  b   CA              A     BACCC              O   t  N         a\n"
	"!a  BC    BB           AA    FA A B                               a\n"
	"!a C AF  B BC            AB    AFF                                a\n"
	"!a  A FF  FFCFn          AA    FBCF                               a\n"
	"!a  CF  B  CB              B   A CBB                              a\n"
	"!a    AA A        FBA     AA    FCAC                              a\n"
	"!a              A  CA       FBCACF                                a\n"
	"!a             A CC             A A                               a\n"
	"!a             A                                                  a\n"
	"!aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"
	"$D3 E0 T00 M9 *Finsterwald*\n"
	"!aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"
	"!aCFABBA AAAAAFBAB BBBB  CBCFFCC CAAA AAF BBB  C AC AFBFCAC AFAFCAa\n"
	"!aA BF AAA A B ACCBF A AF CACC C BACCFCCAB C F C AAFAFCAFBBA  BBFAa\n"
	"!aFBCA   FACFFC    FCBFB C AF CFA A BCCACCAF AAFB BBCF F  BFFFCFAAa\n"
	"!aA AAA  B A         AAA AA AABAAA  AAAB AFBBAAFA AFC ACFFBFCB  AAa\n"
	"!aAAAAACFAB            BA BFBFACA AFBABAACAF ABAA FC BACAABCBBAACBa\n"
	"!aCABB ACA             AAFAB ABAAAA  FBA ABBAAABCBBAC BAAFCBBC CFCa\n"
	"!aBAAAACB               ACFFAB C BBCBBAFBAAA AABAAAB FCBBFBB AAB Aa\n"
	"!aAC CA                  BAFB AFAA      F AAFFCAFA   ABAC FBA FAAFa\n"
	"!a  AFCA                 CFB               ABFFA       ABCCACFAFCAa\n"
	"!a F AB       t                              A          BCFFC  F Aa\n"
	"!aACA         t                     BF                   AF AC CA a\n"
	"!aBdC A      Ht     I         CAABAAA A A                ABAFA BAFa\n"
	"!aCAAFF   tttttttttttttt   FAAA  AB BA ABCA               AAA AA Ba\n"
	"!aA  BcB      t          CBF  CAC A FAAAABFBA              A FAA Fa\n"
	"!aF   BA      t y y      AFA FACABAABCCBCAABF              BFCAFAAa\n"
	"!aFFF AF      t          ACFA CCCCABCFAAAAB FF           ACFBBC AAa\n"
	"!aFA AA F     t z z     FCCC CA ABAFABFAC  ABF           FAFAF B Fa\n"
	"!aCAF FBCA             FFABBAA AF AFAFA FCCAC B         ABAA AFFAAa\n"
	"!aFA FAB  A           ABABFFAFAA AABAA CAFFFA AB       C AABAA BAAa\n"
	"!aFCB A  AB            CAF AABBBAFCACACAFCFAA AFFA     FAAC CA  AFa\n"
	"!a CCFFC A        A     AC AA AAACA CA ABA AACFACAAA   CBACFA AA  a\n"
	"!aA C  A FC   AABA A     ABBFA CCB BCBB CAAA B F  CC   AA A  FFACBa\n"
	"!aA B ACCB     CABAAB    FBBFFACBFCF AFCA CABF AFCCC   CAAC CABA Aa\n"
	"!aACBF B B      FCBABA    AFBB AFA AB   AB CAFCBAd F    A F CBAAACa\n"
	"!aCBCCCFAC      ACF C      AAFA CB  F AFAAFB FFFACAF    A FC B AF a\n"
	"!aC A AF B      AAA  FB     BcAAC  AC ACB ACBAAB FAA    BAAC ACBACa\n"
	"!aACBFBAC       FFAFFCA       AA   BBCBBAFACA ABAAFF     C AFFFFFAa\n"
	"!aABFABAA       CABBAABAF             BABAACAABCAA AF    BA AAAFB a\n"
	"!a CFBCA       B BBAA CAFC            FFAA ABAAABCFBB     BFAC AFBa\n"
	"!aCFCBF B      BCFC   cBCA             ABFCBA CCAF FCA   A FFB   Aa\n"
	"!aA CCCAB      AFCCAA BAFBCA           ACABAF AFAAAACA    CAC FCBBa\n"
	"!aBAB FBC      AB  FAAB A AB     ..     ACACBAA AAABB     CF FAF Aa\n"
	"!aA FAF FC     BBAAA AABCACA     ..     BA A BAAF  BA      CBF BABa\n"
	"!aBBCF CAC    ACAAAAFA FABACA           ACBFAB AACCFA      BACCC Aa\n"
	"!aA   BFF A   ACF FACC ABCFBA             ACBc   CFCB      B FBCFCa\n"
	"!aBFA CAFB     BBFCBAAABA AAFF            CFAC AABB B       ACBFC a\n"
	"!a BFAAA AB    FA AACBAACAABAB             FABAABBAC       AABAFBAa\n"
	"!aAFFFFFA C     FFAABA ACAFABBCBB   AA       ACFFAFF       CABFBCAa\n"
	"!aCABCA CAAB    AAF BAABCA BCA CA  CAAcB     BF  AAA      B FA A Ca\n"
	"!a FA B CF A    FACAFFF BFAAFA F  BC AFAA      C FCA      CAFCCCBCa\n"
	"!aCAAABC F A    F dABCFAC BA   BA AFA BBFA    ABABCF      B B FBCAa\n"
	"!aA ABAC CAAC   CCCFA FBAC ACFA FCFBCAFFBBF    BAABAC     BCCA B Aa\n"
	"!aBCAFF  A AA   CC  F B AAAC BBCB BCC AFBBA     A ABAA   CF A  C Aa\n"
	"!a  AA AFCABC   AAACAFCAA ABA AC ACAAA AA CA     A        A CFFCC a\n"
	"!aFA  AC CAAF     AFFA AAFCFACACACFABBBAA FAC            BA  A BCFa\n"
	"!aAAB AABAA C       BA AFFFAC AABAA AAFAFFBABA           A  BAF AFa\n"
	"!aAAFFA AABA         B CACCF AFAFA FA AABBAFF             ACBF FACa\n"
	"!aF B FAFAF           FBA  CAFBAFABA AC CCCF     W W t     F AA AFa\n"
	"!aAA CBBFCA           FF BAAAAFCBACCCC AFCA          t      FA FFFa\n"
	"!aAAFACFB              FBAACBCCBAABACAF AFA      U U t      AB   Fa\n"
	"!aF AAF A              ABFBAAAAF A CAC  FBC          t      BcB  Aa\n"
	"!aB AA AAA               ACBA AB BA  AAAF   tttttttttttttt   FFAACa\n"
	"!aFAB AFABA                A A AAABAAC               t       A CdBa\n"
	"!a AC CA FA                   FB                     t         ACAa\n"
	"!aA F  CFFCB          A                          O   t  N    BA F a\n"
	"!aACFAFCACCBA       AFFBA               BFC                 ACFA  a\n"
	"!aFAAF ABF CABA   AFACFFAA F      AAFA BFAB                  AC CAa\n"
	"!aA BAA BBFBBCF BAAABAA AAABFABBCBB C BAFFCA               BCAAAABa\n"
	"!aCFC CBBCFAAB CABBCBAAABBA ABF  AAAABA BAFAA             ACA BBACa\n"
	"!aBCAABBCBAACAB CF AABA FACAABABFA ACAFBFB AB            BAFCAAAAAa\n"
	"!aAA  BCFBFFCA CFA AFAABBFA BAAA  AAABAA AA AAA         A B  AAA Aa\n"
	"!aAAFCFFFB  F FCBB BFAA FACCACCB A AFC FA C BFBCF    CFFCAF   ACBFa\n"
	"!aAFBB  ABBFACFAFAA C F C BACCFCCAB C CCAC FA A FBCCA B A AAA FB Aa\n"
	"!aACFAFA CACFBFA CA C  BBB FAA AAAC CCFFCBC  BBBB BABFAAAAA ABBAFCa\n"
	"!aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n";

// return a map for the duel
static const char *duel_map(const int number, const char **end) {
	const char *pos = find_section(duel_maps, sizeof(duel_maps) - 1, number + 1, end);
	return pos && is_map(pos, *end) && (*end - pos <= NET_LIMIT - 2) ? pos : nullptr;
}

// return the name of a map or nothing if it does not exist
static const char *duel_map_name(const int number) {
	static char name[20];
	const char *end = nullptr, *pos = duel_map(number, &end);
	const char *start = pos ? memchr(pos, '*', end - pos) : nullptr, *stop = start ? memchr(start + 1, '*', end - start - 1) : nullptr;
	if (!stop) return nullptr;
	SDL_strlcpy(name, start + 1, SDL_min(sizeof(name), (size_t)(stop - start)));
	return name;
}

// start the duel
static void start_duel(const char *pos, const char *end, const int speed, const int delay, const bool fog) {
	auto n = &state.net;
	n->duel = true; n->entered = n->over = n->differs = n->lost = false;
	n->fog = fog; n->speed = speed; n->delay = delay; n->timer = n->step = 0; n->sent = n->got = delay;
	state.game.side = n->host ? 0 : 1;
	state.campaign.enemy_color = 0xd4;
	load_map(pos, end);
	SDL_strlcpy(state.world.aims[0], "Vernichte alle Krieger und", sizeof(state.world.aims[0]));
	SDL_strlcpy(state.world.aims[1], "H[user Deines Gegners !", sizeof(state.world.aims[1]));
	for (int i = 0; i < HOUSE_COUNT; ++i) {
		const house_t *h = &own_player()->houses[i];
		if (h->type == HOUSE_MAIN) set_camera((h->x + 1 - view_w() / 2) * TILE_W, (h->y + 1 - view_h() / 2) * TILE_H);
	}
	for (int side = 0; side < 2; ++side) for (int i = 0; i < NET_RING; ++i) n->orders[side][i] = (order_t){ .kind = ORDER_NONE };
	n->sums[state.game.side][0] = game_sum();
	set_link(LINK_PLAY);
	n->stepped = n->opened;
	go_scene(SCENE_GAME);
}

// wait for another player
static void host_duel(const int map) {
	auto n = &state.net;
	if (!open_link()) return;
	n->host = true; n->map = map;
	if (!(n->server = NET_CreateServer(nullptr, NET_PORT, 0))) {
		SDL_Log("NET_CreateServer() error: %s", SDL_GetError());
		SDL_strlcpy(n->status, "Der Port ist schon belegt.", sizeof(n->status));
		return;
	}
	SDL_strlcpy(n->status, "Warte auf einen Gegner ...", sizeof(n->status));
	set_link(LINK_LISTEN);

	// show the addresses of this computer
	int count = 0, used = 0;
	NET_Address **list = NET_GetLocalAddresses(&count);
	memset(n->local, 0, sizeof(n->local));
	for (int i = 0; list && (i < count) && (used < 3); ++i) {
		const char *str = NET_GetAddressString(list[i]);
		if (!str || strchr(str, ':') || !strncmp(str, "127.", 4) || !strncmp(str, "169.254.", 8)) continue;
		SDL_snprintf(n->local[used++], sizeof(n->local[0]), "Adresse: %s", str);
	}
	NET_FreeLocalAddresses(list);
}

// connect to another player
static void join_duel(void) {
	auto n = &state.net;
	if (!open_link()) return;
	n->host = false;
	SDL_strlcpy(n->status, "Verbinde ...", sizeof(n->status));
	if (!n->address[0] || !(n->remote = NET_ResolveHostname(n->address))) { SDL_strlcpy(n->status, "Die Adresse ist ung^ltig.", sizeof(n->status)); return; }
	set_link(LINK_RESOLVE);
}

// something went wrong with the connection
static void fail_link(const char *reason) {
	auto n = &state.net;
	if (n->mode != LINK_CLOSE) SDL_Log("Network problem: %s", reason);
	if (n->mode == LINK_PLAY) { n->lost = true; return; } // use the remaining orders first
	if (n->host && (n->mode == LINK_HELLO)) { // wait for the next one
		NET_DestroyStreamSocket(n->socket);
		n->socket = nullptr;
		set_link(LINK_LISTEN);
		return;
	}
	const bool closing = n->mode == LINK_CLOSE;
	close_link();
	if (!closing) SDL_strlcpy(n->status, reason, sizeof(n->status));
}

// handle a single message, return false if it is not valid
static bool handle_message(const int type, const uint8_t *data, const int size) {
	auto n = &state.net;
	if (n->mode == LINK_CLOSE) { if ((type == MSG_END) || (type == MSG_QUIT) || (type == MSG_DIFF)) n->lost = true; return true; }
	switch (type) {
		case MSG_HELLO: {
			if ((n->mode != LINK_HELLO) || (size != 5) || memcmp(data, "VICT", 4) || (data[4] != NET_VERSION)) return false;
			if (!n->host) return true;
			const char *end = nullptr, *pos = duel_map(n->map, &end);
			if (!pos) return false;
			const int step = maxi(state.game.speed * 2, 1) * TICK_TIME, delay = clampi((NET_LATENCY + step - 1) / step, 2, NET_DELAY_MAX);
			uint8_t start[NET_LIMIT] = { state.game.speed, delay, state.game.fog };
			memcpy(start + 3, pos, end - pos);
			send_message(MSG_START, start, end - pos + 3);
			NET_DestroyServer(n->server); // nobody else can join
			n->server = nullptr;
			start_duel(pos, end, state.game.speed, delay, state.game.fog);
			return true;
		}
		case MSG_START: {
			if ((n->mode != LINK_HELLO) || n->host || (size < 3) || (data[0] > 5) || (data[2] > 1) || !within(data[1], 1, NET_DELAY_MAX)) return false;
			const char *pos = (const char *)data + 3, *end = (const char *)data + size;
			if (!is_map(pos, end)) return false;
			start_duel(pos, end, data[0], data[1], data[2]);
			return true;
		}
		case MSG_ORDER: {
			order_t order;
			if ((n->mode != LINK_PLAY) || (size != NET_ORDER) || (get32(data) != (uint32_t)n->got)) return false;
			if ((n->got > n->step + n->delay * 2 + 1) || !read_order(data + 8, &order)) return false;
			const int other = !state.game.side, step = n->got - n->delay;
			n->orders[other][n->got % NET_RING] = order;
			n->sums[other][step % NET_RING] = get32(data + 4);
			n->got++;
			check_sum(step);
			return true;
		}
		case MSG_QUIT:
			if (n->mode != LINK_PLAY) return false;
			end_duel(TEXT_VICTORY, MSG_END, "Sieg!", "Dein Gegner hat aufgegeben.", "Das Land geh]rt Dir.");
			return true;
		case MSG_END: // our own game will come to the same result with the remaining orders
			n->lost = true;
			return n->mode == LINK_PLAY;
		case MSG_DIFF:
			n->differs = n->lost = true;
			return n->mode == LINK_PLAY;
	}
	return false;
}

// read all available messages
static void read_messages(void) {
	auto n = &state.net;
	for (;;) {
		const int count = NET_ReadFromStreamSocket(n->socket, n->input + n->fill, sizeof(n->input) - n->fill);
		if (count < 0) { fail_link("Die Verbindung wurde getrennt."); return; }
		if (!count) return;
		n->fill += count; n->received = SDL_GetTicks();
		int pos = 0;
		while (n->fill - pos >= NET_HEADER) {
			const uint8_t *data = n->input + pos;
			const int size = (data[1] << 8) | data[2];
			if (size > NET_LIMIT) { fail_link("Der Gegner hat eine andere Version."); return; }
			if (n->fill - pos < size + NET_HEADER) break;
			if (!handle_message(data[0], data + NET_HEADER, size)) { fail_link("Der Gegner hat eine andere Version."); return; }
			pos += size + NET_HEADER;
		}
		memmove(n->input, n->input + pos, n->fill - pos);
		n->fill -= pos;
	}
}

// update the connection, nothing is waiting here
static void update_link(void) {
	auto n = &state.net;
	const uint64_t now = SDL_GetTicks();
	switch (n->mode) {
		case LINK_LISTEN:
			if (!NET_AcceptClient(n->server, &n->socket)) fail_link("Das Netzwerk ist ausgefallen.");
			else if (n->socket) send_hello();
			break;
		case LINK_RESOLVE: {
			const NET_Status status = NET_GetAddressStatus(n->remote);
			if (status == NET_WAITING) break;
			if ((status == NET_FAILURE) || !(n->socket = NET_CreateClient(n->remote, NET_PORT, 0))) { fail_link("Die Adresse wurde nicht gefunden."); break; }
			set_link(LINK_CONNECT);
		} break;
		case LINK_CONNECT: {
			const NET_Status status = NET_GetConnectionStatus(n->socket);
			if (status == NET_SUCCESS) send_hello();
			else if ((status == NET_FAILURE) || (now > n->opened + 10000)) fail_link("Der Gegner antwortet nicht.");
		} break;
		case LINK_HELLO:
			read_messages();
			if ((n->mode == LINK_HELLO) && (now > n->opened + 5000)) fail_link("Der Gegner antwortet nicht.");
			break;
		case LINK_PLAY:
			if (!n->lost) read_messages();
			if ((n->mode == LINK_PLAY) && !n->lost && (now > n->received + 30000)) fail_link("Der Gegner antwortet nicht.");
			break;
		case LINK_CLOSE:
			if (!n->lost) read_messages();
			if ((n->mode == LINK_CLOSE) && ((now > n->opened + 5000) || (n->lost && (NET_GetStreamSocketPendingWrites(n->socket) <= 0)))) close_link();
			break;
	}
}

// execute the next step of the duel as soon as all orders are available
static void update_duel(void) {
	auto n = &state.net;
	if (n->mode != LINK_PLAY) return;
	if (!n->entered && (state.scene.current != SCENE_GAME)) return;
	n->entered = true;
	const int ticks = maxi(n->speed * 2, 1);
	if ((n->timer < ticks) && (++n->timer < ticks)) return;
	if (n->sent == n->step + n->delay) send_order();
	if (n->got <= n->step) { // the other computer is too slow
		if (n->lost) cancel_duel(n->differs ? "Die beiden Spiele sind nicht mehr gleich." : "Die Verbindung zum Gegner ist verloren.");
		return;
	}
	n->timer = 0;
	for (int i = 0; i < 2; ++i) state.players[i].order = n->orders[i][n->step % NET_RING];
	update_game();
	n->step++;
	n->sums[state.game.side][n->step % NET_RING] = game_sum();
	n->stepped = SDL_GetTicks();
	if (!check_sum(n->step)) return;
	switch (state.game.result) {
		case 1: end_duel(TEXT_VICTORY, MSG_END, "Sieg!", "Du hast Deinen Gegner vernichtend geschlagen.", "Das Land geh]rt Dir."); break;
		case 2: end_duel(TEXT_DEFEAT, MSG_END, "Niederlage!", "Deine Krieger sind gefallen,", "Dein Dorf ist nur noch Asche."); break;
		case 3: end_duel(TEXT_DEFEAT, MSG_END, "Unentschieden!", "Beide Seiten haben alles verloren.", "Niemand kann das Land beherrschen."); break;
	}
}

// close the connection at the end of the program
static void quit_link(void) {
	auto n = &state.net;
	if (n->mode == LINK_PLAY) { // tell it the other player
		send_message(MSG_QUIT, nullptr, 0);
		NET_WaitUntilStreamSocketDrained(n->socket, 500);
	}
	close_link();
	if (n->ready) NET_Quit();
}


//==[[ Scene Routines ]]================================================================================================

// areas of the campaign map: shape of the region in the picture and its position on the screen
static const struct { int16_t x1, y1, x2, y2, x, y; } regions[LEVEL_COUNT] = {
	{272,68,311,97,110,10}, {246,67,271,106,90,15}, {211,67,245,100,63,23}, {1,8,43,48,60,49}, {46,1,82,56,86,24},
	{93,2,131,52,114,35}, {138,7,176,37,142,44}, {185,10,222,41,171,49}, {4,68,40,111,81,79}, {50,66,97,110,102,73},
	{105,76,144,100,134,69}, {148,76,191,102,160,76}, {6,121,34,145,94,114}, {41,119,65,146,115,104}, {76,121,106,146,135,89},
	{118,117,153,147,163,98}, {163,116,202,145,188,89}, {8,169,36,193,108,128}, {43,151,84,197,130,104}, {86,168,123,197,156,123},
	{129,161,164,197,191,112}, {223,112,261,147,212,103}, {174,171,216,192,117,142}, {219,162,260,192,153,145}, {269,160,314,195,182,142},
};

// menu buttons
static const uint8_t button_y[5] = { 30, 57, 87, 114, 142 };

// play the song for the current level
static void play_level_music(void) {
	static const uint8_t songs[LEVEL_COUNT] = { 11,12,13,14,15,11,12,13,14,15,13,14,11,12,15,16,16,11,14,17,17,17,17,18,18 };
	play_music(within(state.campaign.level, 1, LEVEL_COUNT) ? songs[state.campaign.level - 1] : 12);
}

// start a new campaign
static void new_campaign(void) {
	static const uint8_t owners[LEVEL_COUNT] = { 2,2,2,3,2,2,4,4,3,3,2,4,3,3,5,4,4,3,5,5,5,5,5,5,5 };
	memcpy(state.campaign.owner, owners, sizeof(owners));
	memset(state.campaign.open, 0, sizeof(state.campaign.open));
	state.campaign.level = LEVEL_FIRST;
	go_text(TEXT_STORY, 1);
}

// the screen is black now: activate the next scene
static void enter_scene(void) {
	auto s = &state.scene;
	s->current = s->next; s->timer = 0; s->pressed = 0; s->fading = 1; s->edit = -1;
	switch (s->current) {
		case SCENE_LOGO: play_music(3); break;
		case SCENE_TITLE: play_music(2); break;
		case SCENE_TEXT:
			s->mode = s->next_mode; s->index = s->next_index; s->shown = 0;
			if (!s->index) { finish_duel(); break; }
			if (s->mode == TEXT_BRIEFING) load_level();
			s->count = load_text(s->mode, s->index, s->lines, nullptr);
			if (s->mode == TEXT_BRIEFING) play_music(5);
			if (s->mode == TEXT_VICTORY) play_music(6);
			if (s->mode == TEXT_DEFEAT) play_music(7);
			if ((s->mode == TEXT_STORY) && (s->index > 1)) play_music(1); // the title song continues during the introduction
			break;
		case SCENE_GAME:
			state.game.dragging = false;
			play_level_music();
			break;
		case SCENE_MENU: play_music(4); break;
		case SCENE_LOAD: case SCENE_SAVE: load_names(); break;
		case SCENE_JOIN:
			s->edit = 0;
			SDL_StartTextInput(state.video.window);
			break;
	}
}

// leave the text screen
static void finish_text(void) {
	const auto s = &state.scene;
	if (s->fading < 0) return;
	const int level = state.campaign.level;
	if (!s->index) { go_scene(SCENE_TITLE); return; }
	switch (s->mode) {
		case TEXT_BRIEFING: go_scene(SCENE_GAME); break;
		case TEXT_VICTORY: {
			int owned = 0;
			for (int i = 0; i < LEVEL_COUNT; ++i) owned += state.campaign.owner[i] == 1;
			if (owned == LEVEL_COUNT) go_text(TEXT_STORY, 2); else go_scene(SCENE_MAP);
		} break;
		case TEXT_DEFEAT: if (level == LEVEL_FIRST) go_text(TEXT_BRIEFING, level); else go_scene(SCENE_MAP); break;
		case TEXT_STORY:
			if (s->index == 1) go_text(TEXT_BRIEFING, level);
			else if (s->index < 5) go_text(TEXT_STORY, s->index + 1);
			else go_scene(SCENE_TITLE);
			break;
	}
}

// finish the current level
static void finish_level(void) {
	auto c = &state.campaign;
	if (state.game.result == 1) {
		if (within(c->level, 1, LEVEL_COUNT)) { c->owner[c->level - 1] = 1; c->open[c->level - 1] = 0; }
		const int next = state.world.next_level;
		if (within(next, 1, LEVEL_COUNT) && (c->owner[next - 1] != 1)) c->open[next - 1] = 1;
	}
	go_text(state.game.result == 1 ? TEXT_VICTORY : TEXT_DEFEAT, c->level);
}

// execute the function of a menu button
static void press_button(const int button) {
	auto s = &state.scene;
	s->pressed = 0;
	switch (s->current) {
		case SCENE_MENU:
			switch (button) {
				case 1: s->back = SCENE_GAME; go_scene(SCENE_SAVE); break;
				case 2: s->back = SCENE_GAME; go_scene(SCENE_LOAD); break;
				case 3:
					if ((state.campaign.level != LEVEL_FIRST) && (state.campaign.level <= LEVEL_COUNT)) go_scene(SCENE_MAP);
					else go_text(TEXT_BRIEFING, state.campaign.level);
					break;
				case 4: go_scene(SCENE_GAME); break;
				case 5: go_scene(SCENE_QUIT); break;
			}
			break;
		case SCENE_QUIT:
			if (button != 4) go_scene(SCENE_GAME);
			else if (state.net.duel) give_up(); else state.core.running = false;
			break;
		case SCENE_DUEL: go_scene(button == 1 ? SCENE_HOST : button == 2 ? SCENE_JOIN : SCENE_TITLE); break;
		case SCENE_HOST: if (button == 5) go_scene(SCENE_DUEL); else { host_duel(button - 1); go_scene(SCENE_WAIT); } break;
		case SCENE_JOIN:
			SDL_StopTextInput(state.video.window);
			if (button == 4) { join_duel(); go_scene(SCENE_WAIT); } else go_scene(SCENE_DUEL);
			break;
		case SCENE_WAIT: close_link(); go_scene(SCENE_DUEL); break;
		case SCENE_LOAD: if (button == 5) go_scene(s->back); else if (load_game(button - 1)) go_scene(SCENE_GAME); break;
		case SCENE_SAVE:
			if (button == 5) { go_scene(s->back); break; }
			s->edit = button - 1;
			SDL_StartTextInput(state.video.window);
			break;
	}
}

// finish editing the name of a save game
static void finish_edit(const bool save) {
	auto s = &state.scene;
	SDL_StopTextInput(state.video.window);
	if (save) {
		if (!s->names[s->edit][0]) SDL_strlcpy(s->names[s->edit], strf("Level %d", state.campaign.level), sizeof(s->names[0]));
		save_game(s->edit);
		go_scene(s->back);
	} else load_names();
	s->edit = -1;
}

// show the next line of a text screen
static void show_text(void) {
	auto s = &state.scene;
	const bool story = s->mode == TEXT_STORY; // the story keeps the original pace of one line per second
	if ((s->shown >= s->count) || (s->timer < (story ? TICK_RATE : TICK_RATE * 2 / 5))) return;
	s->timer = 0;
	while (!story && (s->shown < s->count - 1) && !s->lines[s->shown][strspn(s->lines[s->shown], " ")]) s->shown++; // empty lines take no time
	s->shown++;
}

// update the current scene
static void update_scene(void) {
	auto s = &state.scene;
	if (s->fading) {
		s->fade = clampi(s->fade + s->fading, 0, VIDEO_FADE);
		if ((s->fading < 0) && !s->fade) enter_scene();
		else if (s->fade == VIDEO_FADE) s->fading = 0;
		if (s->fading < 0) return;
	}
	s->timer++;
	if ((s->pressed > 0) && (s->timer >= TICK_RATE * 3 / 10)) { press_button(s->pressed); return; }
	switch (s->current) {
		case SCENE_LOGO: if (!s->fading && (s->timer > VIDEO_FADE + TICK_RATE * 3 / 2)) go_scene(SCENE_TITLE); break;
		case SCENE_TEXT: show_text(); break;
		case SCENE_MAP: if ((s->pressed < 0) && (s->timer >= TICK_RATE * 3)) { s->pressed = 0; go_text(TEXT_BRIEFING, state.campaign.level); } break;
		case SCENE_GAME:
			if (s->fading || state.net.duel) break;
			if (++state.game.step < maxi(state.game.speed * 2, 1)) break;
			state.game.step = 0;
			update_game();
			if (state.game.result) finish_level();
			break;
	}
}

// draw a text screen
static void draw_text_scene(void) {
	const auto s = &state.scene;
	static const struct { uint8_t sheet, palette, color, shadow; } styles[] = { {8, 8, 0xf8, 0x12}, {14, 13, 0xcb, 1}, {11, 11, 0x1b, 0x20}, {0, 0, 0xe9, 1} };
	auto style = &styles[(s->mode == TEXT_STORY) && (s->index == 1) ? TEXT_BRIEFING : s->mode];
	draw_sheet(style->sheet);
	set_palette(style->palette);
	for (int i = 0; i < s->shown; ++i) {
		textbox(2, 10 * i + 3, 320, 10 * i + 20, s->lines[i], style->shadow);
		textbox(1, 10 * i + 2, 319, 10 * i + 19, s->lines[i], style->color);
	}
}

// draw the campaign map
static void draw_map_scene(void) {
	static const uint8_t colors[30] = { 48,50,0,0,0, 107,107,108,109,110, 11,29,34,36,39, 11,118,196,198,200, 11,87,221,222,223, 11,11,88,91,106 };
	static const uint8_t blinks[7] = { 0, 1, 2, 3, 4, 3, 2 };
	const int blink = blinks[(state.time.tick / 11) % 7];
	draw_sheet(6);
	set_palette(6);
	for (int i = 0; i < LEVEL_COUNT; ++i) {
		auto r = &regions[i];
		const int color = colors[mini(state.campaign.owner[i], 5) * 5 + (state.campaign.open[i] ? blink : 0)];
		draw_color(r->x, r->y, (sprite_t){ 12, r->x1, r->y1, r->x2 - r->x1 + 2, r->y2 - r->y1 + 2 }, DRAW_MASK, 0xe9, color);
	}
	for (int i = 0; i < 3; ++i) rect(272, 148 + i * 15, 317, 160 + i * 15, state.campaign.difficulty == i ? 0xc9 : COL_BLACK);
	textbox(10, 180, 270, 199, "W[hle Dein n[chstes Ziel.", COL_BLACK);
	textbox(11, 180, 271, 199, "W[hle Dein n[chstes Ziel.", COL_WHITE);
	if (state.scene.pressed < 0) { // region is selected
		static const char *texts[] = { "Angriff auf die Pomayer", "Angriff auf das Volk von Wilet", "Angriff auf die Martohier", "Angriff auf das Volk von Wislan" };
		const char *str = texts[clampi(state.campaign.owner[state.campaign.level - 1] - 2, 0, 3)];
		bar(10, 70, 271, 91, 0);
		rect(10, 70, 270, 90, COL_WHITE);
		textbox(11, 70, 271, 90, str, 0xd1);
	}
}

// return the label of a menu button or nothing when the button does not exist
static const char *menu_label(const int i) {
	static const char *menu[5] = { "Spiel speichern", "Spiel laden", "Wiederhole Mission", "Zur^ck zum Spiel", "Spiel beenden" };
	static const char *menu_duel[5] = { [3] = "Zur^ck zum Spiel", [4] = "Aufgeben" }, *quit[5] = { [3] = "Ja", [4] = "Nein" };
	static const char *duel[5] = { [0] = "Duell er]ffnen", [1] = "Duell beitreten", [4] = "Zur^ck" }, *join[5] = { [3] = "Verbinden", [4] = "Zur^ck" };
	const auto s = &state.scene;
	switch (s->current) {
		case SCENE_QUIT: return quit[i];
		case SCENE_LOAD: case SCENE_SAVE: return i == 4 ? "Ende" : (s->edit == i) || s->names[i][0] ? s->names[i] : "Leer";
		case SCENE_DUEL: return duel[i];
		case SCENE_HOST: return i == 4 ? "Zur^ck" : i < NET_MAPS ? duel_map_name(i) : nullptr;
		case SCENE_JOIN: return join[i];
		case SCENE_WAIT: return i == 4 ? "Abbrechen" : nullptr;
		default: return state.net.duel ? menu_duel[i] : menu[i];
	}
}

// draw a centered text with a shadow in the menu
static void menu_text(const int y, const char *str) {
	textbox(9, y + 3, 309, y + 17, str, COL_BLACK);
	textbox(10, y + 2, 310, y + 16, str, COL_MENU);
}

// draw the blinking cursor behind a text
static void draw_caret(const int x, const int y) {
	if ((state.time.tick / 16) & 1) bar(x, y + 14, x + 6, y + 15, COL_MENU);
}

// draw a menu with five buttons
static void draw_menu_scene(void) {
	const auto s = &state.scene;
	draw_sheet(1);
	set_palette(1);
	if (s->current == SCENE_QUIT) menu_text(button_y[1], state.net.duel ? "Wollen Sie das Duell wirklich aufgeben?" : "Wollen Sie das Spiel wirklich beenden?");
	if (s->current == SCENE_HOST) menu_text(6, "Auf welcher Karte wird gek[mpft?");
	if (s->current == SCENE_WAIT) {
		menu_text(button_y[0], state.net.status);
		if (state.net.mode == LINK_LISTEN) for (int i = 0; i < 3; ++i) menu_text(button_y[1] + i * 15, state.net.local[i]);
	}
	if (s->current == SCENE_JOIN) {
		const int y = button_y[1], width = mini(text_width(state.net.address), 196);
		menu_text(button_y[0], "Adresse des Gegners:");
		bar(58, y, 262, y + 18, COL_BLACK);
		set_clip(60, 0, 260, VIDEO_HEIGHT); // the end of a long name is visible
		text(60 + width - text_width(state.net.address), y + 4, state.net.address, COL_MENU);
		set_clip(0, 0, VIDEO_WIDTH, VIDEO_HEIGHT);
		draw_caret(60 + width, y);
	}
	for (int i = 0; i < 5; ++i) {
		const int y = button_y[i];
		const char *label = menu_label(i);
		if (!label) continue;
		draw(108, y, (sprite_t){ 1, 108, s->pressed == i + 1 ? 142 : 114, 111, 18 }, DRAW_SOLID);
		if ((s->current == SCENE_SAVE) && (s->edit == i)) {
			bar(110, y + 2, 217, y + 16, COL_BLACK);
			text(112, y + 3, label, COL_MENU);
			draw_caret(112 + text_width(label), y);
			continue;
		}
		textbox(99, y + 3, 225, y + 17, label, COL_BLACK);
		textbox(100, y + 2, 226, y + 16, label, COL_MENU);
	}
}

// draw the options
static void draw_options_scene(void) {
	static const struct { const char *str; uint8_t y; } labels[] = { {"Texte", 9}, {"Sound", 42}, {"Musik", 76}, {"Scrollgeschwindigkeit", 108}, {"Spielgeschwindigkeit", 142} };
	static const int16_t knobs[6] = { 224, 235, 245, 256, 267, 276 };
	const bool active[3] = { state.game.texts, state.audio.sound_on, state.audio.music_on };
	const int values[3] = { state.audio.volume, 5 - state.game.scroll_speed, 5 - (state.net.duel ? state.net.speed : state.game.speed) };
	draw_sheet(13);
	set_palette(12);
	for (int i = 0; i < 5; ++i) { text(19, labels[i].y, labels[i].str, COL_BLACK); text(20, labels[i].y, labels[i].str, 0xe1); }
	for (int i = 0; i < 3; ++i) {
		const int y = 6 + 33 * i, slider = i == 0 ? 79 : i == 1 ? 113 : 146;
		rect(125, y, 151, y + 20, active[i] ? 0xe1 : 0);
		rect(170, y, 196, y + 20, active[i] ? 0 : 0xe1);
		draw(224, slider, (sprite_t){ 13, 224, 79, 62, 7 }, DRAW_SOLID);
		draw(knobs[clampi(values[i], 0, 5)], slider, (sprite_t){ 13, 224, 113, 8, 7 }, DRAW_SOLID);
	}

	// these switches are not part of the picture
	const char *names[2] = { "High-Res", "Kriegsnebel" };
	const bool on[2] = { state.video.scale > 1, state.world.fog };
	for (int i = 0; i < 2; ++i) {
		const int y = 6 + 33 * i;
		text(204, y + 3, names[i], COL_BLACK); text(205, y + 3, names[i], 0xe1);
		for (int k = 0; k < 2; ++k) {
			const int x = 266 + 25 * k;
			bar(x, y, x + 23, y + 21, COL_BLACK);
			rect(x, y, x + 22, y + 20, on[i] != k ? 0xe1 : 0);
			textbox(x, y, x + 23, y + 21, k ? "Aus" : "An", 0xe1);
		}
	}
}

// draw the title, the button for the duel is not part of the picture
static void draw_title_scene(void) {
	draw_sheet(2);
	set_palette(2);
	const char *str = "Duell";
	int x = 61 - text_width(str); // the letters are shown in double size
	rect(4, 117, 121, 141, 0xe2);
	for (; *str; ++str) {
		const int *g = glyph(*str);
		for (int v = 0; v < 22; ++v) for (int u = 0; u < g[2] * 2; ++u) {
			if (state.video.font[(g[1] + v / 2) * VIDEO_WIDTH + g[0] + u / 2]) pset(x + u, 119 + v, 0);
		}
		x += (g[2] - 1) * 2;
	}
}

// draw the current scene
static void draw_scene(void) {
	const int scale = state.video.scale;
	set_zoom(scale);
	switch (state.scene.current) {
		case SCENE_LOGO: // both halves are stored in different pictures
			draw(0, 0, (sprite_t){ 9, 0, 0, VIDEO_WIDTH, 100 }, DRAW_SOLID);
			draw(0, 100, (sprite_t){ 10, 0, 100, VIDEO_WIDTH, 100 }, DRAW_SOLID);
			set_palette(9);
			break;
		case SCENE_TITLE: draw_title_scene(); break;
		case SCENE_TEXT: draw_text_scene(); break;
		case SCENE_MAP: draw_map_scene(); break;
		case SCENE_GAME: draw_game(); set_palette(3); break;
		case SCENE_OPTIONS: draw_options_scene(); break;
		default: draw_menu_scene(); break;
	}
	for (int i = 0; i < VIDEO_WIDTH * VIDEO_HEIGHT * scale * scale; ++i) state.video.pixels[i] = state.video.palette[state.video.screen[i]];
	if ((state.scene.current != SCENE_LOGO) && (state.scene.current != SCENE_TEXT) && (state.scene.current != SCENE_GAME)) draw_cursor();
}


//==[[ Input Routines ]]================================================================================================

// press a button in the menu
static void push_button(const int button) {
	auto s = &state.scene;
	if (s->pressed || ((s->edit >= 0) && (s->current != SCENE_JOIN)) || !menu_label(button - 1)) return;
	s->pressed = button; s->timer = 0;
}

// press a button in the menu with the letter of its label
static void press_menu_key(const SDL_Keycode key) {
	const char *keys = state.scene.current == SCENE_QUIT ? "   jn" : state.net.duel ? "   za" : "slwzb";
	const char *pos = within(key, 'a', 'z') ? strchr(keys, (int)key) : nullptr;
	if (pos) push_button((int)(pos - keys) + 1);
}

// move the camera with the minimap
static void drag_minimap(void) {
	if (!state.input.left || !mouse_on_minimap() || state.game.dragging || (state.game.mode != MODE_SELECT)) return;
	set_camera((state.input.x - 11 - view_w() / 2) * TILE_W, (state.input.y - 8 - (view_h() + 1) / 2) * TILE_H);
}

// handle clicks inside the game
static void click_game(const bool right) {
	auto g = &state.game;
	if (mouse_in(274, 140, 295, 155)) { if (right) g->aims = !g->aims; else g->minimap = !g->minimap; return; }
	if (mouse_in(12, 10, 0x105, 187)) {
		if (right && (g->mode > MODE_SELECT)) { g->mode = MODE_SELECT; g->slot = 0; return; }
		if (!right && (g->mode == MODE_SELECT)) {
			if (mouse_on_minimap()) { drag_minimap(); return; }
			g->dragging = true;
			g->drag[0] = g->drag[2] = state.input.x; g->drag[1] = g->drag[3] = state.input.y;
		}
		if (!right || can_command()) click_field(right);
		return;
	}
	if (right) return;
	if (mouse_in(268, 154, 305, 173)) { go_scene(SCENE_OPTIONS); return; }
	if (mouse_in(268, 174, 305, 195)) { go_scene(SCENE_MENU); return; }
	const house_t *h = selected_house();
	for (int button = 1; button <= 5; ++button) {
		if (!mouse_in(274, 20 + 20 * button, 295, 35 + 20 * button)) continue;
		if (can_command()) switch (button) {
			case 1: command_stop(); break;
			case 2: command_storm(); break;
			case 3: command_shield(); break;
		}
		if (h && is_mine(h->side) && (h->state == HOUSE_DONE)) command_house(button);
	}
}

// handle clicks in the options
static void click_options(void) {
	bool *flags[3] = { &state.game.texts, &state.audio.sound_on, &state.audio.music_on };
	int *values[3] = { &state.audio.volume, &state.game.scroll_speed, &state.game.speed };
	for (int i = 0; i < 3; ++i) {
		const int y = 6 + 33 * i, slider = i == 0 ? 77 : i == 1 ? 111 : 144;
		if (mouse_in(125, y, 151, y + 20)) *flags[i] = true;
		if (mouse_in(170, y, 196, y + 20)) *flags[i] = false;
		if (state.net.duel && (i == 2)) break; // the speed belongs to the duel
		const int step = i == 0 ? 1 : -1; // the other values are delays
		if (mouse_in(200, slider, 224, slider + 11)) *values[i] = clampi(*values[i] - step, 0, 5);
		if (mouse_in(283, slider, 298, slider + 11)) *values[i] = clampi(*values[i] + step, 0, 5);
	}
	for (int i = 0; i < 2; ++i) {
		const int x = 266 + 25 * i;
		if (mouse_in(x, 6, x + 22, 26)) set_scale(i ? 1 : VIDEO_SCALE);
		if (mouse_in(x, 39, x + 22, 59) && !state.net.duel && (state.world.fog == (i == 1))) { state.game.fog = !i; start_fog(!i); } // the host decides in a duel
	}
	if (mouse_in(110, 172, 207, 192)) go_scene(SCENE_GAME);
}

// handle mouse clicks
static void mouse_click(const bool right) {
	auto s = &state.scene;
	if (s->fading < 0) return;
	switch (s->current) {
		case SCENE_LOGO: go_scene(SCENE_TITLE); break;
		case SCENE_TITLE:
			if (mouse_in(0, 0, 130, 36)) new_campaign();
			else if (mouse_in(0, 42, 130, 74)) { s->back = SCENE_TITLE; go_scene(SCENE_LOAD); }
			else if (mouse_in(0, 83, 130, 113)) state.core.running = false;
			else if (mouse_in(0, 118, 130, 142)) go_scene(SCENE_DUEL);
			break;
		case SCENE_TEXT: if (s->shown < s->count) s->shown = s->count; else finish_text(); break;
		case SCENE_MAP:
			if (s->pressed) break;
			for (int i = 0; i < 3; ++i) if (mouse_in(272, 148 + i * 15, 317, 160 + i * 15)) state.campaign.difficulty = i;
			for (int i = 0; i < LEVEL_COUNT; ++i) {
				const int x = regions[i].x, y = regions[i].y;
				if (!state.campaign.open[i] || !mouse_in(x + 5, y + 5, x + 30, y + 25)) continue;
				state.campaign.level = i + 1; s->pressed = -1; s->timer = 0;
				break;
			}
			break;
		case SCENE_GAME: click_game(right); break;
		case SCENE_OPTIONS: click_options(); break;
		default:
			for (int i = 0; i < 5; ++i) if (mouse_in(100, button_y[i], 220, button_y[i] + 17)) push_button(i + 1);
			break;
	}
}

// release the mouse button
static void mouse_release(void) {
	if (!state.game.dragging) return;
	state.game.dragging = false;
	if ((state.scene.current == SCENE_GAME) && (state.scene.fading >= 0)) select_box();
}

// handle typed words
static void type_cheat(const SDL_Keycode key) {
	if (state.net.duel) return;
	state.game.cheat = (int)(((uint32_t)state.game.cheat << 8) | (key & 255));
	if (state.game.cheat == (('s' << 24) | ('q' << 16) | ('l' << 8) | 'r')) {
		for (int x = 0; x < MAP_SIZE; ++x) for (int y = 0; y < MAP_SIZE; ++y) reveal(1, x, y);
	}
	if (state.game.cheat == (('c' << 24) | ('k' << 16) | ('g' << 8) | 'w')) state.players[0].milk = state.players[0].maxmilk;
	if (state.game.cheat == (('g' << 24) | ('o' << 16) | ('t' << 8) | 't')) { // the own units cannot be hurt
		state.game.god = !state.game.god;
		message(state.game.god ? "Unverwundbar: an" : "Unverwundbar: aus");
	}
}

// handle keys inside the game
static void press_game_key(const SDL_KeyboardEvent *key) {
	auto g = &state.game;
	const int number = key->scancode == SDL_SCANCODE_0 ? 0 : within(key->scancode, SDL_SCANCODE_1, SDL_SCANCODE_9) ? (int)(key->scancode - SDL_SCANCODE_1) + 1 : -1;
	if (number >= 0) { if (key->mod & SDL_KMOD_SHIFT) store_group(number); else recall_group(number); return; }
	type_cheat(key->key);
	switch (key->key) {
		case SDLK_ESCAPE: go_scene(SCENE_MENU); break;
		case SDLK_S: command_stop(); break;
		case SDLK_C: command_storm(); break;
		case SDLK_M: g->minimap = !g->minimap; break;
		case SDLK_Z: g->aims = !g->aims; break;
		case SDLK_F1: state.audio.music_on = true; break;
		case SDLK_F2: state.audio.music_on = false; break;
		case SDLK_F3: state.audio.volume = maxi(state.audio.volume - 1, 0); break;
		case SDLK_F4: state.audio.volume = mini(state.audio.volume + 1, 5); break;
		case SDLK_MINUS: g->scroll_speed = mini(g->scroll_speed + 1, 5); break;
		case SDLK_EQUALS: case SDLK_PLUS: g->scroll_speed = maxi(g->scroll_speed - 1, 0); break;
		case SDLK_KP_MINUS: if (!state.net.duel) g->speed = mini(g->speed + 1, 5); break;
		case SDLK_KP_PLUS: if (!state.net.duel) g->speed = maxi(g->speed - 1, 0); break;
	}
}

// add characters to the address or the name of a save game
static void type_text(const char *str) {
	if (state.scene.edit < 0) return;
	if (state.scene.current == SCENE_JOIN) {
		char *address = state.net.address;
		for (; *str; ++str) {
			const size_t length = strlen(address);
			if ((!SDL_isalnum((uint8_t)*str) && !strchr(".-:", *str)) || (length >= sizeof(state.net.address) - 1)) continue;
			address[length] = *str; address[length + 1] = 0;
		}
		return;
	}
	char *name = state.scene.names[state.scene.edit];
	for (; *str; ++str) {
		const char c = *str;
		const size_t length = strlen(name);
		const bool valid = (c == ' ') || within(c, '0', ':') || within(c, 'A', 'Z') || within(c, 'a', 'z');
		if (!valid || (length >= SAVE_NAME - 1) || (text_width(name) > 92)) continue;
		name[length] = c; name[length + 1] = 0;
	}
}

// handle keys
static void press_key(const SDL_KeyboardEvent *key) {
	auto s = &state.scene;
	const bool enter = (key->key == SDLK_RETURN) || (key->key == SDLK_KP_ENTER), escape = key->key == SDLK_ESCAPE;
	if ((key->key == SDLK_F11) || (enter && (key->mod & SDL_KMOD_ALT))) {
		SDL_SetWindowFullscreen(state.video.window, !(SDL_GetWindowFlags(state.video.window) & SDL_WINDOW_FULLSCREEN));
		return;
	}
	if (s->fading < 0) return;
	if (s->current == SCENE_JOIN) { // enter the address
		char *address = state.net.address;
		const size_t length = strlen(address);
		if (enter && length) push_button(4);
		if (escape) push_button(5);
		if ((key->key == SDLK_BACKSPACE) && length) address[length - 1] = 0;
		if ((key->key == SDLK_V) && (key->mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI))) {
			char *str = SDL_GetClipboardText();
			if (str) type_text(str);
			SDL_free(str);
		}
		return;
	}
	if (s->edit >= 0) { // enter the name for a save game
		char *name = s->names[s->edit];
		const size_t length = strlen(name);
		if (enter || escape) finish_edit(enter);
		else if ((key->key == SDLK_BACKSPACE) && length) name[length - 1] = 0;
		return;
	}
	switch (s->current) {
		case SCENE_LOGO: go_scene(SCENE_TITLE); break;
		case SCENE_TITLE:
			if (key->key == SDLK_N) new_campaign();
			if (key->key == SDLK_D) go_scene(SCENE_DUEL);
			if (key->key == SDLK_L) { s->back = SCENE_TITLE; go_scene(SCENE_LOAD); }
			if (escape || (key->key == SDLK_E)) state.core.running = false;
			break;
		case SCENE_TEXT: if (escape || (s->shown >= s->count)) finish_text(); else s->shown = s->count; break;
		case SCENE_GAME: press_game_key(key); break;
		case SCENE_MENU: case SCENE_QUIT: if (escape) go_scene(SCENE_GAME); else press_menu_key(key->key); break;
		case SCENE_OPTIONS: if (escape) go_scene(SCENE_GAME); break;
		case SCENE_LOAD: case SCENE_SAVE: if (escape) go_scene(s->back); break;
		case SCENE_DUEL: case SCENE_HOST: case SCENE_WAIT: if (escape) push_button(5); break;
	}
}

// update the position of the mouse
static void move_mouse(SDL_Event *event) {
	auto in = &state.input;
	const float scale = (float)VIDEO_HEIGHT / VIDEO_ASPECT;
	const bool motion = event->type == SDL_EVENT_MOUSE_MOTION;
	SDL_ConvertEventToRenderCoordinates(state.video.renderer, event);
	if (!SDL_GetWindowRelativeMouseMode(state.video.window)) {
		in->fx = motion ? event->motion.x : event->button.x;
		in->fy = (motion ? event->motion.y : event->button.y) * scale;
	} else if (motion) { in->fx += event->motion.xrel; in->fy += event->motion.yrel * scale; }
	in->fx = SDL_clamp(in->fx, 0.0f, VIDEO_WIDTH - 1.0f);
	in->fy = SDL_clamp(in->fy, 0.0f, VIDEO_HEIGHT - 1.0f);
	in->x = (int)in->fx; in->y = (int)in->fy;
	in->inside = true;
	if (state.game.dragging) { state.game.drag[2] = clampi(state.input.x, 11, 266); state.game.drag[3] = clampi(state.input.y, 8, 189); }
	else if (state.scene.current == SCENE_GAME) drag_minimap();
}


//==[[ Main Routines ]]=================================================================================================

// update all timers
static void update_ticks(void) {
	const uint64_t now = SDL_GetTicks(), limit = state.net.duel ? TICK_LIMIT * 20 : TICK_LIMIT; // do not lose time in a duel
	const uint64_t elapsed = SDL_min(now - state.time.last, limit);
	if (is_paused()) { state.time.last = now; return; }
	state.time.accu = SDL_min(state.time.accu + elapsed, limit);
	if ((state.scene.current == SCENE_GAME) && !state.scene.fading) update_scroll(elapsed / 1000.0f);
	state.time.last = now;
	while ((state.time.accu >= TICK_TIME) && state.core.running) {
		const bool quiet = (state.scene.current == SCENE_GAME) && !state.scene.fading && !state.net.duel;
		update_scene();
		update_duel();
		if (!quiet || !state.game.step) state.video.dirty = true; // the map only changes with a step of the game
		state.time.tick++;
		state.time.accu -= TICK_TIME;
	}
}

// catch the mouse while playing (the system cursor is locked and hidden), all menus release it
static void update_mouse(void) {
	const bool grab = (state.scene.current == SCENE_GAME) && (state.scene.fading >= 0) && state.core.focus;
	if (SDL_GetWindowRelativeMouseMode(state.video.window) == grab) return;
	if (!SDL_SetWindowRelativeMouseMode(state.video.window, grab)) return;
	if (grab) { state.input.inside = true; return; }
	if (!state.core.focus) return;
	float x, y; // the system cursor continues at the position of our own cursor
	if (SDL_RenderCoordinatesToWindow(state.video.renderer, state.input.fx, state.input.fy * VIDEO_ASPECT / VIDEO_HEIGHT, &x, &y)) SDL_WarpMouseInWindow(state.video.window, x, y);
}

// update audio stream
static void update_audio(void) {
	if (!state.audio.stream || is_paused()) return;
	while (SDL_GetAudioStreamQueued(state.audio.stream) < AUDIO_QUEUE) {
		int16_t buffer[AUDIO_BUFFER];
		mix_audio(buffer, AUDIO_BUFFER);
		if (!SDL_PutAudioStreamData(state.audio.stream, buffer, sizeof(buffer))) fail("SDL_PutAudioStreamData() error: %s", SDL_GetError());
	}
}

// update the video screen
static void update_video(void) {
	const SDL_WindowFlags hidden = SDL_WINDOW_OCCLUDED | SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN;
	if ((state.net.mode != LINK_OFF) && (SDL_GetWindowFlags(state.video.window) & hidden)) { SDL_Delay(5); return; } // waiting for the display would slow down the duel
	if (!state.video.dirty) { SDL_Delay(5); return; } // the last picture is still valid
	state.video.dirty = false;
	const uint8_t light = is_paused() ? 127 : 255;
	SDL_SetTextureColorMod(state.video.texture, light, light, light);
	draw_scene();
	if (!SDL_UpdateTexture(state.video.texture, nullptr, state.video.pixels, VIDEO_WIDTH * state.video.scale * sizeof(uint32_t))) fail("SDL_UpdateTexture() error: %s", SDL_GetError());
	if (!SDL_RenderClear(state.video.renderer)) fail("SDL_RenderClear() error: %s", SDL_GetError());
	if (!SDL_RenderTexture(state.video.renderer, state.video.texture, nullptr, nullptr)) fail("SDL_RenderTexture() error: %s", SDL_GetError());
	if (!SDL_RenderPresent(state.video.renderer)) fail("SDL_RenderPresent() error: %s", SDL_GetError());
}

// locate the original game files, an explicit path wins
static void find_assets(const char *path) {
	if (path) { SDL_strlcpy(state.core.path, path, sizeof(state.core.path)); return; }
	const char *base = SDL_GetBasePath();
	char pref[1024];
	const char *roots[] = { ".", "data", base, pref_file(pref, sizeof(pref), "") ? pref : nullptr }; // searched in this order
	bool found = false;
	for (int i = 0; i < (int)SDL_arraysize(roots) && !found; i++) {
		if (!roots[i]) continue;
		SDL_strlcpy(state.core.path, roots[i], sizeof(state.core.path));
		found = SDL_GetPathInfo(strf("%s/GRAF.DAT", roots[i]), nullptr);
	}
	if (!found) fail("Could not find GRAF.DAT in the current directory, ./data, next to the program or in the preferences directory");
}

// load all files and set the default values
static void init_game(const char *path) {
	find_assets(path);
	set_scale(1);
	opl_init();
	load_graphics();
	load_sounds();
	state.assets.text = (char *)load_file("GRAF/LEVEL.INI", 1, &state.assets.text_size);
	state.assets.map = (char *)load_file("GRAF/LEVEL.DAT", 1, &state.assets.map_size);
	state.audio.sound_on = state.audio.music_on = true;
	state.audio.volume = 4;
	state.game.texts = state.game.fog = true;
	state.game.speed = 2; state.game.scroll_speed = 0;
	state.game.select.side = 2;
	state.campaign.difficulty = 0;
	state.campaign.level = LEVEL_FIRST;
	state.input.x = state.input.fx = VIDEO_WIDTH / 2; state.input.y = state.input.fy = VIDEO_HEIGHT / 2;
	state.scene.next = SCENE_LOGO;
	enter_scene();
}

// initialize the whole engine
SDL_AppResult SDL_AppInit(void **appstate, int argc, char **argv) {
	(void)appstate;

	// core system
	memset(&state, 0, sizeof(state));
	state.core.running = state.core.focus = true;
	if (setjmp(state.core.error)) return SDL_APP_FAILURE;
	if (!SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_EVENTS)) fail("SDL_Init() error: %s", SDL_GetError());

	// determine best window resolution for this computer
	const SDL_DisplayMode *dm = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
	int w = VIDEO_WIDTH, h = VIDEO_ASPECT;
	if (dm) {
		const int factor = maxi(mini((dm->w * WINDOW_SCALE) / VIDEO_WIDTH, (dm->h * WINDOW_SCALE) / VIDEO_ASPECT), 1);
		w *= factor; h *= factor;
	}

	// initialize the video system
	if (!(state.video.window = SDL_CreateWindow(WINDOW_TITLE, w, h, SDL_WINDOW_RESIZABLE))) fail("SDL_CreateWindow() error: %s", SDL_GetError());
	if (!(state.video.renderer = SDL_CreateRenderer(state.video.window, nullptr))) fail("SDL_CreateRenderer() error: %s", SDL_GetError());
	if (!SDL_SetRenderVSync(state.video.renderer, 1)) fail("SDL_SetRenderVSync() error: %s", SDL_GetError());
	if (!SDL_SetRenderLogicalPresentation(state.video.renderer, VIDEO_WIDTH, VIDEO_ASPECT, SDL_LOGICAL_PRESENTATION_LETTERBOX)) fail("SDL_SetRenderLogicalPresentation() error: %s", SDL_GetError());
	SDL_HideCursor();

	// initialize audio system
	const SDL_AudioSpec have = { .format = SDL_AUDIO_S16, .freq = AUDIO_RATE, .channels = 1 };
	if (!(state.audio.device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr))) fail("SDL_OpenAudioDevice() error: %s", SDL_GetError());
	if (!(state.audio.stream = SDL_CreateAudioStream(&have, nullptr))) fail("SDL_CreateAudioStream() error: %s", SDL_GetError());
	if (!SDL_BindAudioStream(state.audio.device, state.audio.stream)) fail("SDL_BindAudioStream() error: %s", SDL_GetError());

	// load the game, save the time and continue
	init_game(argc > 1 ? argv[1] : nullptr);
	load_settings();
	state.time.last = SDL_GetTicks();
	return SDL_APP_CONTINUE;
}

// shutdown the whole engine
void SDL_AppQuit(void *appstate, SDL_AppResult result) {
	(void)appstate;
	if ((result == SDL_APP_FAILURE) && state.core.message[0]) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Error!", state.core.message, state.video.window);
	quit_link();
	save_settings();
	if (state.audio.stream) SDL_DestroyAudioStream(state.audio.stream);
	if (state.audio.device) SDL_CloseAudioDevice(state.audio.device);
	if (state.video.texture) SDL_DestroyTexture(state.video.texture);
	if (state.video.renderer) SDL_DestroyRenderer(state.video.renderer);
	if (state.video.window) SDL_DestroyWindow(state.video.window);
	SDL_Quit();
}

// handle all SDL events
SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event) {
	(void)appstate;
	state.video.dirty = true;
	if (setjmp(state.core.error)) return SDL_APP_FAILURE;
	switch (event->type) {
		case SDL_EVENT_QUIT:
			return SDL_APP_SUCCESS;
		case SDL_EVENT_WINDOW_FOCUS_LOST:
			state.core.focus = false;
			state.input.inside = false; // do not scroll
			break;
		case SDL_EVENT_WINDOW_FOCUS_GAINED:
			state.core.focus = true;
			break;
		case SDL_EVENT_WINDOW_MOUSE_LEAVE:
			state.input.inside = false;
			break;
		case SDL_EVENT_KEY_DOWN:
			if (!event->key.repeat || (event->key.key == SDLK_BACKSPACE)) press_key(&event->key);
			break;
		case SDL_EVENT_TEXT_INPUT:
			type_text(event->text.text);
			break;
		case SDL_EVENT_MOUSE_MOTION:
			move_mouse(event);
			break;
		case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
			const bool left = event->button.button == SDL_BUTTON_LEFT, right = event->button.button == SDL_BUTTON_RIGHT;
			move_mouse(event);
			if (left) state.input.left = event->button.down;
			if (right) state.input.right = event->button.down;
			if (event->button.down && (left || right)) mouse_click(right);
			if (!event->button.down && left) mouse_release();
		} break;
	}
	return SDL_APP_CONTINUE;
}

// handle a single frame
SDL_AppResult SDL_AppIterate(void *appstate) {
	(void)appstate;
	if (state.core.message[0]) return SDL_APP_FAILURE;
	if (!state.core.running) return SDL_APP_SUCCESS;
	if (setjmp(state.core.error)) return SDL_APP_FAILURE;
	update_link();
	update_ticks();
	update_mouse();
	update_audio();
	update_video();
	return SDL_APP_CONTINUE;
}
