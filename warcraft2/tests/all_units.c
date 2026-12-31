#define main unused_main
#include "engine.c"
static int distance(int x, int y, int l, int t, int s) { return square_distance(x, y, 1, l, t, s); }
#undef main
static void save(const char *name, int x, int y) {
	auto g = &state.game;
	g->cam_x = SDL_clamp(x * TILE - 224, 0, g->width * TILE - VIEW_W); g->cam_y = SDL_clamp(y * TILE - 224, 0, g->height * TILE - VIEW_H);
	memset(g->visible, 1, sizeof(g->visible)); memset(g->explored, 1, sizeof(g->explored));
	draw_screen();
	FILE *f = fopen(name, "wb"); fprintf(f, "P6 640 480 255\n");
	for (int k = 0; k < VIDEO_WIDTH * VIDEO_HEIGHT; k++) { const uint32_t c = state.video.palette[state.video.screen[k]]; fputc(c >> 24, f); fputc(c >> 16, f); fputc(c >> 8, f); }
	fclose(f);
}
#define CHECK(x) do { if (!(x)) { failed++; printf("FAIL line %d\n", __LINE__); } } while (0)
static int find(int type) { for (int i = 0; i < state.game.units; i++) if (state.game.unit[i].used && state.game.unit[i].type == type) return i; return -1; }
int main(int argc, char **argv) {
	state.core.running = true;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0;
	auto g = &state.game;
	int failed = 0;
	state.mission = 13; start_map(mission_map(0), 0); set_screen(SCREEN_GAME);
	const blob_t f = res(ARC_MAIN, mission_map(0)), units = pud_chunk(f, "UNIT");
	int on_map_count = 0, loaded = 0;
	for (size_t p = 0; p + 8 <= units.size; p += 8) { const int t = rd8(units, p + 4); if (t != 94 && t != 95) on_map_count++; }
	for (int i = 0; i < g->units; i++) loaded += g->unit[i].used;
	printf("units on the map %d, loaded %d\n", on_map_count, loaded); CHECK(on_map_count == loaded);
	save("un0.ppm", g->unit[find(28)].x, g->unit[find(28)].y);
	const int types[] = { 56, 43, 101, 97, 91 };
	for (int k = 0; k < 5; k++) { const int i = find(types[k]); if (i < 0) continue; char n[16]; snprintf(n, sizeof(n), "un%d.ppm", k + 1); save(n, g->unit[i].x, g->unit[i].y); }
	// boarding and unloading at a coast
	int tr = find(28), bx = 0, by = 0, lx = 0, ly = 0;
	int water = 0, reachable = 0; // how many places at the coast can be used
	for (int y = 1; y < g->height - 1; y++) for (int x = 1; x < g->width - 1; x++) {
		if (!is_water(x, y)) continue;
		bool coast = false; for (int v = -1; v <= 1; v++) for (int u = -1; u <= 1; u++) coast |= on_map(x+u, y+v) && !is_water(x+u, y+v);
		if (!coast) continue;
		water++;
		bool near = false; for (int v = -3; v <= 3; v++) for (int u = -3; u <= 3; u++) near |= is_ground(x+u, y+v);
		reachable += near;
		for (int v = -3; v <= 3 && !bx; v++) for (int u = -3; u <= 3 && !bx; u++) if (is_open(true, x, y) && is_open(false, x+u, y+v) && is_open(false, x+u+SDL_clamp(u,-1,1), y+v+SDL_clamp(v,-1,1)) && SDL_max(abs(u), abs(v)) >= 2) { bx = x; by = y; lx = x + u; ly = y + v; }
	}
	printf("coast water %d, with land in reach %d, test at %d,%d land %d,%d\n", water, reachable, bx, by, lx, ly);
	CHECK(bx);
	occupy(tr, false); g->unit[tr].x = (int16_t)bx; g->unit[tr].y = (int16_t)by; occupy(tr, true);
	g->cheats |= CHEAT_NEVER | CHEAT_GOD;
	const int man = add_unit(0, g->player, lx, ly);
	g->selected = 1; g->select[0] = man; g->cam_x = 0; g->cam_y = 0;
	give_order(COMMAND_SMART, bx * TILE + 16, by * TILE + 16, tr);
	for (int k = 0; k < 90; k++) update_game();
	CHECK(g->unit[man].hidden && g->unit[man].order == ORDER_ABOARD && cargo(tr) == 1);
	unload(tr); CHECK(!g->unit[man].hidden && cargo(tr) == 0 && distance(g->unit[man].x, g->unit[man].y, bx, by, 1) <= SHORE_REACH);
	set_order(&g->unit[man], ORDER_BOARD, 0, 0, tr); for (int k = 0; k < 90; k++) update_game(); CHECK(cargo(tr) == 1);
	remove_unit(tr); CHECK(!g->unit[man].used);
	// who reaches a dragon
	const int d = add_unit(UNIT_DRAGON, 6, 10, 10);
	const int foot = add_unit(0, g->player, 11, 10), bow = add_unit(8, g->player, 9, 10), tower = add_unit(96, g->player, 12, 12);
	CHECK(!can_attack(&g->unit[foot], &g->unit[d]) && can_attack(&g->unit[bow], &g->unit[d]) && can_attack(&g->unit[tower], &g->unit[d]));
	CHECK(g->occupied[10 * g->width + 10] != d + 1);
	// run the mission for a while with everybody active
	state.mission = 13; start_map(mission_map(0), 0); set_screen(SCREEN_GAME); g->cheats |= CHEAT_NEVER;
	int shots = 0;
	for (int k = 0; k < TICK_RATE * 900; k++) { update_game(); if (g->dialog) g->dialog = 0; for (int m = 0; m < MISSILES_MAX; m++) shots += g->missile[m].used && g->missile[m].age == 1; }
	int left = 0; for (int i = 0; i < g->units; i++) left += g->unit[i].used;
	printf("after 15 minutes %d units, %d missiles\n", left, shots);
	save("un6.ppm", g->unit[0].x, g->unit[0].y);
	printf("units failed %d\n", failed);
}
