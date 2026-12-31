// the reasons why something cannot be built or trained, prompts and texts which replace the voice
#include "test.h"
static bool told(int table, int entry) { return !strcmp(state.game.message, localized(table, entry, "?")); }
static void quiet(void) { state.game.message[0] = 0; state.game.message_ticks = 0; }
// the first place with this problem
static bool spot(int type, int worker, int problem, int *px, int *py) {
	const int size = info(type)->size;
	for (int y = 0; y < state.game.height; y++) for (int x = 0; x < state.game.width; x++) {
		if (problem != SITE_OUTSIDE && (x + size > state.game.width || y + size > state.game.height)) continue;
		if (check_site(type, x, y, worker) == problem) { *px = x; *py = y; return true; }
	}
	return false;
}
static int count_near(int type, int worker, int kind, int range) { // places which are allowed although something is too close
	int n = 0; auto g = &state.game; const int size = info(type)->size;
	for (int y = 0; y < g->height; y++) for (int x = 0; x < g->width; x++) if (can_build(type, x, y, worker)) for (int i = 0; i < g->units; i++) {
		const unit_t *u = &g->unit[i]; if (!u->used || u->type != kind) continue;
		const int dx = SDL_max(u->x - (x + size), x - (u->x + 3)), dy = SDL_max(u->y - (y + size), y - (u->y + 3));
		n += SDL_max(dx, dy) < range;
	}
	return n;
}

