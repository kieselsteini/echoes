// The rules of a fight: the choice of the target, upgrades against armor, the pace of the towers and the strength of walls.
#include "test.h"

static void clear_units(void) { for (int i = 0; i < state.game.units; i++) if (state.game.unit[i].used) remove_unit(i); }

int main(int argc, char **argv) {
	(void)argc;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.fog = 0; state.settings.tips = 0;
	auto g = &state.game;
	state.mission = 4;
	start_map(mission_map(0), 0); set_screen(SCREEN_GAME); g->cheats |= CHEAT_NEVER;
	for (int i = 0; i < PLAYERS; i++) g->computer[i].active = false;
	clear_units();
	const int x = 20, y = 20;
	int foe = 0;
	for (int v = y; v < y + 14; v++) for (int w = x; w < x + 14; w++) { // a meadow
		g->map[v * g->width + w] = TILE_GRASS; g->look[v * g->width + w] = (uint16_t)tile_mega(TILE_GRASS);
	}
	const int me = g->player;
	while (foe == me || !is_foe(me, &(unit_t){ .owner = (uint8_t)foe })) foe++;

	// ---- damage
	unit_t a = { .used = true, .type = UNIT_FOOTMAN, .owner = (uint8_t)me };
	CHECK(might_of(&a, 0) == 9 && might_of(&a, 2) == 7 && might_of(&a, 20) == 3);
	g->researched[me] = 3ull << UP_SWORDS | 1ull << UP_ARROWS;
	CHECK(might_of(&a, 0) == 13 && might_of(&a, 8) == 5 && might_of(&a, 20) == 3); // swords do not get through a house
	a.bloodlust = 1; CHECK(might_of(&a, 20) == 6); a.bloodlust = 0;
	a.type = UNIT_RANGER;
	CHECK(might_of(&a, 0) == 10 && might_of(&a, 20) == 7);
	g->researched[me] |= 1ull << UP_MARKSMEN;
	CHECK(might_of(&a, 0) == 10 && might_of(&a, 20) == 10); // nothing stops these arrows
	g->researched[me] = 0;
	int low = 999, high = 0;
	for (int i = 0; i < 1000; i++) { const int h = vary(9); low = SDL_min(low, h); high = SDL_max(high, h); }
	CHECK(low == 5 && high == 10);
	CHECK(vary(0) >= 0 && vary(0) <= 1);

	// ---- targets
	const int bow = add_unit(UNIT_ARCHER, me, x + 5, y + 5);
	const int peon = add_unit(UNIT_PEON, foe, x + 6, y + 5);
	unit_t *u = &g->unit[bow];
	CHECK(find_enemy(u, 6, -1) == peon);
	const int farm = add_unit(UNIT_FARM + 1, foe, x + 5, y + 3);
	CHECK(find_enemy(u, 6, -1) == peon); // workers are worth more than farms
	const int grunt = add_unit(UNIT_FOOTMAN + 1, foe, x + 8, y + 5);
	CHECK(find_enemy(u, 6, -1) == grunt); // soldiers come before what is closer
	const int far = add_unit(UNIT_CATAPULT, foe, x + 11, y + 5);
	CHECK(find_enemy(u, 6, -1) == grunt); // out of reach
	const int near = add_unit(UNIT_CATAPULT, foe, x + 5, y + 8);
	CHECK(find_enemy(u, 6, -1) == near); // the most dangerous one in reach
	CHECK(find_enemy(u, 6, near) == near && find_enemy(u, 6, peon) == near);
	u->type = UNIT_BALLISTA;
	for (int i = 0; i < 2; i++) remove_unit(i ? far : near);
	remove_unit(grunt); remove_unit(farm);
	CHECK(find_enemy(u, 6, -1) == -1); // too close for a rock
	u->type = UNIT_ARCHER;
	// a fight which the unit has started changes its target, an order of the player does not
	for (int order = 0; order < 2; order++) {
		set_order(u, ORDER_ATTACK, u->x, u->y, peon); u->eager = !order;
		g->unit[peon].hp = 30;
		const int late = add_unit(UNIT_FOOTMAN + 1, foe, x + 8, y + 5);
		for (int k = 0; k < 9; k++) { g->tick++; follow_attack(bow); }
		CHECK(u->target == (order ? peon : late));
		remove_unit(late);
	}
	clear_units();

	// ---- towers
	for (int kind = 0; kind < 2; kind++) {
		add_unit(kind ? UNIT_CANNON_TOWER : UNIT_GUARD_TOWER, me, x + 2, y + 2);
		const int goal = add_unit(UNIT_FARM + 1, foe, x + 6, y + 2);
		int shots = 0;
		for (int k = 0; k < 600; k++) {
			g->unit[goal].hp = 400;
			for (int m = 0; m < MISSILES_MAX; m++) shots += g->missile[m].used && !g->missile[m].age && g->missile[m].source != goal;
			update_game();
		}
		printf("tower %d: %d shots\n", kind, shots);
		CHECK(kind ? shots >= 3 && shots <= 5 : shots >= 9 && shots <= 11);
		clear_units();
		memset(g->missile, 0, sizeof(g->missile));
	}

	// ---- walls: two times 20 cracks, a quarter of the damage each
	raise_wall(x + 5, y + 5, 2);
	const uint16_t whole = g->look[(y + 5) * g->width + x + 5];
	for (int i = 0; i < 9; i++) crack_wall(x + 5, y + 5, 8);
	CHECK(g->look[(y + 5) * g->width + x + 5] == whole);
	crack_wall(x + 5, y + 5, 255); // what is too much does not count for the second half
	CHECK(g->look[(y + 5) * g->width + x + 5] != whole && wall_at(x + 5, y + 5));
	for (int i = 0; i < 19; i++) crack_wall(x + 5, y + 5, 1);
	CHECK(wall_at(x + 5, y + 5));
	crack_wall(x + 5, y + 5, 1);
	CHECK(!wall_at(x + 5, y + 5));

	// ---- idle units look around, catapults do not
	const int idle = add_unit(UNIT_FOOTMAN, me, x + 3, y + 3), rock = add_unit(UNIT_BALLISTA, me, x + 8, y + 8);
	const int dir = g->unit[rock].dir;
	int turns = 0;
	for (int k = 0, old = g->unit[idle].dir; k < 6400; k++) { update_game(); turns += g->unit[idle].dir != old; old = g->unit[idle].dir; }
	printf("%d turns\n", turns);
	CHECK(turns >= 6 && turns <= 45 && g->unit[rock].dir == dir);
	clear_units();

	// ---- pictures: a tower which becomes a better one and a mine with a worker inside
	const int tower = add_unit(UNIT_TOWER, me, x + 2, y + 2), mine = add_unit(UNIT_MINE, NEUTRAL, x + 7, y + 5), man = add_unit(UNIT_PEASANT, me, x + 1, y + 6);
	g->unit[mine].value = 10000;
	memset(g->explored, 1, sizeof(g->explored));
	move_camera((x - 1) * TILE, (y - 1) * TILE);
	state.ui.fade = FADE_TICKS;
	shot("before.ppm");
	g->unit[tower].train = UNIT_GUARD_TOWER + 1;
	set_order(&g->unit[man], ORDER_HARVEST, g->unit[mine].x, g->unit[mine].y, mine); g->unit[man].mine = (int16_t)mine;
	CHECK(!is_loading(mine));
	for (int k = 0; k < 1000 && !g->unit[man].hidden; k++) { update_game(); g->unit[tower].timer = 1; }
	CHECK(g->unit[man].hidden && is_loading(mine));
	shot("after.ppm");
	printf("failed %d\n", failed);
	return 0;
}
