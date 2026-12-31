#include "test.h"
static void tick(int n) { while (n--) update_game(); }
static int at(int type, int owner, int x, int y) { const int i = add_unit(type, owner, x, y); if (i >= 0) state.game.unit[i].order = ORDER_STOP; return i; }
static void clean(void) { auto g = &state.game; for (int i = 0; i < g->units; i++) if (g->unit[i].used) remove_unit(i); g->units = 0; for (int i = 0; i < 16; i++) g->computer[i].active = false; g->army = false; g->over = false; g->cheats |= CHEAT_NEVER; }
static void flat(int x0, int y0) { auto g = &state.game; for (int y = y0; y < y0 + 16; y++) for (int x = x0; x < x0 + 16; x++) { g->map[y * g->width + x] = TILE_GRASS; g->look[y * g->width + x] = (uint16_t)tile_mega(TILE_GRASS); } }
static int slot(int command) { for (int i = 0; i < COMMANDS_MAX; i++) if (state.ui.command[i].command == command) return i; return -1; }
int main(int c, char **v) { (void)c; if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(v[1]); load_settings(); state.settings.tips = 0; auto g = &state.game;
	// the campaign maps with these units
	int seen = 0; for (int race = 0; race < 2; race++) for (int m = 0; m < 14; m++) { state.mission = m; start_map(mission_map(race), race); for (int i = 0; i < g->units; i++) seen += g->unit[i].used && is_sapper(g->unit[i].type); }
	printf("sappers on the maps: %d\n", seen); CHECK(seen > 0);
	for (int race = 0; race < 2; race++) for (int m = 11; m < 14; m++) {
		state.mission = m; start_map(mission_map(race), race); set_screen(SCREEN_GAME); clean(); flat(10, 10); g->cheats |= CHEAT_SIGHT;
		const int me = g->player, foe = me == 1 ? 0 : 1; g->gold[me] = g->lumber[me] = 20000; g->allowed[me] = ~0u; memset(g->explored, 1, sizeof(g->explored)); g->cam_x = 6 * TILE; g->cam_y = 6 * TILE;
		// training needs the inventor
		at(58 + race, me, 22, 22); at(74 + race, me, 11, 20);
		const int inv = at(68 + race, me, 12, 12); g->select[0] = inv; g->selected = 1; draw_screen();
		CHECK(state.ui.command[1].command == COMMAND_TRAIN && state.ui.command[1].arg == 14 + race && state.ui.command[1].icon == 12 + race);
		if (m == 11) { mouse(80, 350); shot(race ? "d1.ppm" : "d0.ppm"); }
		const int gold = g->gold[me]; run_command(1); CHECK(g->unit[inv].train && gold - g->gold[me] == 700); tick(2100);
		int s = -1; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type == 14 + race) s = i;
		CHECK(s >= 0); if (s < 0) continue;
		g->select[0] = s; g->selected = 1; draw_screen(); CHECK(slot(COMMAND_DEMOLISH) == 8 && state.ui.command[8].icon == 142 + race); if (m == 11) shot(race ? "d3.ppm" : "d2.ppm");
		// a right click on an enemy: everything around it is hit, further away is not
		clean(); s = at(14 + race, me, 12, 14); const int a = at(1 - race, foe, 18, 14), own = at(race, me, 19, 15), far_ = at(race, me, 21, 14), hall = at(74 + !race, foe, 18, 10);
		g->unit[a].hp = g->unit[own].hp = 60; const int full = g->unit[hall].hp;
		order_unit(s, COMMAND_SMART, 18, 14, a); CHECK(g->unit[s].order == ORDER_DEMOLISH);
		int n = 0; while (g->unit[s].used && n++ < 900) { g->unit[a].order = ORDER_STOP; tick(1); }
		CHECK(!g->unit[s].used && (g->unit[a].dying || !g->unit[a].used) && g->unit[far_].used && g->unit[far_].hp == info(race)->hp);
		if (m == 11) { tick(10); shot(race ? "d5.ppm" : "d4.ppm"); }
		printf("race %d mission %d era %d: own %d hall %d of %d after %d ticks\n", race, m, g->era, g->unit[own].dying, g->unit[hall].hp, full, n);
		// a building next to it gets the damage twice
		clean(); s = at(14 + race, me, 14, 12); const int farm = at(58, foe, 16, 12), big = at(74, foe, 16, 15); g->unit[farm].hp = 400; const int before = g->unit[big].hp;
		order_unit(s, COMMAND_DEMOLISH, 16, 15, big); for (n = 0; n < 900 && g->unit[s].used; n++) tick(1); CHECK(!g->unit[s].used && before - g->unit[big].hp == 400);
		// trees, rocks and walls: the shape of the hole
		for (int kind = 0; kind < 3; kind++) {
			clean(); flat(10, 10); const int code = (int[]){ 0x70, 0x80, 0x90 }[kind];
			for (int y = 10; y < 26; y++) for (int x = 14; x < 26; x++) { const int p = y * g->width + x; g->map[p] = (uint16_t)code; g->look[p] = (uint16_t)tile_mega(code); }
			g->map[17 * g->width + 14] = g->map[17 * g->width + 15] = TILE_GRASS; g->look[17 * g->width + 14] = g->look[17 * g->width + 15] = (uint16_t)tile_mega(TILE_GRASS);
			if (kind == 2 && !wall_at(20, 20)) printf("no walls\n");
			s = at(14 + race, me, 11, 17); order_unit(s, COMMAND_DEMOLISH, 16, 17, -1); CHECK(g->unit[s].order == ORDER_DEMOLISH);
			for (n = 0; n < 900 && g->unit[s].used; n++) tick(1);
			int gone = 0; for (int y = 10; y < 26; y++) for (int x = 16; x < 26; x++) gone += g->map[y * g->width + x] == TILE_GRASS;
			CHECK(!g->unit[s].used && !is_tree(16, 17) && !is_rock(16, 17) && !wall_at(16, 17) && is_ground(16, 17) && (kind == 2 || is_ground(17, 17)));
			CHECK(kind == 2 ? gone == 3 : gone >= 4 && gone <= 14); printf("  kind %d: %d tiles gone\n", kind, gone);
			for (int y = 10; y < 26; y++) for (int x = 14; x < 26; x++) CHECK(g->look[y * g->width + x] != 0);
			for (n = 0; n < 8; n++) tick(4); if (1) { char name[32]; snprintf(name, sizeof(name), "k%d%d.ppm", g->era, kind); shot(name); }
		}
		// a free tile, a target which is gone, and other units ignore the command
		clean(); flat(10, 10); s = at(14 + race, me, 12, 12); order_unit(s, COMMAND_DEMOLISH, 16, 16, -1); for (n = 0; n < 900 && g->unit[s].used; n++) tick(1); CHECK(!g->unit[s].used);
		clean(); s = at(14 + race, me, 12, 12); const int t = at(58, foe, 22, 22); order_unit(s, COMMAND_DEMOLISH, 22, 22, t); tick(3); remove_unit(t); tick(40); CHECK(g->unit[s].used && g->unit[s].order == ORDER_STOP);
		const int foot = at(race, me, 14, 14); order_unit(foot, COMMAND_DEMOLISH, 16, 16, -1); CHECK(g->unit[foot].order == ORDER_STOP);
	}
	printf("%d failed\n", failed); return failed != 0; }
