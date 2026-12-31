#include "test.h"
static void tick(int n) { for (int i = 0; i < n; i++) { state.game.dialog = 0; state.input.x = 300; state.input.y = 200; update_game(); } }
static void sel(int i) { state.game.selected = 1; state.game.select[0] = i; move_camera(state.game.unit[i].x*32-200, state.game.unit[i].y*32-200); update_commands(); }
static int cmd(int slot) { return state.ui.command[slot].icon; }
static int place(int type, int x, int y) { auto g = &state.game; const int size = info(type)->size; for (int r = 0; r < 40; r++) for (int v = y - r; v <= y + r; v++) for (int u = x - r; u <= x + r; u++) { bool ok = !(u&1) && !(v&1); for (int a = -1; a <= size && ok; a++) for (int b = -1; b <= size && ok; b++) ok = is_free(u + a, v + b); if (ok) return add_unit(type, g->player, u, v); } return -1; }
static void research(int house, int slot) { sel(house); CHECK(state.ui.command[slot].command == COMMAND_RESEARCH); run_command(slot); CHECK(state.game.unit[house].research); }
int main(int c, char **v) { (void)c;
	state.core.running = true; if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(v[1]); load_settings(); state.settings.tips = 0; state.ui.fade = FADE_TICKS;
	for (int race = 0; race < 2; race++) {
		open_custom(); state.net.scenario = 25; read_map(); choose(LIST_SIDE, race); choose(LIST_UNITS, 1); choose(LIST_ENEMIES, 1); start_custom(); state.ui.fade = FADE_TICKS;
		auto g = &state.game; const int p = g->player; CHECK(g->race == race); g->gold[p] = g->lumber[p] = g->oil[p] = 60000; g->cheats = CHEAT_BUILD | CHEAT_NEVER;
		for (int i = 0; i < 8; i++) g->computer[i].active = false;
		const int bx = g->unit[0].x, by = g->unit[0].y; int w = -1; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == p) w = i;
		const int cx = g->unit[w].x, cy = g->unit[w].y; (void)bx; (void)by;
		place(74 + race, cx, cy); place(58 + race, cx, cy); place(58 + race, cx, cy); const int smith = place(82 + race, cx, cy), mill = place(76 + race, cx, cy), church = place(62 + race, cx, cy), barracks = place(60 + race, cx, cy); place(66 + race, cx, cy);
		const int foot = place(race, cx, cy), archer = place(8 + race, cx, cy), knight = place(6 + race, cx, cy), cat = place(4 + race, cx, cy);
		sel(foot); CHECK(cmd(1) == (race ? 167 : 164) && cmd(2) == (race ? 119 : 116)); CHECK(level_of(&g->unit[foot]) == 1); if (!race) shot("up_a.ppm");
		research(smith, 0); shot(race ? "up_ro.ppm" : "up_r.ppm"); const int gold = g->gold[p]; run_command(8); CHECK(!g->unit[smith].research && g->gold[p] == gold + RESEARCH[race ? 2 : 0].gold);
		research(smith, 0); tick(RESEARCH[0].time * 10 / CHEAT_SPEED + 2); CHECK(!g->unit[smith].research && steps_of(p, UP_SWORDS) == 1);
		g->cheats = CHEAT_NEVER; research(smith, 0); tick(100); CHECK(g->unit[smith].timer == 100); g->cheats |= CHEAT_BUILD; tick(300); CHECK(steps_of(p, UP_SWORDS) == 2);
		sel(smith); CHECK(!state.ui.command[0].command); research(smith, 1); tick(300); 
		sel(foot); CHECK(cmd(1) == (race ? 168 : 165) && cmd(2) == (race ? 121 : 118)); CHECK(level_of(&g->unit[foot]) == 4 && extra_damage(&g->unit[foot]) == 4 && extra_armor(&g->unit[foot]) == 2); shot(race ? "up_fo.ppm" : "up_f.ppm");
		sel(w); CHECK(cmd(1) == (race ? 167 : 164) && cmd(2) == (race ? 119 : 116));
		research(smith, 2); tick(300); research(smith, 2); tick(300); sel(cat); CHECK(extra_damage(&g->unit[cat]) == 30 && cmd(2) == (race ? 139 : 141)); shot(race ? "up_co.ppm" : "up_c.ppm");
		research(mill, 0); tick(300); research(mill, 0); tick(300); sel(archer); CHECK(level_of(&g->unit[archer]) == 3 && extra_damage(&g->unit[archer]) == 2 && cmd(2) == (race ? 129 : 126) && cmd(1) == (race ? 168 : 165)); shot(race ? "up_ao.ppm" : "up_ar.ppm");
		sel(mill); CHECK(!state.ui.command[3].command); place(88 + race, cx, cy); sel(barracks); CHECK(cmd(1) == 4 + race); train_unit(barracks, 8 + race);
		research(mill, 3); tick(300); CHECK(g->unit[archer].type == 18 + race && g->unit[archer].hp == info(18 + race)->hp); sel(mill); CHECK(cmd(3) && cmd(4) && cmd(5)); shot(race ? "up_mo.ppm" : "up_m.ppm");
		sel(barracks); if (!g->unit[barracks].train) { CHECK(cmd(1) == 6 + race); shot(race ? "up_bo.ppm" : "up_b.ppm"); }
		research(mill, 3); tick(300); research(mill, 4); tick(300); research(mill, 5); tick(300); sel(mill); CHECK(!state.ui.command[3].command && !state.ui.command[5].command);
		sel(archer); const unit_t *a = &g->unit[archer]; CHECK(level_of(a) == 7 && extra_range(a) == 1 && extra_sight(a) == 3 && extra_damage(a) == 2 && is_marksman(a) == !race); shot(race ? "up_no.ppm" : "up_n.ppm");
		if (race) { g->unit[archer].hp = 10; tick(TICK_RATE * 5); CHECK(g->unit[archer].hp == 15); }
		research(church, 0); tick(300); CHECK(g->unit[knight].type == 12 + race); sel(barracks); CHECK(cmd(3) == 10 + race); sel(knight); shot(race ? "up_ko.ppm" : "up_k.ppm");
		int n = 0; for (int i = 0; i < g->units; i++) n += g->unit[i].used && g->unit[i].type == 18 + race; CHECK(n == 2);
		// catapult on the grid, footman beside it
		order_unit(cat, COMMAND_MOVE, cx + 10, cy, -1); order_unit(foot, COMMAND_MOVE, cx + 10, cy + 2, -1);
		int moved = 0, fm = 0; int lx = g->unit[cat].x*32+g->unit[cat].ox, ly = g->unit[cat].y*32+g->unit[cat].oy, fx = g->unit[foot].x*32+g->unit[foot].ox, fy = g->unit[foot].y*32+g->unit[foot].oy, ct = 0, ft = 0;
		for (int t = 0; t < 600; t++) { tick(1); const unit_t *k = &g->unit[cat]; CHECK(!(k->x & 1) && !(k->y & 1)); for (int y = 0; y < 2; y++) for (int x = 0; x < 2; x++) CHECK(g->occupied[(k->y+y)*g->width+k->x+x] == cat + 1);
			const int X = k->x*32+k->ox, Y = k->y*32+k->oy; moved += SDL_max(abs(X-lx), abs(Y-ly)); ct += k->order == ORDER_MOVE; lx = X; ly = Y;
			const unit_t *f = &g->unit[foot]; const int A = f->x*32+f->ox, B = f->y*32+f->oy; fm += SDL_max(abs(A-fx), abs(B-fy)); ft += f->order == ORDER_MOVE; fx = A; fy = B; }
		printf("catapult %d px in %d ticks, footman %d px in %d ticks\n", moved, ct, fm, ft); CHECK(moved > 64);
		sel(barracks); train_unit(barracks, 4 + race); tick(400); n = 0; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type == 4 + race) { n++; CHECK(!(g->unit[i].x & 1) && !(g->unit[i].y & 1)); } CHECK(n == 2);
		menu_action(ACT_QUIT);
	}
	printf("up failed %d\n", failed);
}
