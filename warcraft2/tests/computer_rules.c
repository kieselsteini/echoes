// Computers research what their list asks for, but soldiers come first. They tear down walls, their catapults spare friends and tankers know the best platform.
#include "test.h"

static void clear_units(void) { for (int i = 0; i < state.game.units; i++) if (state.game.unit[i].used) remove_unit(i); }
static void fill(const int left, const int top, const int right, const int bottom, const uint16_t tile) {
	auto g = &state.game;
	for (int y = top; y < bottom; y++) for (int x = left; x < right; x++) { g->map[y * g->width + x] = tile; g->look[y * g->width + x] = (uint16_t)tile_mega(tile); }
}

int main(int argc, char **argv) {
	(void)argc;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.fog = 0; state.settings.tips = 0;
	auto g = &state.game;

	// ---- the numbers of the build list, from the tables of the original
	static const struct { uint8_t entry, id[2]; } TABLE[] = {
		{ 128, { 4, 6 } }, { 130, { 24, 28 } }, { 131, { 27, 31 } }, { 132, { 25, 29 } }, { 133, { 26, 30 } }, { 134, { 0, 2 } }, { 136, { 8, 10 } }, { 138, { 22, 20 } },
		{ 140, { 12, 14 } }, { 142, { 16, 18 } }, { 144, { 33, 32 } }, { 145, { 35, 44 } }, { 146, { 36, 50 } }, { 147, { 37, 45 } }, { 148, { 39, 48 } }, { 149, { 40, 47 } },
		{ 150, { 41, 49 } }, { 151, { 42, 51 } },
	};
	for (int k = 0; k < (int)SDL_arraysize(TABLE); k++) for (int side = 0; side < 2; side++) CHECK(RESEARCHES[listed_research(TABLE[k].entry)].id[side] == TABLE[k].id[side]);

	state.mission = 4;
	start_map(mission_map(0), 0); set_screen(SCREEN_GAME); g->cheats |= CHEAT_NEVER;
	int foe = -1;
	for (int i = 0; i < PLAYERS; i++) { if (g->computer[i].active) foe = i; g->computer[i].active = false; }
	CHECK(foe >= 0);
	const int me = g->player, side = g->computer[foe].side;
	uint8_t *var = g->computer[foe].var;

	// ---- the lumber mill waits for the first archer
	clear_units(); fill(0, 0, g->width, g->height, TILE_GRASS); label_map();
	const int mill = add_unit(UNIT_MILL + side, foe, 30, 30);
	add_unit(UNIT_BARRACKS + side, foe, 34, 30); add_unit(UNIT_HALL + side, foe, 38, 30);
	g->unit[mill].wait = 0xffff * AI_PACE; g->pace[foe] = 0;
	g->gold[foe] = g->lumber[foe] = g->oil[foe] = 60000;
	memset(var, 0, AI_VARS); var[AI_ARCHERS] = 2;
	CHECK(advance(foe, 128, false) && !g->unit[mill].research);
	add_unit(UNIT_ARCHER + side, foe, 30, 40);
	CHECK(advance(foe, 128, false) && g->unit[mill].research);
	memset(var, 0, AI_VARS); var[AI_KNIGHTS] = 1; var[AI_FOOTMEN] = 1;
	CHECK(holds_back(foe, UNIT_SMITH) && holds_back(foe, UNIT_CHURCH) && holds_back(foe, UNIT_AVIARY));
	add_unit(UNIT_FOOTMAN + side, foe, 32, 40);
	CHECK(!holds_back(foe, UNIT_SMITH) && holds_back(foe, UNIT_CHURCH) && !holds_back(foe, UNIT_AVIARY));

	// ---- walls: the enemy is behind a ring of them, footmen, archers and catapults of a computer get through
	for (int k = 0; k < 6; k++) {
		static const int TYPES[] = { UNIT_FOOTMAN, UNIT_ARCHER, UNIT_BALLISTA };
		clear_units(); fill(0, 0, g->width, g->height, TILE_GRASS); label_map();
		add_unit(UNIT_FARM, me, 5, 5);
		const bool open = k >= 3; // with a gap they walk around
		for (int y = 18; y <= 34; y++) for (int x = 18; x <= 34; x++) if (SDL_min(SDL_min(x - 18, 34 - x), SDL_min(y - 18, 34 - y)) < 1 && !(open && x >= 24 && x <= 27 && y == 34)) raise_wall(x, y, 1);
		const int target = add_unit(UNIT_FARM, me, 26, 26), u = add_unit(TYPES[k % 3] + side, foe, 26, 8);
		g->computer[foe].active = true; memset(var, 0, AI_VARS); g->computer[foe].wait = UINT32_MAX; // only the plans, no script
		int walls = 0, left = 0;
		for (int y = 0; y < g->height; y++) for (int x = 0; x < g->width; x++) walls += wall_at(x, y) != 0;
		CHECK(set_plan(u, PLAN_ATTACK, 26, 26));
		bool torn = false;
		int ticks = 0;
		const int hp = g->unit[target].hp;
		for (; ticks < TICK_RATE * 240 && g->unit[target].used && g->unit[target].hp == hp; ticks++) {
			update_game();
			torn |= g->unit[u].order == ORDER_WALL;
		}
		for (int y = 0; y < g->height; y++) for (int x = 0; x < g->width; x++) left += wall_at(x, y) != 0;
		printf("walls %d: %d of %d left, hit after %d ticks\n", k, left, walls, ticks);
		CHECK(torn == !open && (open ? left == walls : left < walls) && (!g->unit[target].used || g->unit[target].hp < hp));
		g->computer[foe].active = false;
	}

	// ---- soldiers of the player leave walls alone
	clear_units(); fill(0, 0, g->width, g->height, TILE_GRASS); label_map();
	for (int y = 0; y < g->height; y++) raise_wall(20, y, 2);
	const int man = add_unit(UNIT_FOOTMAN, me, 10, 10);
	add_unit(UNIT_FARM, foe, 30, 10);
	set_order(&g->unit[man], ORDER_MOVE, 30, 14, -1);
	for (int k = 0; k < TICK_RATE * 30; k++) { update_game(); CHECK(g->unit[man].order != ORDER_WALL); }

	// ---- a catapult stops if friends come close to its target, but obeys the player
	for (int own = 0; own < 2; own++) for (int eager = 0; eager < 2; eager++) {
		clear_units(); fill(0, 0, g->width, g->height, TILE_GRASS); label_map();
		const int p = own ? foe : me, q = own ? me : foe, friends = own ? 3 : 1;
		const int c = add_unit(UNIT_BALLISTA, p, 20, 20), t = add_unit(UNIT_FARM, q, 26, 20);
		for (int n = 0; n <= friends; n++) {
			set_order(&g->unit[c], ORDER_ATTACK, 26, 20, t); g->unit[c].eager = eager;
			follow_attack(c);
			CHECK((g->unit[c].order == ORDER_ATTACK) == (n < friends || (!own && !eager)));
			add_unit(UNIT_FOOTMAN, p, 25, 19 + n);
		}
	}

	// ---- tankers: the platform close to the harbor, a new one only without oil
	clear_units(); fill(0, 0, g->width, g->height, TILE_GRASS); fill(10, 10, 60, 40, 0x10); label_map();
	add_unit(UNIT_SHIPYARD + side, foe, 12, 8);
	const int tanker = add_unit(UNIT_TANKER + side, foe, 50, 20);
	const int near = add_unit(UNIT_PLATFORM + side, foe, 20, 20), far = add_unit(UNIT_PLATFORM + side, foe, 54, 20), patch = add_unit(UNIT_PATCH, NEUTRAL, 40, 30);
	g->unit[near].value = g->unit[far].value = 5000; g->unit[patch].value = 5000;
	for (int k = 0; k < 4; k++) add_unit(UNIT_TANKER + side, foe, 30 + 2 * k, 14);
	drill(foe, tanker);
	CHECK(g->unit[tanker].order == ORDER_HARVEST && g->unit[tanker].target == near);
	g->unit[near].value = 0; halt(&g->unit[tanker]); drill(foe, tanker);
	CHECK(g->unit[tanker].target == far);
	g->unit[far].value = 0; halt(&g->unit[tanker]); drill(foe, tanker);
	CHECK(g->unit[tanker].order == ORDER_BUILD && g->unit[tanker].tx == 40 && g->unit[tanker].ty == 30);
	printf("failed %d\n", failed);
	return 0;
}
