#define main unused_main
#include "engine.c"
#undef main
static void save(const char *name) {
	draw_screen();
	FILE *f = fopen(name, "wb"); fprintf(f, "P6 640 480 255\n");
	for (int k = 0; k < VIDEO_WIDTH * VIDEO_HEIGHT; k++) { const uint32_t c = state.video.palette[state.video.screen[k]]; fputc(c >> 24, f); fputc(c >> 16, f); fputc(c >> 8, f); }
	fclose(f);
}
#define CHECK(x) do { if (!(x)) { failed++; printf("FAIL line %d\n", __LINE__); } } while (0)
int main(int argc, char **argv) {
	state.core.running = true;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0;
	auto g = &state.game;
	int failed = 0;
	state.mission = 2; start_map(mission_map(0), 0); set_screen(SCREEN_GAME); g->cheats |= CHEAT_NEVER;
	g->gold[g->player] = g->lumber[g->player] = g->oil[g->player] = 30000;
	int critters = 0; static int cx[UNITS_MAX], cy[UNITS_MAX];
	for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type == UNIT_CRITTER) { critters++; cx[i] = g->unit[i].x; cy[i] = g->unit[i].y; }
	for (int k = 0; k < TICK_RATE * 30; k++) update_game();
	int moved = 0;
	for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type == UNIT_CRITTER) moved += g->unit[i].x != cx[i] || g->unit[i].y != cy[i];
	printf("critters %d, moved %d\n", critters, moved); CHECK(critters > 0 && moved > 0);
	// scrolling while a building is placed
	int w = -1; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == g->player && is_worker(g->unit[i].type)) w = i;
	if (w < 0) w = add_unit(UNIT_PEASANT, g->player, 5, 5);
	g->select[0] = w; g->selected = 1; g->place = UNIT_SHIPYARD;
	g->cam_x = g->cam_y = 200; state.input.inside = true; state.input.x = VIDEO_WIDTH - 1; state.input.y = 200;
	for (int k = 0; k < 5; k++) update_game();
	CHECK(g->cam_x > 200 && g->place == UNIT_SHIPYARD);
	state.input.x = 320; state.input.east = true; const int before = g->cam_x; update_game(); CHECK(g->cam_x > before); state.input.east = false;
	// placement pictures at the coast
	memset(g->visible, 1, sizeof(g->visible)); memset(g->explored, 1, sizeof(g->explored));
	int shots = 0;
	for (int y = 2; y < g->height - 4 && shots < 2; y++) for (int x = 2; x < g->width - 4 && shots < 2; x++) {
		const bool ok = can_build(UNIT_SHIPYARD, x, y, w);
		if (shots == 0 ? !ok : (ok || !(is_water(x + 2, y + 2) && is_ground(x, y)))) continue;
		g->cam_x = SDL_max(x * TILE - 200, 0); g->cam_y = SDL_max(y * TILE - 200, 0);
		state.input.x = VIEW_X + x * TILE - g->cam_x + 16; state.input.y = VIEW_Y + y * TILE - g->cam_y + 16;
		save(shots ? "nv1.ppm" : "nv0.ppm"); shots++;
	}
	// a tanker starts to work as soon as the platform is done, and the pictures of its phases
	g->place = 0;
	int p = -1; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type == UNIT_PATCH) { p = i; break; }
	const int px = g->unit[p].x, py = g->unit[p].y;
	int x = 0; for (int r = 3; r < 8; r++) if (is_open(true, px - r, py)) { x = px - r; break; }
	const int tk = add_unit(UNIT_TANKER, g->player, x, py);
	g->unit[tk].build = UNIT_PLATFORM; set_order(&g->unit[tk], ORDER_BUILD, px, py, -1);
	int b = -1;
	for (int k = 0; k < TICK_RATE * 200 && b < 0; k++) { update_game(); for (int j = 0; j < g->units; j++) if (g->unit[j].used && is_platform(g->unit[j].type) && g->unit[j].built) b = j; }
	CHECK(b >= 0);
	g->cam_x = px * TILE - 180; g->cam_y = py * TILE - 180; g->selected = 0;
	memset(g->visible, 1, sizeof(g->visible)); save("nv2.ppm");
	for (int k = 0; k < TICK_RATE * 300 && g->unit[b].built; k++) update_game();
	CHECK(!g->unit[b].built && g->unit[tk].hidden && g->unit[tk].order == ORDER_HARVEST && is_loading(b));
	memset(g->visible, 1, sizeof(g->visible)); save("nv3.ppm");
	for (int k = 0; k < TICK_RATE * 30 && g->unit[tk].hidden; k++) update_game();
	CHECK(!g->unit[tk].hidden && g->unit[tk].carry == CARRY_OIL);
	// a harbor in the water
	const int h = add_unit(UNIT_SHIPYARD, g->player, px - 3, py + 2); g->unit[h].built = true; g->unit[h].timer = 1;
	memset(g->visible, 1, sizeof(g->visible)); save("nv4.ppm");
	printf("new failed %d\n", failed);
}
