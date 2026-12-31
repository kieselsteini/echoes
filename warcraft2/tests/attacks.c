// the plans of the computer players: guards, waves, retreat, the last stand, transports and the pace of the training
#include "test.h"
static void quiet_map(int mission, int race) {
	auto g = &state.game;
	state.mission = mission; start_map(mission_map(race), race); set_screen(SCREEN_GAME); g->dialog = 0; state.ui.fade = FADE_TICKS;
	for (int i = 0; i < PLAYERS; i++) g->computer[i].active = false;
	g->cheats |= CHEAT_NEVER;
}
static void advance_game(int ticks) { for (int t = 0; t < ticks; t++) { state.game.dialog = 0; state.input.x = 300; state.input.y = 200; update_game(); } }
static void clear_map(void) { auto g = &state.game; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type != UNIT_MINE && g->unit[i].type != UNIT_PATCH) remove_unit(i); }
static bool part[MAP_MAX * MAP_MAX], parted; // only ground which is connected
// free ground close to a tile
static int settle(int type, int owner, int x, int y) {
	auto g = &state.game;
	for (int r = 0; r < 30; r++) for (int v = y - r; v <= y + r; v++) for (int u = x - r; u <= x + r; u++) {
		if (SDL_max(abs(u - x), abs(v - y)) != r || !on_map(u, v) || (parted && !part[v * g->width + u])) continue;
		if (on_grid(type) && (u | v) & 1) continue;
		if (is_building(type)) { bool ok = true; for (int k = 0; k < info(type)->size * info(type)->size; k++) { const int a = u + k % info(type)->size, b = v + k / info(type)->size; ok &= on_map(a, b) && is_ground(a, b) && !g->occupied[b * g->width + a]; } if (!ok) continue; }
		else if (!can_stand(type, u, v)) continue;
		return add_unit(type, owner, u, v);
	}
	return -1;
}
static int count_plan(int owner, int plan) { int n = 0; auto g = &state.game; for (int i = 0; i < g->units; i++) n += g->unit[i].used && !g->unit[i].dying && g->unit[i].owner == owner && g->plan[i].plan == plan; return n; }

