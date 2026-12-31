#include "test.h"
static void tick(int n) { while (n--) update_game(); }
static int at(int type, int owner, int x, int y) { const int i = add_unit(type, owner, x, y); if (i >= 0) state.game.unit[i].order = ORDER_STOP; return i; }
static void clean(void) { auto g = &state.game; for (int i = 0; i < g->units; i++) if (g->unit[i].used) remove_unit(i); g->units = 0; memset(g->effect, 0, sizeof(g->effect)); memset(g->rune, 0, sizeof(g->rune)); memset(g->blast, 0, sizeof(g->blast)); memset(g->missile, 0, sizeof(g->missile)); for (int i = 0; i < 16; i++) g->computer[i].active = false; g->army = false; g->over = false; g->cheats |= CHEAT_NEVER; }
static void flat(int x0, int y0) { auto g = &state.game; for (int y = y0; y < y0 + 20; y++) for (int x = x0; x < x0 + 20; x++) { g->map[y * g->width + x] = TILE_GRASS; g->look[y * g->width + x] = (uint16_t)tile_mega(TILE_GRASS); } }
static int slot(int command, int arg) { for (int i = 0; i < COMMANDS_MAX; i++) if (state.ui.command[i].command == command && state.ui.command[i].arg == arg) return i; return 8; }
static int hurry(int i, int order, int max) { int n = 0; while (state.game.unit[i].order == order && n < max) { tick(1); n++; } return n; }
int main(int c, char **v) { (void)c; if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(v[1]); load_settings(); state.settings.tips = 0; auto g = &state.game;
	for (int race = 0; race < 2; race++) {
	state.mission = 13; start_map(mission_map(race), race); set_screen(SCREEN_GAME); clean(); flat(10, 10); g->cheats |= CHEAT_SIGHT;
	const int me = g->player, foe = me == 1 ? 0 : 1; g->gold[me] = g->lumber[me] = g->gold[foe] = g->lumber[foe] = 5000; memset(g->explored, 1, sizeof(g->explored)); g->cam_x = g->cam_y = 12 * TILE;
	#define SEL(i) g->select[0] = i; g->selected = 1; draw_screen()
	int u, t, w;
	// buttons of all types
	for (int k = 0; k < 58; k++) { if (!info(k) || !info(k)->hp || k == 57 || is_inert(k)) continue; clean(); u = at(k, me, 20, 20); if (u < 0) continue; SEL(u); const bool p = slot(COMMAND_PATROL, 0) == 3 && slot(COMMAND_STAND, 0) == 4, f = slot(COMMAND_REPAIR, 0) == 3;
		static const char want[] = "PPRRPPPPPP--PP--PPPP--------PP--" ; (void)want; const bool should = !(k == 2 || k == 3 || k == 10 || k == 11 || k == 14 || k == 15 || k == 45 || (k >= 26 && k < 30) || k == 40 || k == 41 || k == 16 || k == 17 || k == 51) && (info(k)->basic + info(k)->pierce);
		if (p != should || f != (k == 2 || k == 3)) { failed++; printf("FAILED type %d patrol %d repair %d\n", k, p, f); } }
	// patrol: several turns, then an enemy ends it
	clean(); u = at(race, me, 14, 20); SEL(u); run_command(slot(COMMAND_PATROL, 0)); CHECK(g->targeting == COMMAND_PATROL); give_order(COMMAND_PATROL, 22 * TILE + 5, 20 * TILE + 5, -1); g->targeting = 0; tick(1); CHECK(g->unit[u].order == ORDER_PATROL);
	int turns = 0, last = g->unit[u].tx; for (int k = 0; k < 1500; k++) { tick(1); if (g->unit[u].tx != last) { turns++; last = g->unit[u].tx; } } printf("turns %d\n", turns); CHECK(turns >= 4 && g->unit[u].order == ORDER_PATROL); draw_screen(); CHECK(is_active(&state.ui.command[3])); if (!race) shot("p_patrol.ppm");
	w = at(58, me, 22, 20); turns = 0; for (int k = 0; k < 1500; k++) { tick(1); if (g->unit[u].tx != last) { turns++; last = g->unit[u].tx; } } printf("blocked goal: turns %d\n", turns); CHECK(turns >= 2);
	t = at(!race, foe, 18, 22); g->unit[t].hp = 1; tick(60); CHECK(g->unit[u].order == ORDER_ATTACK || !g->unit[t].used || g->unit[t].dying); tick(300); CHECK(g->unit[u].order == ORDER_STOP);
	// a ship and a flyer
	clean(); u = at(42 + race, me, 14, 20); order_unit(u, COMMAND_PATROL, 25, 21, -1); turns = 0; last = g->unit[u].tx; for (int k = 0; k < 1500; k++) { tick(1); if (g->unit[u].tx != last) { turns++; last = g->unit[u].tx; } } printf("flyer turns %d\n", turns); CHECK(turns >= 4);
	// stand ground: no step, but an enemy in reach is hit
	clean(); u = at(race, me, 20, 20); SEL(u); run_command(slot(COMMAND_STAND, 0)); tick(1); CHECK(g->unit[u].order == ORDER_STAND); t = at(2 + !race, foe, 23, 20); tick(300); CHECK(g->unit[u].x == 20 && g->unit[u].y == 20 && g->unit[t].hp == info(2)->hp);
	remove_unit(t); t = at(2 + !race, foe, 21, 20); tick(400); CHECK(g->unit[u].x == 20 && (!g->unit[t].used || g->unit[t].dying || g->unit[t].hp < 30)); CHECK(g->unit[u].order == ORDER_STAND);
	clean(); u = at(8 + race, me, 16, 20); set_order(&g->unit[u], ORDER_STAND, 0, 0, -1); t = at(58, foe, 19, 20); w = at(58, foe, 24, 20); tick(300); printf("archer: near %d far %d\n", g->unit[t].hp, g->unit[w].hp); CHECK((!g->unit[t].used || g->unit[t].hp < 400) && g->unit[w].hp == 400 && g->unit[u].x == 16);
	// repair with the button, its price and speed
	clean(); u = at(2 + race, me, 16, 20); t = at(74 + race, me, 20, 18); const int full = info(74 + race)->hp; g->unit[t].hp = full - 100; g->gold[me] = g->lumber[me] = 1000; SEL(u); if (!race) shot("p_worker.ppm"); run_command(slot(COMMAND_REPAIR, 0)); give_order(COMMAND_REPAIR, 21 * TILE, 19 * TILE, t); g->targeting = 0; tick(1); CHECK(g->unit[u].order == ORDER_REPAIR); tick(200); if (!race) shot("p_repair.ppm"); const int n = 200 + hurry(u, ORDER_REPAIR, 5000); printf("repair 100 points in %d ticks for %d gold %d wood\n", n, 1000 - g->gold[me], 1000 - g->lumber[me]); CHECK(g->unit[t].hp == full && g->unit[u].order == ORDER_STOP && g->gold[me] == 988 && g->lumber[me] == 988);
	// a right click, on undamaged ones he only walks
	g->unit[t].hp = 500; order_unit(u, COMMAND_SMART, 21, 19, t); CHECK(g->unit[u].order == ORDER_REPAIR); g->lumber[me] = 0; tick(200); CHECK(g->unit[u].order == ORDER_STOP); printf("message: %d\n", (int)strlen(g->message)); CHECK(g->message[0]); g->lumber[me] = 500;
	g->unit[u].carry = CARRY_GOLD; order_unit(u, COMMAND_SMART, 21, 19, t); CHECK(g->unit[u].order == ORDER_RETURN); g->unit[u].carry = 0; g->unit[t].hp = full; order_unit(u, COMMAND_SMART, 21, 19, t); CHECK(g->unit[u].order == ORDER_MOVE);
	w = at(74 + !race, foe, 26, 18); g->unit[w].hp = 100; order_unit(u, COMMAND_REPAIR, 27, 19, w); CHECK(g->unit[u].order == ORDER_MOVE);
	// computers
	clean(); g->computer[foe].active = true; g->gold[foe] = g->lumber[foe] = 5000; t = at(74, foe, 18, 18); g->unit[t].hp = 1000; for (int k = 0; k < 5; k++) at(2, foe, 12 + k, 16); send_repair(foe); int busy = 0; for (int i = 0; i < g->units; i++) busy += g->unit[i].order == ORDER_REPAIR; CHECK(busy == 0); g->unit[t].hp = 500; for (int k = 0; k < 6; k++) send_repair(foe); busy = 0; for (int i = 0; i < g->units; i++) busy += g->unit[i].order == ORDER_REPAIR; printf("computer sends %d of 5\n", busy); CHECK(busy == 3);
	for (int i = 0; i < g->units; i++) if (g->unit[i].type == 2) g->unit[i].order = ORDER_STOP; w = at(1, me, 20, 23); send_repair(foe); busy = 0; for (int i = 0; i < g->units; i++) busy += g->unit[i].order == ORDER_REPAIR; CHECK(busy == 0);
	}
	printf("%d failed\n", failed); return failed;
}
