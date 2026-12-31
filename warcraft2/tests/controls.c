// selection with shift and alt, portraits, single passengers, formations and convoys
#include "test.h"
static void run(int ticks) { while (ticks--) { update_game(); state.game.dialog = 0; } }
static bool chosen(int i) { return is_selected(i); }
static void at(int i, int *x, int *y) { const unit_t *u = &state.game.unit[i]; *x = u->x * TILE + u->ox + 16 - state.game.cam_x + VIEW_X; *y = u->y * TILE + u->oy + 16 - state.game.cam_y + VIEW_Y; }
static void pick(int i, SDL_Keymod mod) { int x, y; at(i, &x, &y); SDL_SetModState(mod); click(x, y); SDL_SetModState(SDL_KMOD_NONE); }
static void drag(int x1, int y1, int x2, int y2, SDL_Keymod mod) { SDL_SetModState(mod); mouse(x1, y1); handle_button(true, true); mouse(x2, y2); handle_button(true, false); SDL_SetModState(SDL_KMOD_NONE); }
static void portrait(int slot, SDL_Keymod mod) { SDL_SetModState(mod); click(9 + slot % 3 * 56 + 20, 169 + slot / 3 * 54 + 20); SDL_SetModState(SDL_KMOD_NONE); }
static void put_unit(int i, int x, int y) { unit_t *u = &state.game.unit[i]; occupy(i, false); u->x = (int16_t)x; u->y = (int16_t)y; u->ox = u->oy = 0; set_order(u, ORDER_STOP, 0, 0, -1); occupy(i, true); }
static bool near(int a, int b) { const unit_t *t = &state.game.unit[b]; return unit_distance(&state.game.unit[a], t->x, t->y, unit_info(t)->size) <= 1; }