int main(int argc, char **argv) {
	(void)argc;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0; state.settings.fog = 0;
	auto g = &state.game;
	// ---- land: the largest one with a hall for each side
	int me = 0, foe = 0, ax = -1, ay = 0, bx = 0, by = 0;
	for (int m = 0; m < MISSIONS * 2 && SDL_max(abs(bx - ax), abs(by - ay)) < 45; m++) {
		quiet_map(m / 2, m & 1); clear_map(); label_map(); parted = false;
		me = g->player; foe = me == 1 ? 2 : 1;
		int seed = 0;
		for (int k = 0, most = 0; k < g->width * g->height; k += 97) { // the largest part without trees between
			int n = 0; flood_ground(k % g->width, k / g->width, 0); for (int i = 0; i < g->width * g->height; i++) n += reached[i];
			if (n > most) { most = n; seed = k; }
		}
		flood_ground(seed % g->width, seed / g->width, 0); ax = -1; memcpy(part, reached, sizeof(part)); parted = true;
		for (int k = 0; k < g->width * g->height; k++) { // the first and the last open place
			const int x = k % g->width, y = k / g->width; bool open = x > 5 && y > 5 && x < g->width - 9 && y < g->height - 9;
			for (int j = 0; j < 121 && open; j++) open = reached[(y - 5 + j / 11) * g->width + x - 5 + j % 11];
			if (!open) continue;
			if (ax < 0) { ax = x; ay = y; }
			bx = x; by = y;
		}
		printf("map %d: %d,%d to %d,%d\n", m, ax, ay, bx, by);
	}
	g->computer[foe] = (computer_t){ .active = true, .side = 1, .pc = 0 }; g->pace[foe] = 0; g->nation[foe] = 1;
	g->computer[foe].wait = UINT32_MAX; // no script
	const int home = settle(UNIT_HALL, me, ax, ay), base = settle(UNIT_HALL + 1, foe, bx, by), hut = settle(UNIT_BARRACKS + 1, foe, bx, by), farm = settle(UNIT_FARM + 1, foe, bx, by), farm2 = settle(UNIT_FARM + 1, foe, bx, by);
	CHECK(home >= 0 && base >= 0 && hut >= 0 && farm >= 0 && farm2 >= 0);
	const int far = settle(UNIT_PEASANT, me, (ax * 2 + bx) / 3, (ay * 2 + by) / 3); (void)far;
	int early = settle(UNIT_FOOTMAN + 1, foe, bx, by); g->tick = 0; label_map(); weigh_regions(); first_plan(early);
	CHECK(g->plan[early].x == g->unit[early].x && g->plan[early].plan == PLAN_GUARD);
	g->tick = 3000;
	int grunt[8]; for (int k = 0; k < 8; k++) grunt[k] = settle(UNIT_FOOTMAN + 1, foe, bx, by);
	advance_game(31); CHECK(count_plan(foe, PLAN_GUARD) == 9);
	CHECK(unit_distance(&g->unit[base], g->plan[grunt[0]].x, g->plan[grunt[0]].y, 1) >= 5);
	advance_game(1500); { int there = 0; for (int k = 0; k < 8; k++) there += unit_distance(&g->unit[grunt[k]], g->plan[grunt[k]].x, g->plan[grunt[k]].y, 1) < 6; printf("at the post %d\n", there); CHECK(there >= 6); }
	// two waves of three
	auto var = g->computer[foe].var;
	var[AI_SOLDIERS] = 3; var[AI_SOLDIERS_ON] = 2; var[AI_ATTACK] = 1; advance_game(30); CHECK(count_plan(foe, PLAN_ATTACK) == 6 && count_plan(foe, PLAN_GUARD) == 3 && !var[AI_ATTACK]);
	int hp = g->unit[home].hp; for (int t = 0; t < 20000 && g->unit[home].used && g->unit[home].hp == hp; t += 30) advance_game(30);
	CHECK(!g->unit[home].used || g->unit[home].hp < hp); printf("attack after %d ticks\n", g->tick);
	// outnumbered guards go back
	for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type == UNIT_FOOTMAN + 1) remove_unit(i);
	const int guard = settle(UNIT_FOOTMAN + 1, foe, (ax + bx) / 2, (ay + by) / 2); set_plan(guard, PLAN_GUARD, g->unit[base].x, g->unit[base].y);
	int knights[5]; for (int k = 0; k < 5; k++) { knights[k] = settle(UNIT_KNIGHT, me, g->unit[guard].x, g->unit[guard].y); }
	set_order(&g->unit[guard], ORDER_ATTACK, 0, 0, knights[0]); weigh_regions(); CHECK(is_outnumbered(&g->unit[guard])); follow_plan(guard); CHECK(g->unit[guard].order == ORDER_MOVE);
	for (int k = 0; k < 5; k++) remove_unit(knights[k]);
	// pace: a building waits before it trains, some never do
	g->gold[foe] = g->lumber[foe] = 5000; var[AI_FOOTMEN] = 9; load_computer(5, 3, 1); g->computer[5].active = false; g->pace[foe] = g->pace[5];
	g->unit[hut].wait = 0; advance_game(30 * 20); CHECK(!g->unit[hut].train); for (int t = 0; t < 2400 && !g->unit[hut].train; t += 30) advance_game(30); printf("trained %d\n", g->unit[hut].train); CHECK(g->unit[hut].train);
	load_computer(5, 1, 1); g->computer[5].active = false; g->pace[foe] = g->pace[5]; g->unit[hut].train = 0; g->unit[hut].wait = 1 << 20; CHECK(!is_rested(foe, &g->unit[hut]));
	// the last stand
	var[AI_FOOTMEN] = 0; const int worker = settle(UNIT_PEON, foe, bx, by), other = settle(UNIT_PEON, foe, bx, by), last = settle(UNIT_FOOTMAN + 1, foe, bx, by); advance_game(31);
	CHECK(g->plan[last].plan == PLAN_GUARD); settle(UNIT_HALL, me, ax, ay);
	remove_building(farm); advance_game(30); CHECK(g->plan[last].plan == PLAN_GUARD);
	remove_building(farm2); advance_game(31); printf("houses %d, plan %d, order %d, victim %d\n", g->houses[foe], g->plan[last].plan, g->unit[worker].order, choose_victim(foe)); CHECK(g->plan[last].plan == PLAN_ATTACK && (g->unit[worker].order == ORDER_MOVE || g->unit[other].order == ORDER_MOVE)); // one of them may build

	// ---- islands: a mission where the player and the computer live on different land
	int done = 0; parted = false;
	for (int m = 2; m < MISSIONS && !done; m++) for (int race = 0; race < 2 && !done; race++) {
		quiet_map(m, race); label_map();
		const int p = g->player; int hall = -1, isle = -1, sea = 0, sx = 0, sy = 0;
		for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == p && is_building(g->unit[i].type) && land_at(g->unit[i].x, g->unit[i].y)) hall = i;
		if (hall < 0) continue;
		for (int i = 0; i < g->units && isle < 0; i++) { const unit_t *b = &g->unit[i]; if (b->used && b->owner < 8 && b->owner != p && is_hall(b->type) && is_foe(p, b) && land_at(b->x, b->y) != land_at(g->unit[hall].x, g->unit[hall].y)) isle = i; }
		if (isle < 0) continue;
		const int e = g->unit[isle].owner, hx = g->unit[hall].x, hy = g->unit[hall].y, ix = g->unit[isle].x, iy = g->unit[isle].y;
		clear_map();
		for (int k = 0; k < g->width * g->height && !sea; k++) { // a sea which touches both
			if (!sea_id[k]) continue;
			unit_t boat = { .type = UNIT_TRANSPORT, .x = (int16_t)(k % g->width), .y = (int16_t)(k / g->width) }; int x, y;
			flood_ground(ix, iy, 4); if (!find_shore(&boat, ix, iy, 0, &x, &y)) continue;
			sx = x; sy = y; flood_ground(hx, hy, 4); if (find_shore(&boat, hx, hy, 0, &x, &y)) sea = sea_id[k];
		}
		if (!sea) continue;
		printf("mission %d race %d\n", m, race); done = 1;
		g->computer[e] = (computer_t){ .active = true, .side = (uint8_t)(!race), .wait = UINT32_MAX }; g->pace[e] = 0; var = g->computer[e].var;
		CHECK(settle(UNIT_HALL, p, hx, hy) >= 0 && settle(UNIT_HALL, e, ix, iy) >= 0);
		const int boat = settle(UNIT_TRANSPORT, e, sx, sy), ship = settle(UNIT_DESTROYER, e, sx + 4, sy); CHECK(boat >= 0 && ship >= 0);
		int man[8]; for (int k = 0; k < 8; k++) man[k] = settle(UNIT_FOOTMAN, e, ix, iy);
		g->tick = 3000; advance_game(31); var[AI_SHIPS] = 1; var[AI_SOLDIERS] = 8; var[AI_SOLDIERS_ON] = 1; var[AI_ATTACK] = 1; advance_game(31);
		CHECK(count_plan(e, PLAN_ATTACK) == 8 && g->plan[man[0]].lost);
		int most = 0, landed = 0, escort = 0;
		for (int t = 0; t < 30000 && landed < 8; t += 30) {
			advance_game(30); most = SDL_max(most, cargo(boat)); escort |= g->plan[ship].plan == PLAN_ESCORT; landed = 0;
			for (int k = 0; k < 8; k++) landed += g->unit[man[k]].used && !g->unit[man[k]].hidden && land_at(g->unit[man[k]].x, g->unit[man[k]].y) == land_at(hx, hy);
		}
		printf("landed %d of 8, cargo %d, tick %d\n", landed, most, g->tick); CHECK(landed == 8 && most == CARGO_MAX && escort);
		int foes = 1; for (int t = 0; t < 20000 && foes; t += 30) { advance_game(30); foes = 0; for (int i = 0; i < g->units; i++) foes += g->unit[i].used && !g->unit[i].dying && g->unit[i].owner == p; }
		CHECK(!foes);
	}
	CHECK(done);
	// ---- a save keeps the plans, an old one has none
	save_t h = { .version = 2 }; CHECK(save_size(&h) < sizeof(state.game)); h.version = SAVE_VERSION; CHECK(save_size(&h) == sizeof(state.game));
	printf("failed %d\n", failed);
	return failed != 0;
}
