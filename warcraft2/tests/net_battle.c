#include <SDL3/SDL.h>
#define SDL_ShowSimpleMessageBox(flags, title, text, window) printf("box: %s\n", text)
#define main unused_main
#include "engine.c"
#undef main
// usage: nt data host|join map players race ticks [quit-at|desync-at]
static int own(int type_class) { auto g = &state.game; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == g->player && !g->unit[i].hidden && (type_class == 0 ? is_worker(g->unit[i].type) : is_hall(g->unit[i].type))) return i; return -1; }
static void select_one(int i) { state.game.selected = 1; state.game.select[0] = i; }
static int fights, boom;
static void battle(void) {
	update_game(); auto g = &state.game; static int last;
	if (!state.net.started || g->tick == last) return;
	last = g->tick;
	if (g->tick == 40) {
		for (int i = 0; i < g->units; i++) if (g->unit[i].used) remove_unit(i);
		g->units = 0; memset(g->occupied, 0, sizeof(g->occupied));
		static const int T[] = { 4, 5, 42, 43, 0, 9, 51, 49, 4, 5, 8, 1 };
		const int cx = g->width / 2, cy = g->height / 2; printf("map %d\n", g->width);
		for (int y = cy - 14; y < cy + 14; y++) for (int x = cx - 14; x < cx + 14; x++) { g->map[y * g->width + x] = TILE_GRASS; g->look[y * g->width + x] = (uint16_t)tile_mega(TILE_GRASS); }
		for (int p = 0; p < 4; p++) for (int k = 0; k < 12; k++) { const int u = add_unit(T[k], p, cx - 12 + 2 * k, cy - 9 + 5 * p); if (u >= 0 && k >= 8 && k < 10) order_unit(u, COMMAND_GROUND, cx, cy, -1); }
	}
	for (int i = 0; i < MISSILES_MAX; i++) if (g->missile[i].used && g->missile[i].splash) boom++;
	for (int i = 0; i < EFFECTS_MAX; i++) if (g->effect[i].used && g->effect[i].power) fights++;
	if (g->tick % 50 == 0) { int n = 0; for (int i = 0; i < g->units; i++) n += g->unit[i].used; printf("tick %d units %d boom %d breath %d hash %016llx\n", g->tick, n, boom, fights, (unsigned long long)game_hash()); }
}
int main(int argc, char **argv) {
	setvbuf(stdout, nullptr, _IOLBF, 0);
	state.core.running = true;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0; state.settings.speed = 1000 > 10 ? 10 : 6;
	const bool host = !strcmp(argv[2], "host");
	const int ticks = atoi(argv[6]), quit = argc > 7 ? atoi(argv[7]) : 0, desync = argc > 8 ? atoi(argv[8]) : 0;
	net_open(host ? nullptr : "127.0.0.1", argv[3], atoi(argv[4]), 6199, atoi(argv[5]));
	auto g = &state.game;
	int step = 0, printed = 0;
	const uint64_t start = SDL_GetTicks();
	while (SDL_GetTicks() - start < 60000) {
		battle(); battle();
		if (!state.net.active) { printf("ended at tick %d\n", g->tick); return 0; }
		if (!state.net.started) { SDL_Delay(2); continue; }
		if (g->tick >= ticks) break;
		if (quit && g->tick >= quit) { printf("quit\n"); net_close(); return 0; }
		if (desync && g->tick >= desync) g->gold[0] += 1;
		if (step == 0 && g->tick > 30) { // found a town hall
			const int w = own(0);
			const int type = 74 + g->race;
			for (int r = 2; r < 12 && step == 0 && w >= 0; r++) for (int y = g->unit[w].y - r; y <= g->unit[w].y + r && step == 0; y++) for (int x = g->unit[w].x - r; x <= g->unit[w].x + r && step == 0; x++) if (can_build(type, x, y, w)) {
				issue((action_t){ .kind = DO_BUILD, .arg = (uint8_t)type, .count = 1, .unit = { (uint16_t)w }, .x = (int16_t)x, .y = (int16_t)y }); step = 1;
			}
		}
		const int hall = own(1);
		if (step == 1 && hall >= 0 && !g->unit[hall].built) { select_one(hall); issue_selected(DO_TRAIN, UNIT_PEASANT + g->race, 0, 0, -1); step = 2; }
		if (step == 2 && g->tick % 600 == 0) { const int w = own(0); if (w >= 0) { select_one(w); give_order(COMMAND_MOVE, (g->unit[w].x + 3) * TILE, g->unit[w].y * TILE, -1); } }
		if (g->tick / 600 > printed) { printed = g->tick / 600; }
		SDL_Delay(1);
	}
	int halls = 0, mine = 0; for (int i = 0; i < g->units; i++) if (g->unit[i].used && is_hall(g->unit[i].type)) halls++;
	for (int i = 0; i < g->units; i++) mine += g->unit[i].used && g->unit[i].owner == g->player;
	printf("end tick %d slot %d step %d halls %d own %d dialog %d\n", g->tick, g->player, step, halls, mine, g->dialog);
	for (int k = 0; k < 60; k++) { update_game(); SDL_Delay(5); }
	net_close();
}