int main(int argc, char **argv) {
	(void)argc;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.fog = 0; state.settings.tips = 0; state.settings.speech = 1; state.sound.mute = false;
	auto g = &state.game;
	state.mission = 3; start_map(mission_map(0), 0); set_screen(SCREEN_GAME); g->dialog = 0; state.ui.fade = FADE_TICKS;
	for (int i = 0; i < PLAYERS; i++) g->computer[i].active = false;
	g->cheats |= CHEAT_NEVER;
	int w = -1; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == g->player && is_worker(g->unit[i].type)) w = i;
	if (w < 0) for (int i = 0; i < g->units && w < 0; i++) if (g->unit[i].used && g->unit[i].owner == g->player && !is_building(g->unit[i].type) && !is_naval(g->unit[i].type)) w = add_unit(2, g->player, g->unit[i].x, g->unit[i].y);
	CHECK(w >= 0);
	int x, y;
	CHECK(spot(UNIT_FARM, w, SITE_UNKNOWN, &x, &y)); quiet(); tell_site(SITE_UNKNOWN); CHECK(told(STR_UNITS, 393));
	memset(g->explored, 1, sizeof(g->explored)); CHECK(!spot(UNIT_FARM, w, SITE_UNKNOWN, &x, &y));
	CHECK(check_site(UNIT_FARM, g->width - 1, 5, w) == SITE_OUTSIDE && check_site(UNIT_FARM, -1, 5, w) == SITE_OUTSIDE);
	CHECK(spot(UNIT_FARM, w, SITE_BLOCKED, &x, &y) && spot(UNIT_FARM, w, SITE_FINE, &x, &y) && !spot(UNIT_FARM, w, SITE_MINE, &x, &y));
	CHECK(spot(UNIT_HALL, w, SITE_MINE, &x, &y) && !count_near(UNIT_HALL, w, UNIT_MINE, 3));
	CHECK(spot(UNIT_SHIPYARD, w, SITE_INLAND, &x, &y));
	CHECK(spot(UNIT_PLATFORM, w, SITE_NO_PATCH, &x, &y));
	// oil next to a coast
	CHECK(spot(UNIT_SHIPYARD, w, SITE_FINE, &x, &y));
	int px = -1, py = -1;
	for (int v = y - 6; v < y + 7 && px < 0; v++) for (int u = x - 6; u < x + 7 && px < 0; u++) {
		const int dx = SDL_max(u - (x + 3), x - (u + 3)), dy = SDL_max(v - (y + 3), y - (v + 3));
		if (on_map(u, v) && on_map(u + 2, v + 2) && SDL_max(dx, dy) >= 0 && SDL_max(dx, dy) < 4) { px = u; py = v; }
	}
	const int patch = add_unit(UNIT_PATCH, NEUTRAL, px, py);
	CHECK(check_site(UNIT_SHIPYARD, x, y, w) == SITE_OIL && check_site(UNIT_REFINERY, x, y, w) == SITE_OIL && check_site(UNIT_FOUNDRY, x, y, w) == SITE_FINE);
	CHECK(!count_near(UNIT_SHIPYARD, w, UNIT_PATCH, 4)); remove_unit(patch); CHECK(can_build(UNIT_SHIPYARD, x, y, w));

	// with the mouse: the prompt and the reason
	g->gold[g->player] = g->lumber[g->player] = g->oil[g->player] = 20000;
	CHECK(spot(UNIT_HALL, w, SITE_MINE, &x, &y));
	g->cam_x = clampi(x * TILE - 200, 0, g->width * TILE - VIEW_W); g->cam_y = clampi(y * TILE - 200, 0, g->height * TILE - VIEW_H);
	g->selected = 1; g->select[0] = w; quiet(); g->place = UNIT_HALL; mouse(300, 200); shot("place.ppm");
	bool found = false;
	for (int sy = VIEW_Y + 8; sy < VIEW_Y + VIEW_H && !found; sy += 16) for (int sx = VIEW_X + 8; sx < VIEW_X + VIEW_W && !found; sx += 16) {
		int u = (sx - VIEW_X + g->cam_x) / TILE, v = (sy - VIEW_Y + g->cam_y) / TILE; place_position(UNIT_HALL, &u, &v);
		if (check_site(UNIT_HALL, u, v, w) == SITE_MINE) { click(sx, sy); found = true; }
	}
	CHECK(found && told(STR_UNITS, 395) && g->place == UNIT_HALL); shot("mine.ppm");
	g->place = 0; quiet(); g->targeting = COMMAND_MOVE; shot("target.ppm"); g->targeting = 0;

	// a blocked exit: the unit is lost, the money comes back
	CHECK(spot(UNIT_BARRACKS, w, SITE_FINE, &x, &y));
	const int house = add_unit(UNIT_BARRACKS, g->player, x, y);
	for (int k = 0; k < 6; k++) add_unit(UNIT_FARM, g->player, 0, 0);
	uint16_t *kept = SDL_malloc(sizeof(g->occupied)); memcpy(kept, g->occupied, sizeof(g->occupied));
	const int gold = g->gold[g->player];
	train_unit(house, 0); CHECK(g->gold[g->player] == gold - info(0)->gold);
	for (int i = 0; i < g->width * g->height; i++) if (!g->occupied[i]) g->occupied[i] = (uint16_t)(house + 1);
	g->unit[house].timer = train_ticks(info(0)); quiet(); update_building(house);
	CHECK(told(STR_MESSAGES, 64) && !g->unit[house].train && g->gold[g->player] == gold);
	memcpy(g->occupied, kept, sizeof(g->occupied)); SDL_free(kept);
	// with a voice there is no text
	train_unit(house, 0); g->unit[house].timer = train_ticks(info(0)); quiet(); update_building(house); CHECK(!g->unit[house].train && !g->message[0]);
	state.settings.speech = 0;
	train_unit(house, 0); g->unit[house].timer = train_ticks(info(0)); quiet(); update_building(house); CHECK(told(STR_MESSAGES, 72));
	quiet(); sound_work_done(); CHECK(told(STR_MESSAGES, 73));
	g->cam_x = g->cam_y = 0; memset(g->visible, 0, sizeof(g->visible)); g->tick = 100000; state.sound.help = 0;
	const unit_t enemy = { .used = true, .owner = 5, .x = 40, .y = 40 };
	quiet(); sound_help(&enemy, &g->unit[w]); CHECK(told(STR_MESSAGES, 74));
	quiet(); sound_help(&enemy, &g->unit[house]); CHECK(!g->message[0]); state.sound.help = 0;
	sound_help(&enemy, &g->unit[house]); CHECK(told(STR_MESSAGES, 75));
	quiet(); sound_death(&g->unit[house]); CHECK(told(STR_MESSAGES, 76));
	state.settings.speech = 1; state.sound.help = 0; quiet(); sound_help(&enemy, &g->unit[house]); CHECK(!g->message[0] && state.sound.last == SFX_HELP + 2);

	// goods without a depot
	const unit_t old = g->unit[w];
	for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == g->player && (is_hall(g->unit[i].type) || is_mill(g->unit[i].type))) remove_unit(i);
	g->unit[w] = old; g->unit[w].carry = CARRY_GOLD; g->selected = 1; g->select[0] = w; g->page = 0; quiet(); update_commands();
	int slot = -1; for (int k = 0; k < COMMANDS_MAX; k++) if (state.ui.command[k].command == COMMAND_RETURN) slot = k;
	CHECK(slot >= 0); if (slot >= 0) run_command(slot);
	CHECK(told(STR_UNITS, 384));

	// the limit is shared
	int players = 0; bool owns[NET_PLAYERS] = {}; for (int i = 0; i < g->units; i++) if (g->unit[i].used && !g->unit[i].dying && g->unit[i].owner < NET_PLAYERS && !owns[g->unit[i].owner]) { owns[g->unit[i].owner] = true; players++; }
	CHECK(!is_full(g->player));
	for (int n = 0; n < UNIT_LIMIT && !is_full(g->player); n++) add_unit(UNIT_GRYPHON, g->player, 10, 10);
	int own = 0; for (int i = 0; i < g->units; i++) own += g->unit[i].used && !g->unit[i].dying && g->unit[i].owner == g->player;
	CHECK(is_full(g->player) && own == UNIT_LIMIT / players);
	const int before = g->gold[g->player]; g->unit[house].train = 1; g->unit[house].timer = train_ticks(info(0)); quiet(); update_building(house);
	CHECK(told(STR_MESSAGES, 65) && g->gold[g->player] == before + info(0)->gold);
	CHECK(spot(UNIT_FARM, w, SITE_FINE, &x, &y)); occupy(w, false); g->unit[w].x = (int16_t)x; g->unit[w].y = (int16_t)y; g->unit[w].build = UNIT_FARM; set_order(&g->unit[w], ORDER_BUILD, x, y, -1);
	quiet(); follow_build(w); CHECK(told(STR_MESSAGES, 66) && !g->unit[w].hidden && g->gold[g->player] == before + info(0)->gold);
	printf("failed %d\n", failed);
	return failed != 0;
}