int main(int argc, char **argv) {
	(void)argc;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.fog = 0; state.settings.tips = 0; state.settings.war1_mouse = 0;
	auto g = &state.game;
	state.mission = 13; start_map(mission_map(0), 0); set_screen(SCREEN_GAME); g->dialog = 0; state.ui.fade = FADE_TICKS;
	for (int i = 0; i < PLAYERS; i++) g->computer[i].active = false;
	for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type != UNIT_MINE) remove_unit(i);
	g->cheats |= CHEAT_NEVER; memset(g->explored, 1, sizeof(g->explored));
	// a meadow
	int left = -1, top = -1;
	for (int y = 2; y < g->height - 14 && left < 0; y++) for (int x = 2; x < g->width - 14 && left < 0; x++) {
		bool ok = true;
		for (int v = 0; v < 12 && ok; v++) for (int u = 0; u < 13 && ok; u++) ok = can_stand(0, x + u, y + v);
		if (ok) { left = x; top = y; }
	}
	CHECK(left >= 0); if (left < 0) { printf("failed %d\n", failed); return 1; }
	g->cam_x = clampi(left * TILE, 0, g->width * TILE - VIEW_W); g->cam_y = clampi(top * TILE, 0, g->height * TILE - VIEW_H);
	int a = add_unit(0, g->player, left + 1, top + 1), b = add_unit(0, g->player, left + 3, top + 1), c = add_unit(4, g->player, left + 5, top + 1), d = add_unit(0, g->player, left + 1, top + 5);
	int farm = add_unit(UNIT_FARM, g->player, left + 9, top + 7);
	draw_screen();

	// shift
	pick(a, 0); CHECK(g->selected == 1 && chosen(a));
	pick(b, SDL_KMOD_LSHIFT); CHECK(g->selected == 2 && chosen(a) && chosen(b));
	pick(c, SDL_KMOD_RSHIFT); CHECK(g->selected == 3);
	pick(b, SDL_KMOD_LSHIFT); CHECK(g->selected == 2 && !chosen(b));
	pick(farm, SDL_KMOD_LSHIFT); CHECK(g->selected == 2 && !chosen(farm));
	int x1, y1, x2, y2; at(d, &x1, &y1);
	click(x1 + 3 * TILE, y1); CHECK(g->selected == 2); // the ground
	drag(x1 - 14, y1 - 14, x1 + 14, y1 + 14, SDL_KMOD_LSHIFT); CHECK(g->selected == 3 && chosen(d));
	pick(a, 0); pick(a, SDL_KMOD_LSHIFT); CHECK(!g->selected);
	pick(farm, 0); CHECK(g->selected == 1 && chosen(farm));

	// alt: the last group
	at(a, &x1, &y1); at(c, &x2, &y2);
	drag(x1 - 14, y1 - 14, x2 + 14, y2 + 14, 0); CHECK(g->selected == 3 && !chosen(d));
	pick(d, 0); CHECK(g->selected == 1);
	pick(b, SDL_KMOD_LALT); CHECK(g->selected == 3 && chosen(a) && chosen(b) && chosen(c));
	pick(d, SDL_KMOD_LALT); CHECK(g->selected == 1 && chosen(d));
	pick(a, SDL_KMOD_LSHIFT); CHECK(g->selected == 2);
	pick(b, SDL_KMOD_LALT); CHECK(g->selected == 2 && chosen(c) && !chosen(a)); // a has a newer group
	pick(a, SDL_KMOD_LALT); CHECK(g->selected == 2 && chosen(d));
	for (int k = 0; k < 40; k++) { const int list[2] = { a, k & 1 ? b : c }; remember_group(list, 2); }
	CHECK(recall_group(b) && g->selected == 2); // only groups in use are kept

	// portraits
	drag(x1 - 14, y1 - 14, x2 + 14, y2 + 14, 0); CHECK(g->selected == 3); shot("group.ppm");
	const int second = g->select[1];
	portrait(1, SDL_KMOD_LSHIFT); CHECK(g->selected == 2 && !chosen(second));
	const int first = g->select[0];
	portrait(0, 0); CHECK(g->selected == 1 && chosen(first));
	portrait(4, 0); CHECK(g->selected == 1);
	const int cx = g->cam_x, cy = g->cam_y;
	move_camera(0, 0); portrait(0, 0); CHECK(g->selected == 1 && abs(g->cam_x - (g->unit[first].x * TILE + 16 - VIEW_W / 2)) <= TILE * 8 && (g->cam_x || g->cam_y));
	g->cam_x = cx; g->cam_y = cy;

	// formation: the distances stay the same, inside of the group everybody goes to the same place
	put_unit(a, left + 1, top + 1); put_unit(b, left + 3, top + 1); put_unit(c, left + 2, top + 3); put_unit(d, left + 11, top + 1);
	set_selection((int[]){ a, b, c }, 3);
	give_order(COMMAND_MOVE, (left + 6) * TILE + 5, (top + 9) * TILE + 5, -1);
	CHECK(g->unit[a].tx == left + 5 && g->unit[b].tx == left + 7 && g->unit[c].tx == left + 6 && g->unit[c].ty - g->unit[a].ty == 2);
	run(TICK_RATE * 20);
	CHECK(g->unit[b].x - g->unit[a].x == 2 && g->unit[c].y - g->unit[a].y == 2 && g->unit[a].order == ORDER_STOP);
	put_unit(a, left + 1, top + 1); put_unit(b, left + 3, top + 1); put_unit(c, left + 2, top + 3);
	give_order(COMMAND_MOVE, (left + 2) * TILE + 5, (top + 2) * TILE + 5, -1); CHECK(g->unit[a].tx == left + 2 && g->unit[b].tx == left + 2 && g->unit[c].ty == top + 2);
	set_selection((int[]){ a, b, d }, 3); // too wide, but a line
	give_order(COMMAND_MOVE, (left + 6) * TILE + 5, (top + 8) * TILE + 5, -1); CHECK(g->unit[a].tx == left + 6 && g->unit[d].tx == left + 6 && g->unit[a].ty == top + 8);
	set_selection((int[]){ a, b }, 2);
	give_order(COMMAND_PATROL, 0, 0, -1); CHECK(g->unit[a].order == ORDER_PATROL && g->unit[a].tx == 0 && g->unit[b].tx == 1 && !g->unit[b].ty); // border of the map

	// convoy
	put_unit(a, left + 1, top + 1); put_unit(b, left + 5, top + 1); put_unit(c, left + 1, top + 3);
	set_selection((int[]){ a, c }, 2); give_order(COMMAND_SMART, (left + 5) * TILE + 9, (top + 1) * TILE + 9, b);
	CHECK(g->unit[a].order == ORDER_MOVE && g->unit[a].target == b);
	run(TICK_RATE * 10); CHECK(near(a, b) && near(c, b) && g->unit[a].target == b);
	set_order(&g->unit[b], ORDER_MOVE, left + 6, top + 10, -1); run(TICK_RATE * 20);
	CHECK(g->unit[b].y == top + 10 && near(a, b) && near(c, b));
	set_order(&g->unit[b], ORDER_STAND, 0, 0, -1); run(TICK_RATE); CHECK(g->unit[a].order == ORDER_STOP && g->unit[c].order == ORDER_STOP);
	set_order(&g->unit[b], ORDER_STOP, 0, 0, -1);
	set_selection((int[]){ a }, 1); give_order(COMMAND_MOVE, 0, 0, b); run(TICK_RATE); CHECK(g->unit[a].target == b);
	occupy(b, false); g->unit[b].dying = 1; run(TICK_RATE); CHECK(g->unit[a].order == ORDER_STOP);
	give_order(COMMAND_MOVE, (left + 9) * TILE, (top + 7) * TILE, farm); CHECK(g->unit[a].target < 0);

	// passengers
	int bx = -1, by = -1;
	for (int y = 2; y < g->height - 3 && bx < 0; y += 2) for (int x = 2; x < g->width - 3 && bx < 0; x += 2) {
		int land = 0;
		for (int v = -2; v < 4; v++) for (int u = -2; u < 4; u++) land += can_stand(0, x + u, y + v);
		if (can_stand(UNIT_TRANSPORT, x, y) && land >= 4) { bx = x; by = y; }
	}
	CHECK(bx >= 0);
	const int ship = add_unit(UNIT_TRANSPORT, g->player, bx, by);
	int man[4];
	for (int k = 0; k < 4; k++) { man[k] = add_unit(k == 1 ? 8 : k == 2 ? 4 : 0, g->player, left + 2 + k, top + 5); hide(man[k]); set_order(&g->unit[man[k]], ORDER_ABOARD, 0, 0, ship); }
	set_selection(&ship, 1); show_unit(ship); draw_screen(); shot("cargo.ppm");
	CHECK(cargo(ship) == 4 && portrait_unit(3) == man[0] && portrait_unit(6) == man[3] && portrait_unit(7) < 0 && portrait_unit(1) < 0);
	portrait(4, 0); CHECK(cargo(ship) == 3 && !g->unit[man[1]].hidden && g->unit[man[2]].hidden && chosen(ship));
	portrait(4, 0); CHECK(cargo(ship) == 2 && !g->unit[man[2]].hidden);
	action_t bad = { .kind = DO_UNLOAD, .player = (uint8_t)g->player, .count = 1, .unit = { (uint16_t)ship }, .target = (int16_t)a }; // not aboard
	execute(&bad); CHECK(cargo(ship) == 2); bad.target = 30000; execute(&bad); CHECK(cargo(ship) == 2);
	issue_selected(DO_UNLOAD, 0, 0, 0, -1); CHECK(!cargo(ship)); draw_screen(); shot("empty.ppm");

	// a new game knows no groups
	start_map(mission_map(0), 0); CHECK(!state.group_age && !state.group[0].unit[0]);
	printf("failed %d\n", failed);
	return failed != 0;
}
