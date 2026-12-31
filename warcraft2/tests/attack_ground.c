#include "test.h"
static void tick(int n) { while (n--) update_game(); }
static int at(int type, int owner, int x, int y) { const int i = add_unit(type, owner, x, y); if (i >= 0) state.game.unit[i].order = ORDER_STOP; return i; }
static void clean(void) { auto g = &state.game; for (int i = 0; i < g->units; i++) if (g->unit[i].used) remove_unit(i); g->units = 0; memset(g->effect, 0, sizeof(g->effect)); memset(g->rune, 0, sizeof(g->rune)); memset(g->blast, 0, sizeof(g->blast)); memset(g->missile, 0, sizeof(g->missile)); for (int i = 0; i < 16; i++) g->computer[i].active = false; g->army = false; g->over = false; g->cheats |= CHEAT_NEVER; }
static void flat(int x0, int y0) { auto g = &state.game; for (int y = y0; y < y0 + 20; y++) for (int x = x0; x < x0 + 20; x++) { g->map[y * g->width + x] = TILE_GRASS; g->look[y * g->width + x] = (uint16_t)tile_mega(TILE_GRASS); } }
static int slot(int command, int arg) { for (int i = 0; i < COMMANDS_MAX; i++) if (state.ui.command[i].command == command && state.ui.command[i].arg == arg) return i; return 8; }
static void water(int x0, int y0, int w, int h) { auto g = &state.game; for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) { g->map[y * g->width + x] = 0x10; g->look[y * g->width + x] = (uint16_t)tile_mega(0x10); } }
#define U(i) g->unit[i]
#define GONE(i) (!U(i).used || U(i).dying)
int main(int c, char **v) { (void)c; if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(v[1]); load_settings(); state.settings.tips = 0; auto g = &state.game;
	for (int race = 0; race < 2; race++) {
	state.mission = 13; start_map(mission_map(race), race); set_screen(SCREEN_GAME); clean(); flat(10, 10); g->cheats |= CHEAT_SIGHT;
	const int me = g->player, foe = me == 1 ? 0 : 1; g->gold[me] = g->lumber[me] = 5000; memset(g->explored, 1, sizeof(g->explored)); g->cam_x = g->cam_y = 12 * TILE;
	#define SEL(i) g->select[0] = i; g->selected = 1; draw_screen()
	int u, t, w, x; char f[40];
	// the button is only there for siege engines and battleships
	for (int k = 0; k < 58; k++) { if (!info(k) || !info(k)->hp || k == 57) continue; clean(); u = at(k, me, 20, 20); if (u < 0) { puts("no unit"); continue; } SEL(u); const bool has = slot(COMMAND_GROUND, 0) == 5; if (has != (k == 4 || k == 5 || k == 32 || k == 33)) { failed++; printf("FAILED ground button of %d\n", k); } }
	// attack ground: goes on until another order, hurts everybody around but the shooter
	clean(); u = at(4 + race, me, 12, 20); t = at(race, me, 24, 20); w = at(!race, foe, 25, 20); x = at(!race, foe, 28, 24); U(w).order = U(x).order = ORDER_STAND; SEL(u); SDL_snprintf(f, sizeof f, "g_btn%d.ppm", race); shot(f);
	run_command(5); CHECK(g->targeting == COMMAND_GROUND); give_order(COMMAND_GROUND, 24 * TILE + 9, 20 * TILE + 9, -1); g->targeting = 0; tick(1); CHECK(U(u).order == ORDER_GROUND);
	int n = 0, shots = 0, flying = 0; for (; n < 3000 && !(GONE(t) && GONE(w)); n++) { tick(1); int a = 0; for (int k = 0; k < MISSILES_MAX; k++) a += g->missile[k].used; if (a && !flying) { shots++; if (shots == 1) { tick(6); draw_screen(); SDL_snprintf(f, sizeof f, "g_fly%d.ppm", race); shot(f); } } flying = a; int b = 0; for (int k = 0; k < MISSILES_MAX; k++) b += g->blast[k].used && g->blast[k].age == 4; if (b && shots == 1) { SDL_snprintf(f, sizeof f, "g_hit%d.ppm", race); shot(f); } }
	printf("ground: %d ticks %d shots own %d foe %d far %d siege at %d,%d hp %d\n", n, shots, U(t).hp, U(w).hp, U(x).hp, U(u).x, U(u).y, U(u).hp); CHECK(n < 3000 && U(x).hp == 60 && U(u).hp == 110); CHECK(U(u).order == ORDER_GROUND); draw_screen(); CHECK(is_active(&state.ui.command[5]));
	remove_unit(x); set_order(&U(u), ORDER_STOP, 0, 0, -1); tick(100); CHECK(U(u).order == ORDER_STOP);
	// minimum way: a neighbour is not hit; armor counts
	clean(); u = at(4 + race, me, 20, 20); t = at(58, foe, 22, 20); U(u).order = ORDER_STAND; tick(400); printf("close farm %d of 400\n", U(t).hp); 
	clean(); u = at(4 + race, me, 14, 20); t = at(58, foe, 21, 20); set_order(&U(u), ORDER_ATTACK, 21, 20, t); n = 0; while (!GONE(t) && n++ < 3000) tick(1); printf("farm falls after %d ticks\n", n); CHECK(n < 3000);
	// friends next to the target
	clean(); u = at(4 + race, me, 14, 20); t = at(!race, foe, 20, 20); w = at(race, me, 21, 20); U(t).order = ORDER_STAND; CHECK(is_risky(&U(u), &U(t))); U(u).order = ORDER_STAND; tick(3); CHECK(U(u).target < 0); remove_unit(w); tick(20); CHECK(U(u).target == t);
	// walls: the tile and its neighbours
	clean(); u = at(4 + race, me, 12, 20); for (int k = 18; k < 24; k++) raise_wall(20, k, race ? 1 : 2); CHECK(wall_at(20, 20) == (race ? 1 : 2) && !is_ground(20, 20)); SEL(u); draw_screen(); SDL_snprintf(f, sizeof f, "g_wall%d.ppm", race); shot(f); order_unit(u, COMMAND_ATTACK, 20, 20, -1); CHECK(U(u).order == ORDER_WALL); n = 0; while (wall_at(20, 20) && n++ < 2000) tick(1); printf("wall falls after %d ticks\n", n); CHECK(n < 2000); tick(80); CHECK(U(u).order == ORDER_STOP);
	// flyers: gryphon and dragon explode around the target
	clean(); u = at(42 + race, me, 14, 20); t = at(!race, foe, 19, 20); w = at(!race, foe, 20, 20); U(t).order = U(w).order = ORDER_STAND; set_order(&U(u), ORDER_ATTACK, 19, 20, t); n = 0; while (U(t).hp == 60 && n++ < 800) tick(1); draw_screen(); SDL_snprintf(f, sizeof f, "g_dragon%d.ppm", race); shot(f); tick(200); printf("dragon %d %d\n", U(t).hp, U(w).hp); CHECK(n < 800 && U(t).hp < 60 && U(w).hp < 60 && U(u).hp == 100);
	// arrows still hit one unit
	clean(); u = at(8 + race, me, 16, 20); t = at(!race, foe, 19, 20); w = at(!race, foe, 20, 20); U(t).order = U(w).order = ORDER_STAND; set_order(&U(u), ORDER_ATTACK, 19, 20, t); tick(100); CHECK(U(t).hp < 60 && U(w).hp == 60);
	// ships and submarines
	clean(); flat(10, 10); water(12, 12, 18, 18); u = at(32 + race, me, 14, 20); t = at(31 - race, foe, 20, 20); w = at(31 - race, foe, 20, 22); U(t).order = U(w).order = ORDER_STAND; CHECK(u >= 0 && t >= 0); set_order(&U(u), ORDER_ATTACK, 20, 20, t); n = 0; while (U(t).hp == 100 && n++ < 800) tick(1); draw_screen(); SDL_snprintf(f, sizeof f, "g_ship%d.ppm", race); shot(f); printf("battleship hit after %d\n", n); CHECK(n < 800);
	order_unit(u, COMMAND_GROUND, 26, 26, -1); CHECK(U(u).order == ORDER_GROUND); order_unit(t, COMMAND_GROUND, 26, 26, -1); CHECK(U(t).order != ORDER_GROUND);
	clean(); t = at(38 + !race, foe, 20, 20); CHECK(is_unseen(&U(t), me) && !is_unseen(&U(t), foe) && !is_shown(&U(t))); u = at(30 + race, me, 18, 20); tick(100); CHECK(U(u).hp < 100); printf("destroyer %d against a hidden submarine %d\n", U(u).hp, U(t).hp); CHECK(U(t).hp == 60);
	w = at(40 + race, me, 20, 24); CHECK(is_shown(&U(t))); shot(race ? "g_sub1.ppm" : "g_sub0.ppm"); tick(200); CHECK(GONE(t) || U(t).hp < 60 || GONE(u)); clean(); t = at(38 + !race, foe, 20, 20); w = at(40 + race, me, 28, 20); CHECK(!is_shown(&U(t))); U(w).x = 26; CHECK(is_shown(&U(t)));
	const int o = at(58, me, 24, 24); CHECK(!can_attack(&U(t), &U(o))); CHECK(can_attack(&U(t), &(unit_t){ .type = 72 })); CHECK(!can_attack(&U(t), &(unit_t){ .type = 42 }));
	// computers look for the attacker
	clean(); u = at(38 + race, me, 20, 20); t = at(31 - race, foe, 24, 20); w = at(40 + !race, foe, 28, 28); if (!state.net.active) { hurt(&U(u), u, t, 5); CHECK(U(w).order == ORDER_MOVE && U(w).tx == U(t).x); }
	// heroes
	clean(); flat(10, 10); g->spells[me] = SPELLS_KNOWN; for (int k = 49; k <= 53; k++) { u = at(k, me, 14 + (k - 49) * 2, 20); CHECK(u >= 0); SEL(u); int b = 0; for (int q = 0; q < COMMANDS_MAX; q++) b += state.ui.command[q].command == COMMAND_CAST; printf("hero %d icon %d spells %d mana %d\n", k, info(k)->icon, b, U(u).mana); CHECK(slot(COMMAND_ATTACK, 0) == 2); CHECK((b > 0) == (k == 49 || k == 51 || k == 52)); } SEL(0); SDL_snprintf(f, sizeof f, "g_hero%d.ppm", race); shot(f);
	for (int k = 49; k <= 53; k++) { clean(); u = at(k, me, 18, 20); t = at(race ? 0 : 1, foe, 19, 20); U(t).order = ORDER_STAND; U(t).hp = 4; set_order(&U(u), ORDER_ATTACK, 19, 20, t); n = 0; while (!GONE(t) && n++ < 900) tick(1); if (n >= 900) { failed++; printf("FAILED hero %d does not win\n", k); } if (!GONE(u)) { kill(u, -1); tick(500); CHECK(!U(u).used || U(u).dying); } }
	for (int k = 16; k < 18; k++) { clean(); u = at(k, me, 18, 20); SEL(u); CHECK(slot(COMMAND_MOVE, 0) == 0 && slot(COMMAND_PATROL, 0) == 8); t = at(race, foe, 19, 20); set_order(&U(u), ORDER_ATTACK, 19, 20, t); tick(200); CHECK(U(t).hp < 60 || GONE(t)); }
	// runestone and portal
	clean(); t = at(102, foe, 20, 20); w = at(101, NEUTRAL, 24, 22); u = at(4 + race, me, 13, 20); order_unit(u, COMMAND_ATTACK, 24, 22, w); tick(900); shot(race ? "g_rune1.ppm" : "g_rune0.ppm"); printf("portal %d stone %d\n", U(w).hp, U(t).hp); CHECK(U(w).hp < 5000 && U(t).hp == 5000); order_unit(u, COMMAND_SMART, 20, 20, t); tick(900); CHECK(U(t).hp < 5000);
	// a wall is only built in a match
	clean(); flat(10, 10); memset(g->allowed, 0xff, sizeof(g->allowed)); u = at(2 + race, me, 14, 20); SEL(u); g->page = 1; draw_screen(); CHECK(slot(COMMAND_PLACE, UNIT_WALL + race) == 8);
	memset(g->seen, 0xff, sizeof(g->seen)); state.net.active = true; state.net.humans = (uint8_t)(1 << me); state.net.side[me] = (uint8_t)race; draw_screen(); n = slot(COMMAND_PLACE, UNIT_WALL + race); CHECK(n == 7); shot(race ? "g_page1.ppm" : "g_page0.ppm");
	action_t a = { .kind = DO_BUILD, .player = (uint8_t)me, .arg = (uint8_t)(UNIT_WALL + race), .x = 18, .y = 20, .target = -1, .count = 1 }; a.unit[0] = (uint16_t)u; const int gold = g->gold[me]; execute(&a); state.net.active = false; CHECK(U(u).order == ORDER_BUILD); n = 0; while (!wall_at(18, 20) && n++ < 1500) { tick(1); if (n == 250) shot(race ? "g_site1.ppm" : "g_site0.ppm"); } printf("wall after %d ticks gold %d\n", n, gold - g->gold[me]); CHECK(wall_at(18, 20) == race + 1 && gold - g->gold[me] == 20 && !U(u).hidden && U(u).order == ORDER_STOP);
	state.net.active = true; a.x = 19; execute(&a); state.net.active = false; n = 0; while (!wall_at(19, 20) && n++ < 1500) tick(1); CHECK(n < 1500); int left = 0; for (int k = 0; k < g->units; k++) left += g->unit[k].used; CHECK(left == 1); g->page = 0; shot(race ? "g_done1.ppm" : "g_done0.ppm"); state.net.active = false; }
	printf("failed %d\n", failed); return failed != 0; }
