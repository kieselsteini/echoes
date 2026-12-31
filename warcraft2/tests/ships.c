#define main unused_main
#include "engine.c"
static int distance(int x, int y, int l, int t, int s) { return square_distance(x, y, 1, l, t, s); }
#undef main
static int failed;
#define CHECK(c) do { if (!(c)) { failed++; printf("FAIL line %d mission %d race %d\n", __LINE__, state.mission, state.game.race); } } while (0)
static void save(const char *name, int tx, int ty) {
	auto g = &state.game;
	g->cam_x = SDL_clamp(tx * TILE - 224, 0, g->width * TILE - VIEW_W); g->cam_y = SDL_clamp(ty * TILE - 224, 0, g->height * TILE - VIEW_H);
	state.ui.fade = FADE_TICKS; draw_screen();
	FILE *f = fopen(name, "wb"); fprintf(f, "P6 640 480 255\n");
	for (int i = 0; i < VIDEO_WIDTH * VIDEO_HEIGHT; i++) { const uint32_t c = state.video.palette[state.video.screen[i]]; fputc(c >> 24, f); fputc(c >> 16, f); fputc(c >> 8, f); }
	fclose(f);
}
static int find(int type, int owner) { for (int i = 0; i < state.game.units; i++) if (state.game.unit[i].used && state.game.unit[i].type == type && (owner < 0 || state.game.unit[i].owner == owner)) return i; return -1; }
static void run(int ticks) { for (int k = 0; k < ticks; k++) { if (state.game.dialog) return; update_game(); } }
int main(int argc, char **argv) {
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.fog = 0; state.settings.tips = 0;
	auto g = &state.game;
	for (int race = 0; race < 2; race++) {
		// mission 2: rescue and bring to the circle
		state.mission = 1; start_map(mission_map(race), race); set_screen(SCREEN_GAME);
		for (int i = 0; i < PLAYERS; i++) g->computer[i].active = false;
		const int hero = race ? UNIT_ZULJIN : 8, c = find(UNIT_CIRCLE, -1);
		int h = -1; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type == hero && g->rescue[g->unit[i].owner]) h = i;
		CHECK(c >= 0 && h >= 0); if (c < 0 || h < 0) continue;
		char n[32]; snprintf(n, sizeof(n), "sh2%d.ppm", race); memset(g->explored, 1, sizeof(g->explored)); save(n, g->unit[c].x, g->unit[c].y);
		for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner != g->player && !g->rescue[g->unit[i].owner] && g->unit[i].owner != NEUTRAL && !is_building(g->unit[i].type)) remove_unit(i);
		CHECK(1); int x, y; CHECK(find_exit(&g->unit[h], false, &x, &y)); add_unit(race, g->player, x, y);
		run(TICK_RATE + 1); CHECK(g->unit[h].escort && g->unit[h].owner == g->player && !g->dialog);
		unhide(h, &g->unit[c]); // next to the circle
		occupy(h, false); g->unit[h].x = g->unit[c].x; g->unit[h].y = g->unit[c].y; occupy(h, true);
		run(TICK_RATE + 1); CHECK(g->dialog == DIALOG_VICTORY);
		// mission 3: shipyard, tanker, platforms, oil
		state.mission = 2; start_map(mission_map(race), race); set_screen(SCREEN_GAME);
		for (int i = 0; i < PLAYERS; i++) g->computer[i].active = false;
		for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner != g->player && (g->unit[i].owner != NEUTRAL || g->unit[i].type == UNIT_CRITTER)) remove_building(i);
		memset(g->explored, 1, sizeof(g->explored));
		int patches = 0; for (int i = 0; i < g->units; i++) patches += g->unit[i].used && g->unit[i].type == UNIT_PATCH;
		CHECK(patches >= 4);
		g->gold[g->player] = g->lumber[g->player] = g->oil[g->player] = 30000;
		int w = find(2 + race, g->player); if (w < 0) w = add_unit(2 + race, g->player, find(race, g->player) >= 0 ? g->unit[find(race, g->player)].x : 5, 5);
		CHECK(w >= 0);
		if (find(76 + race, g->player) < 0) { int bx = -1, by = -1; for (int yy = 0; yy < g->height && bx < 0; yy++) for (int xx = 0; xx < g->width; xx++) if (can_build(76 + race, xx, yy, w) && distance(g->unit[w].x, g->unit[w].y, xx, yy, 3) < 40) { bx = xx; by = yy; break; } add_unit(76 + race, g->player, bx, by); }
		g->selected = 1; g->select[0] = w; g->page = 2; update_commands();
		CHECK(state.ui.command[0].command == COMMAND_PLACE && state.ui.command[0].arg == UNIT_SHIPYARD + race);
		int sx = -1, sy = -1, best = 1000;
		for (int yy = 0; yy < g->height; yy++) for (int xx = 0; xx < g->width; xx++) if (can_build(UNIT_SHIPYARD + race, xx, yy, w)) { const int d = distance(g->unit[w].x, g->unit[w].y, xx, yy, 3); if (d < best) { best = d; sx = xx; sy = yy; } }
		CHECK(sx >= 0);
		set_order(&g->unit[w], ORDER_BUILD, sx, sy, -1); g->unit[w].build = UNIT_SHIPYARD + race; g->cheats |= CHEAT_BUILD;
		run(TICK_RATE * 200);
		const int yard = find(UNIT_SHIPYARD + race, g->player); CHECK(yard >= 0 && !g->unit[yard].built); if (yard < 0) continue;
		for (int k = 0; k < 4; k++) add_unit(58 + race, g->player, 0, 0); // food
		g->selected = 1; g->select[0] = yard; update_commands(); CHECK(state.ui.command[0].arg == UNIT_TANKER + race && state.ui.command[1].arg == UNIT_DESTROYER + race);
		train_unit(yard, UNIT_TANKER + race); run(TICK_RATE * 100);
		const int tk = find(UNIT_TANKER + race, g->player); CHECK(tk >= 0 && is_water(g->unit[tk].x, g->unit[tk].y)); if (tk < 0) continue;
		int built = 0; for (int i = 0; i < g->units; i++) if (g->unit[i].used && is_platform(g->unit[i].type)) remove_building(i);
		for (int i = 0; i < g->units && built < 4; i++) {
			if (!g->unit[i].used || g->unit[i].type != UNIT_PATCH) continue;
			const int px = g->unit[i].x, py = g->unit[i].y, value = g->unit[i].value;
			g->selected = 1; g->select[0] = tk; int qx = px + 1, qy = py + 1; place_position(UNIT_PLATFORM + race, &qx, &qy); CHECK(qx == px && qy == py);
			if (!can_build(UNIT_PLATFORM + race, px, py, tk)) { printf("cannot build at %d,%d\n", px, py); continue; }
			g->unit[tk].build = UNIT_PLATFORM + race; set_order(&g->unit[tk], ORDER_BUILD, px, py, -1);
			const int before = built;
			for (int k = 0; k < TICK_RATE * 200; k++) { update_game(); if (g->dialog == DIALOG_VICTORY) { built++; break; } if (g->dialog) break; int b = -1; for (int j = 0; j < g->units; j++) if (g->unit[j].used && g->unit[j].x == px && g->unit[j].y == py && is_platform(g->unit[j].type) && !g->unit[j].built) b = j; if (b >= 0 && !g->unit[tk].hidden) { built++; CHECK(g->unit[b].value == value - 100 && g->unit[tk].carry == CARRY_OIL); set_order(&g->unit[tk], ORDER_STOP, 0, 0, -1); g->unit[tk].carry = 0; break; } }
			if (built == before) printf("platform at %d,%d not reached, tanker %d,%d order %d dialog %d hidden %d ox %d\n", px, py, g->unit[tk].x, g->unit[tk].y, g->unit[tk].order, g->dialog, g->unit[tk].hidden, g->unit[tk].ox);
			if (built == 1 && before == 0) {
				const int p = find(UNIT_PLATFORM + race, g->player), oil = g->oil[g->player];
				g->selected = 1; g->select[0] = tk; give_order(COMMAND_SMART, px * TILE + 40, py * TILE + 40, p);
				CHECK(g->unit[tk].order == ORDER_HARVEST);
				bool loaded = false;
				for (int k = 0; k < TICK_RATE * 120 && g->oil[g->player] == oil; k++) { update_game(); if (g->unit[tk].carry && !g->unit[tk].hidden && !loaded) { loaded = true; snprintf(n, sizeof(n), "sh3%d.ppm", race); save(n, g->unit[tk].x, g->unit[tk].y); } }
				CHECK(loaded && g->oil[g->player] == oil + 100);
				set_order(&g->unit[tk], ORDER_STOP, 0, 0, -1); run(TICK_RATE * 10);
				if (g->unit[tk].hidden) { unhide(tk, &g->unit[yard]); set_order(&g->unit[tk], ORDER_STOP, 0, 0, -1); }
			}
		}
		run(TICK_RATE * 2); printf("race %d platforms %d\n", race, built); CHECK(built == 4 && g->dialog == DIALOG_VICTORY);
		// destroyers fight
		g->dialog = 0; g->cheats |= CHEAT_NEVER;
		{
		int x = 0, y = 0, x2, y2; CHECK(find_exit(&g->unit[yard], true, &x, &y));
		const int a = add_unit(UNIT_DESTROYER + race, g->player, x, y); CHECK(find_exit(&g->unit[a], true, &x2, &y2));
		int enemy = 0; while (enemy == g->player) enemy++;
		const int e = add_unit(UNIT_DESTROYER + 1 - race, enemy, x2, y2); g->unit[a].hp = 1000;
		bool flew = false; for (int k = 0; k < TICK_RATE * 60 && g->unit[e].used && !g->unit[e].dying; k++) { update_game(); for (int m = 0; m < MISSILES_MAX; m++) if (g->missile[m].used && !flew) { flew = true; snprintf(n, sizeof(n), "sh4%d.ppm", race); save(n, x, y); } }
		CHECK(flew && (!g->unit[e].used || g->unit[e].dying));
		run(TICK_RATE * 20); CHECK(!g->unit[e].used);
		}
	}
	printf("ship failed %d\n", failed);
	return 0;
}
