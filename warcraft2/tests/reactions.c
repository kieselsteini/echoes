// Units help each other and run away, workers share the trees, computers share out their workers and build ahead, the first view.
#include "test.h"

static void clear_units(void) { for (int i = 0; i < state.game.units; i++) if (state.game.unit[i].used) remove_unit(i); }

int main(int argc, char **argv) {
	(void)argc;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.fog = 0; state.settings.tips = 0;
	auto g = &state.game;

	// ---- the first view is around the start position of the map
	for (int m = 0; m < 28; m++) {
		state.mission = m / 2;
		start_map(mission_map(m & 1), m & 1);
		int x = -1, y = -1;
		find_start(pud_chunk(res(ARC_MAIN, mission_map(m & 1)), "UNIT"), g->player, &x, &y);
		CHECK(x >= 0 && x * TILE >= g->cam_x && x * TILE < g->cam_x + VIEW_W && y * TILE >= g->cam_y && y * TILE < g->cam_y + VIEW_H);
	}

	state.mission = 4;
	start_map(mission_map(0), 0); set_screen(SCREEN_GAME); g->cheats |= CHEAT_NEVER;
	computer_t script = {};
	int foe = 0;
	for (int i = 0; i < PLAYERS; i++) { if (g->computer[i].active) { script = g->computer[i]; foe = i; } g->computer[i].active = false; }
	CHECK(script.active);
	clear_units();
	const int me = g->player, x = 20, y = 20;
	for (int v = 0; v < 60; v++) for (int w = 0; w < 60; w++) { g->map[v * g->width + w] = TILE_GRASS; g->look[v * g->width + w] = (uint16_t)tile_mega(TILE_GRASS); }
	label_map();

	// ---- help: two tiles for the humans, thirteen for the computers
	for (int side = 0; side < 2; side++) {
		const int own = side ? foe : me, other = side ? me : foe;
		const int farm = add_unit(UNIT_FARM, own, x, y);
		const int range = side ? 13 : 2;
		const int near = add_unit(UNIT_FOOTMAN, own, x - range, y), far = add_unit(UNIT_FOOTMAN, own, x - range - 1, y);
		const int peasant = add_unit(UNIT_PEASANT, own, x, y + 2), busy = add_unit(UNIT_FOOTMAN, own, x + 1, y + 2), mage = add_unit(UNIT_MAGE, own, x, y - 1);
		const int bad = add_unit(UNIT_FOOTMAN, other, x + 2, y);
		set_order(&g->unit[busy], ORDER_MOVE, x + 9, y + 9, -1);
		hurt(&g->unit[bad], bad, farm, 1);
		CHECK(g->unit[near].order == ORDER_ATTACK && g->unit[near].target == bad);
		CHECK(g->unit[far].order == ORDER_STOP && g->unit[peasant].order == ORDER_STOP && g->unit[busy].order == ORDER_MOVE && g->unit[mage].order == ORDER_STOP);
		if (side) { // who has a goal only helps close to it
			halt(&g->unit[near]); g->plan[near].plan = PLAN_ATTACK;
			hurt(&g->unit[bad], bad, farm, 1);
			CHECK(g->unit[near].order == ORDER_STOP);
			g->plan[near] = (plan_t){};
		} else { // towers are up to the player
			halt(&g->unit[near]);
			const int tower = add_unit(UNIT_GUARD_TOWER, other, x + 4, y);
			hurt(&g->unit[tower], tower, farm, 1);
			CHECK(g->unit[near].order == ORDER_STOP);
		}
		clear_units();
	}

	// ---- flight
	for (int side = 0; side < 2; side++) {
		const int own = side ? foe : me, other = side ? me : foe;
		const int man = add_unit(UNIT_PEASANT, own, x, y), foot = add_unit(UNIT_FOOTMAN, own, x + 5, y + 5), mage = add_unit(UNIT_MAGE, own, x + 9, y);
		const int grunt = add_unit(UNIT_FOOTMAN, other, x - 1, y), dragon = add_unit(UNIT_GRYPHON, other, x + 4, y + 2), peon = add_unit(UNIT_PEON, other, x + 1, y);
		g->unit[grunt].dir = 2; g->unit[dragon].dir = 2; // to the right
		CHECK(DIR_X[2] == 1);
		hurt(&g->unit[dragon], dragon, foot, 1);
		CHECK(g->unit[foot].order == ORDER_MOVE && g->unit[foot].tx >= x + 7);
		hurt(&g->unit[grunt], grunt, man, 1);
		CHECK(g->unit[man].order == ORDER_MOVE && g->unit[man].tx >= x + 2 && g->unit[man].tx <= x + 9);
		hurt(&g->unit[grunt], grunt, mage, 1);
		CHECK(g->unit[mage].order == ORDER_MOVE);
		halt(&g->unit[man]);
		hurt(&g->unit[peon], peon, man, 1);
		CHECK(g->unit[man].order == ORDER_ATTACK && g->unit[man].target == peon);
		set_order(&g->unit[man], ORDER_HARVEST, x, y + 9, -1); // only the wood cutters of the humans leave their work
		hurt(&g->unit[grunt], grunt, man, 1);
		CHECK(g->unit[man].order == (side ? ORDER_HARVEST : ORDER_MOVE));
		set_order(&g->unit[foot], ORDER_STOP, 0, 0, -1);
		hurt(&g->unit[grunt], grunt, foot, 1);
		CHECK(g->unit[foot].order == ORDER_ATTACK && g->unit[foot].target == grunt);
		clear_units();
	}

	// ---- one worker for each tree
	for (int k = 0; k < 6; k++) g->map[(y + 6) * g->width + x + k * 2] = 0x70;
	CHECK(is_tree(x, y + 6) && is_tree(x + 10, y + 6));
	int men[4];
	for (int k = 0; k < 4; k++) { men[k] = add_unit(UNIT_PEASANT, me, x + k, y + 4); set_order(&g->unit[men[k]], ORDER_HARVEST, x + 2, y + 6, -1); g->unit[men[k]].mine = -1; }
	for (int k = 0; k < 600; k++) update_game();
	for (int k = 0; k < 4; k++) {
		CHECK(is_chopping(&g->unit[men[k]]));
		for (int n = 0; n < k; n++) CHECK(g->unit[men[k]].tx != g->unit[men[n]].tx);
	}
	clear_units();

	// ---- gold or lumber
	g->gold[foe] = 400; g->lumber[foe] = 0; CHECK(wanted_lumberjacks(foe, 4) == 0 && wanted_lumberjacks(foe, 6) == 3);
	g->gold[foe] = 1000; CHECK(wanted_lumberjacks(foe, 8) == 6);
	g->lumber[foe] = 500; CHECK(wanted_lumberjacks(foe, 8) == 4);
	g->gold[foe] = 900; CHECK(wanted_lumberjacks(foe, 8) == 0);
	g->gold[foe] = 9000; g->lumber[foe] = 2000; CHECK(wanted_lumberjacks(foe, 8) == 0);
	const int side = script.side;
	add_unit(UNIT_HALL + side, foe, 30, 30);
	const int away = add_unit(UNIT_MINE, NEUTRAL, 10, 30), close = add_unit(UNIT_MINE, NEUTRAL, 37, 30), empty = add_unit(UNIT_MINE, NEUTRAL, 30, 36);
	g->unit[away].value = g->unit[close].value = 1000; g->unit[empty].value = 0;
	const int worker = add_unit(UNIT_PEASANT + side, foe, 26, 31);
	gather(worker);
	CHECK(g->unit[worker].order == ORDER_HARVEST && g->unit[worker].target == close);
	g->lumber[foe] = 0;
	halt(&g->unit[worker]); gather(worker);
	CHECK(g->unit[worker].target == -1 && is_tree(g->unit[worker].tx, g->unit[worker].ty));

	// ---- farms before the food runs out and several buildings at the same time
	for (int k = 0; k < 7; k++) add_unit(UNIT_PEASANT + side, foe, 24 + k, 35);
	for (int k = 0; k < 2; k++) add_unit(UNIT_FARM + side, foe, 24 + 3 * k, 25); // 9 food for 8 units
	g->gold[foe] = g->lumber[foe] = 10000;
	g->computer[foe] = script; g->computer[foe].var[AI_BUILDS] = 0;
	CHECK(food_supply(foe) == 9 && food_used(foe) == 8);
	int builders = 0;
	for (int k = 0; k < 4; k++) build_next(foe);
	for (int i = 0; i < g->units; i++) builders += g->unit[i].used && g->unit[i].order == ORDER_BUILD && g->unit[i].build == UNIT_FARM + side;
	CHECK(builders == 1); // it makes up for the reserve
	for (int type = 1; type < AI_TYPES; type++) { // a script which starts with a building and has different ones
		load_computer(foe, type, side);
		if (!g->computer[foe].active) continue;
		bool other = false;
		int first = -1;
		for (int k = 0; k < 40; k++) {
			const int entry = (int)rd8(res(ARC_MAIN, ids->ai), (size_t)g->computer[foe].builds + (size_t)k);
			if (entry >= 128) break;
			if (first < 0 && entry != UNIT_HALL) first = entry;
			other |= first >= 0 && entry != first && entry != UNIT_HALL;
		}
		if (other) break;
	}
	CHECK(g->computer[foe].active);
	g->computer[foe].var[AI_BUILDS] = 40;
	for (int k = 0; k < 6; k++) build_next(foe);
	int sites = 0, hall = find_hall(foe, &g->unit[worker]);
	for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].order == ORDER_BUILD) {
		sites++;
		if (!is_shore(g->unit[i].build) && !is_hall(g->unit[i].build)) { // the grid around the hall
			const int step = (g->unit[i].build & ~1) == UNIT_FARM ? 2 : 6;
			CHECK((g->unit[i].tx - g->unit[hall].x) % step == 0 && (g->unit[i].ty - g->unit[hall].y) % step == 0);
		}
		for (int k = 0; k < i; k++) CHECK(!g->unit[k].used || g->unit[k].order != ORDER_BUILD || g->unit[k].build != g->unit[i].build);
	}
	printf("%d builders\n", sites);
	CHECK(sites >= 2);
	g->gold[foe] = info(UNIT_FARM)->gold; CHECK(!can_spare(foe, info(UNIT_FARM))); // the builders on their way need it
	clear_units();

	// ---- the mixture of the soldiers
	g->computer[foe].active = false;
	for (int k = 0; k < 5; k++) add_unit(UNIT_FARM + side, foe, 24 + 3 * k, 25);
	const int house = add_unit(UNIT_BARRACKS + side, foe, 30, 30);
	add_unit(UNIT_MILL + side, foe, 40, 40); add_unit(UNIT_SMITH + side, foe, 44, 40);
	uint8_t *var = g->computer[foe].var;
	memset(var, 0, AI_VARS); var[AI_FOOTMEN] = 3; var[AI_ARCHERS] = 3; var[AI_CATAPULTS] = 1;
	g->gold[foe] = g->lumber[foe] = 60000;
	int count[3] = {}, order[7] = {};
	for (int k = 0; k < 7; k++) {
		train_wanted(foe, house);
		const int type = (g->unit[house].train - 1) & ~1;
		order[k] = type; g->unit[house].train = 0;
		count[type == UNIT_FOOTMAN ? 0 : type == UNIT_ARCHER ? 1 : 2]++;
		add_unit(type + side, foe, 24 + k * 2, 44);
	}
	CHECK(order[0] == UNIT_FOOTMAN && order[1] == UNIT_ARCHER && count[0] == 3 && count[1] == 3 && count[2] == 1);
	printf("failed %d\n", failed);
	return 0;
}
