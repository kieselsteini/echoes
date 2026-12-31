#include "test.h"
static void begin(int m, int r) { auto g = &state.game; state.mission = m; start_map(mission_map(r), r); set_screen(SCREEN_GAME); g->dialog = 0; }
static void wipe(bool (*f)(const unit_t *)) { auto g = &state.game; for (int i = 0; i < g->units; i++) if (g->unit[i].used && f(&g->unit[i])) remove_unit(i); }
static bool foe(const unit_t *u) { return u->owner < 8 && u->owner != state.game.player && !u->escort; }
static bool foe_all(const unit_t *u) { return u->owner < 8 && u->owner != state.game.player; }
static bool foe_oil(const unit_t *u) { return foe_all(u) && is_refinery(u->type); }
static bool foe_fleet(const unit_t *u) { return foe_all(u) && (is_transport(u->type) || is_platform(u->type) || is_shipyard(u->type)); }
static bool foe_castle(const unit_t *u) { return foe_all(u) && (u->type | 1) == 91; }
static bool portal(const unit_t *u) { return u->type == UNIT_PORTAL; }
static bool stone(const unit_t *u) { return u->type == UNIT_RUNESTONE; }
static bool mine(const unit_t *u) { return u->owner == state.game.player; }
static bool escorts(const unit_t *u) { return u->escort; }
static bool heroes(const unit_t *u) { return is_hero(u->type); }
static int place_own(int type) { auto g = &state.game; for (int y = 0; y < g->height; y++) for (int x = 0; x < g->width; x++) { bool ok = true; const int n = info(type)->size; for (int v = 0; v < n && ok; v++) for (int u = 0; u < n; u++) if (!on_map(x + u, y + v) || !is_open(false, x + u, y + v)) { ok = false; break; } if (ok) return add_unit(type, g->player, x, y); } return -1; }
static int verdict(void) { state.game.dialog = 0; check_goal(); const int d = state.game.dialog; state.game.dialog = 0; return d == DIALOG_VICTORY ? 1 : d == DIALOG_DEFEAT ? -1 : 0; }
static int circle(void) { auto g = &state.game; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type == UNIT_CIRCLE) return i; return -1; }
static void bring(int i) { auto g = &state.game; const int c = circle(); occupy(i, false); g->unit[i].x = g->unit[c].x; g->unit[i].y = g->unit[c].y; g->unit[i].ox = g->unit[i].oy = 0; occupy(i, true); }
int main(int argc, char **argv) {
	state.core.running = true; state.music.track = -1; setvbuf(stdout, 0, _IONBF, 0);
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0; auto g = &state.game;
	for (int m = 0; m < 14; m++) for (int r = 0; r < 2; r++) {
		begin(m, r); const int goal = g->goal;
		int early = 0; for (int k = 0; k < TICK_RATE * 20 && !early; k++) { update_game(); if (g->dialog) early = g->dialog; }
		if (early) { failed++; printf("FAIL early end %s %d dialog %d tick %d\n", r ? "orc" : "human", m + 1, early, g->tick); }
		begin(m, r); CHECK(verdict() == 0);
		int won = 0;
		switch (goal) {
			case GOAL_TOWN: for (int k = 0; k < 4; k++) place_own(58 + r); CHECK(verdict() == 0); place_own(60 + r); won = verdict(); break;
			case GOAL_OIL: for (int k = 0; k < 4; k++) { CHECK(verdict() == 0); place_own(86 + r); } won = verdict(); break;
			case GOAL_REFINERIES: wipe(foe_oil); won = verdict(); break;
			case GOAL_UPRISING: wipe(foe_all); CHECK(verdict() == 0); place_own(90 + r); won = verdict(); break;
			case GOAL_FLEET: wipe(foe_fleet); won = verdict(); break;
			case GOAL_PORTAL: wipe(portal); won = verdict(); break;
			case GOAL_RUNESTONE: { for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type == UNIT_RUNESTONE) { int x, y; const bool ok = find_exit(&g->unit[i], r, &x, &y); CHECK(ok); add_unit(r, g->player, x, y); } CHECK(verdict() == 0); wipe(foe_castle); won = verdict(); begin(m, r); wipe(stone); CHECK(verdict() == -1); break; }
			case GOAL_LIBERATE: { int n = 0; wipe(foe); CHECK(verdict() == 0); for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].escort && !n) { int x, y; if (find_exit(&g->unit[i], r, &x, &y)) { add_unit(r, g->player, x, y); n++; } } verdict(); CHECK(g->freed > 0); for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->rescue[g->unit[i].owner]) g->unit[i].owner = (uint8_t)g->player; won = verdict(); break; }
			case GOAL_CIRCLE: case GOAL_HERO: case GOAL_TRAITORS: {
				int n = 0; for (int i = 0; i < g->units && !won; i++) if (g->unit[i].used && g->unit[i].escort) { if (goal == GOAL_HERO && !is_hero(g->unit[i].type)) continue; bring(i); g->unit[i].owner = (uint8_t)g->player; won = verdict(); n++; }
				CHECK(n == g->needed); begin(m, r); wipe(goal == GOAL_HERO ? heroes : escorts); CHECK(verdict() == -1); break; }
			case GOAL_ISLAND: {
				int places = 0, sites = 0; const int w = add_unit(3, g->player, 1, 1);
				memset(g->explored, 1, sizeof(g->explored));
				for (int y = 0; y < g->height; y++) for (int x = 0; x < g->width; x++) { if (can_build(73, x, y, w)) { const unit_t t = { .type = 73, .x = (int16_t)x, .y = (int16_t)y }; const int cd = abs(x - g->unit[circle()].x) + abs(y - g->unit[circle()].y); if (cd < 25) { sites++; places += on_island(&t); } } }
				printf("shipyard places near the circle %d, on the island %d\n", sites, places); CHECK(places > 0);
				bool yard = false, fort = false; for (int y = 0; y < g->height && !yard; y++) for (int x = 0; x < g->width && !yard; x++) { const unit_t t = { .type = 73, .x = (int16_t)x, .y = (int16_t)y }; if (can_build(73, x, y, w) && on_island(&t)) { add_unit(73, g->player, x, y); yard = true; } }
				CHECK(verdict() == 0); for (int y = 0; y < g->height && !fort; y++) for (int x = 0; x < g->width && !fort; x++) { const unit_t t = { .type = 91, .x = (int16_t)x, .y = (int16_t)y }; if (can_build(75, x, y, w) && on_island(&t)) { add_unit(91, g->player, x, y); fort = true; } } won = verdict(); break; }
			default: wipe(foe_all); won = verdict(); break;
		}
		if (won != 1) { failed++; printf("FAIL not won: %s %d goal %d\n", r ? "orc" : "human", m + 1, goal); }
		begin(m, r); wipe(mine); if (verdict() != -1) { failed++; printf("FAIL no defeat %s %d\n", r ? "orc" : "human", m + 1); }
	}
	begin(5, 0); wipe(foe_all); CHECK(verdict() == 1);
	// the uprising
	begin(7, 0); g->cheats |= CHEAT_NEVER; int first = -1, rebels = 0, hurt = 0, town = 0;
	for (int i = 0; i < g->units; i++) if (g->unit[i].used) { rebels += g->unit[i].owner == 4 && g->unit[i].type == 16; town += g->unit[i].owner == 2; }
	for (int k = 0; k < TICK_RATE * 180; k++) { update_game(); if (first < 0) for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == 4 && g->unit[i].order == ORDER_ATTACK) first = g->tick; if (g->tick == TICK_RATE * 5) { for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == 4) { move_camera(g->unit[i].x * TILE - 224, g->unit[i].y * TILE - 224); break; } memset(g->explored, 1, sizeof(g->explored)); memset(g->visible, 1, sizeof(g->visible)); shot("up.ppm"); } }
	int left = 0, townleft = 0; for (int i = 0; i < g->units; i++) if (g->unit[i].used && !g->unit[i].dying) { left += g->unit[i].owner == 4; townleft += g->unit[i].owner == 2; hurt += g->unit[i].owner == 2 && g->unit[i].hp < unit_info(&g->unit[i])->hp; }
	printf("rebels %d first attack at tick %d, left %d, town %d -> %d, hurt %d\n", rebels, first, left, town, townleft, hurt); CHECK(rebels == 7 && first > 0 && first < TICK_RATE * 10);
	for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type == 75 + 0) {}
	// Lothar
	begin(12, 0); g->cheats |= CHEAT_NEVER; int dead = 0; for (int k = 0; k < TICK_RATE * 240 && !dead; k++) { update_game(); bool here = false; for (int i = 0; i < g->units; i++) here |= g->unit[i].used && !g->unit[i].dying && g->unit[i].type == 50; if (!here) dead = g->tick; }
	printf("Lothar dies at tick %d (%d s)\n", dead, dead / TICK_RATE);
	// a town hall brings its town along
	begin(4, 0); { int before = 0, after = 0; for (int i = 0; i < g->units; i++) before += g->unit[i].used && g->unit[i].owner == 0; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type == 74 && g->unit[i].owner == 0) { int x, y; if (find_exit(&g->unit[i], 0, &x, &y)) add_unit(0, g->player, x, y); break; } rescue_units(); for (int i = 0; i < g->units; i++) after += g->unit[i].used && g->unit[i].owner == 0; printf("town %d -> %d\n", before, after); CHECK(before && !after); }
	// eight colours
	begin(0, 0); memset(g->explored, 1, sizeof(g->explored)); memset(g->visible, 1, sizeof(g->visible)); { int n = 0; for (int y = 8; y < 32 && n < 8; y++) for (int x = 6; x < 20 && n < 8; x += 2) if (is_open(false, x, y) && is_open(false, x + 1, y)) { add_unit(n & 1 ? 7 : 6, n, x, y); n++; if (n == 1) move_camera(x * TILE - 60, y * TILE - 60); } } shot("col.ppm");
	printf("goals failed %d\n", failed); close_archives(); return failed != 0;
}
