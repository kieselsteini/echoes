#define main unused_main
#include "engine.c"
static int distance(int x, int y, int l, int t, int s) { return square_distance(x, y, 1, l, t, s); }
#undef main
#define CHECK(c) do { if (!(c)) failed++; printf("%s: %s\n", (c) ? "ok  " : "FAIL", #c); } while (0)
static int failed;
static void shot(const char *name) {
	state.ui.fade = FADE_TICKS; draw_screen();
	FILE *f = fopen(name, "wb"); fprintf(f, "P6 640 480 255\n");
	for (int i = 0; i < VIDEO_WIDTH * VIDEO_HEIGHT; i++) { const uint32_t c = state.video.palette[state.video.screen[i]]; fputc(c >> 24, f); fputc(c >> 16, f); fputc(c >> 8, f); }
	fclose(f);
}
static void run(int n) { while (n-- && state.ui.screen == SCREEN_GAME) update_game(); }
static void click(int x, int y, bool left) { set_mouse(x, y); state.input.inside = false; draw_screen(); handle_button(left, true); handle_button(left, false); }
static int sx(int tile) { return VIEW_X + tile * TILE - state.game.cam_x + 16; }
static int sy(int tile) { return VIEW_Y + tile * TILE - state.game.cam_y + 16; }
static void look(int x, int y) { move_camera(x * TILE - 224, y * TILE - 224); }
static int find(int type, int owner) { for (int i = 0; i < state.game.units; i++) { unit_t *u = &state.game.unit[i]; if (u->used && !u->dying && u->type == type && u->owner == owner) return i; } return -1; }
static void select_unit(int i) { unit_t *u = &state.game.unit[i]; look(u->x, u->y); click(sx(u->x), sy(u->y), true); }
static bool place(int type, int bx, int by, int w) {
	for (int r = 0; r < 14; r++) for (int y = by - r; y <= by + r; y++) for (int x = bx - r; x <= bx + r; x++) {
		if (!can_build(type, x, y, w)) continue;
		unit_t *u = &state.game.unit[w];
		u->build = type; set_order(u, ORDER_BUILD, x, y, -1); return true;
	}
	return false;
}
int main(int argc, char **argv) {
	state.core.running = true;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0;
	auto g = &state.game;
	{ // timing of the scripts: walking one tile, one attack, dying
		start_map(ids->map, 0); g->units = 0; g->selected = 0; memset(g->occupied, 0, sizeof(g->occupied));
		for (int i = 0; i < 64 * 64; i++) g->map[i] = TILE_GRASS;
		const int types[] = { 0, 1, 2, 3, 8, 9 };
		for (int k = 0; k < 6; k++) {
			const int a = add_unit(types[k], 0, 4, 4 + k * 4); set_order(&g->unit[a], ORDER_MOVE, 14, 4 + k * 4, -1);
			int t = 0; while (g->unit[a].order == ORDER_MOVE && t < 1000) { update_unit(a); t++; }
			const int b = add_unit(types[k] == 1 ? 0 : 1, 1, 15, 4 + k * 4); g->unit[b].hp = 100000;
			set_order(&g->unit[a], ORDER_ATTACK, 0, 0, b); int hits[3], n = 0, hp = g->unit[b].hp;
			for (int j = 0; j < 500 && n < 3; j++) { update_unit(a); if (g->unit[b].hp != hp) { hp = g->unit[b].hp; hits[n++] = j; } }
			g->unit[a].hp = 0; g->unit[a].dying = 1; g->unit[a].timer = 0; set_anim(&g->unit[a], ANIM_DIE);
			int d = 0, last = 0; while (g->unit[a].used && d < 1000) { update_unit(a); if (g->unit[a].used) last = g->unit[a].frame; d++; }
			printf("type %d: 10 tiles %d ticks, hits %d %d %d, died after %d ticks, last frame %d\n", types[k], t, hits[0], n > 1 ? hits[1] : -1, n > 2 ? hits[2] : -1, d, last);
			remove_unit(b);
		}
		memset(g, 0, sizeof(*g));
	}
	open_menu(SCREEN_MENU); shot("g_menu.ppm");
	handle_key('s', true, false); CHECK(state.ui.screen == SCREEN_SINGLE);
	handle_key('n', true, false); CHECK(state.ui.screen == SCREEN_CAMPAIGN);
	handle_key('m', true, false); CHECK(state.ui.screen == SCREEN_ACT); handle_key(' ', true, false); CHECK(state.ui.screen == SCREEN_BRIEFING);
	state.ui.ticks = 500; shot("g_brief.ppm");
	handle_key('w', true, false); CHECK(state.ui.screen == SCREEN_GAME);
	const int me = g->player, peasant = find(2, me), hall = find(74, me), mine = 0 <= find(92, 15) ? find(92, 15) : -1;
	CHECK(peasant >= 0 && hall >= 0 && mine >= 0);
	run(2); look(g->unit[hall].x, g->unit[hall].y); shot("g_start.ppm");
	// train a peasant
	select_unit(hall); CHECK(g->selected == 1 && g->select[0] == hall);
	const int gold = g->gold[me];
	handle_key('a', true, false); CHECK(g->gold[me] == gold - 400 && g->unit[hall].train == 3);
	run(200); shot("g_train.ppm");
	const int before = g->units;
	run(45 * 12); CHECK(g->unit[hall].train == 0 && g->units == before + 1);
	// gather gold
	select_unit(peasant); CHECK(g->selected == 1);
	const int gold2 = g->gold[me];
	give_order(COMMAND_SMART, g->unit[mine].x * TILE + 40, g->unit[mine].y * TILE + 40, mine);
	run(TICK_RATE * 40); printf("gold %d -> %d\n", gold2, g->gold[me]); CHECK(g->gold[me] >= gold2 + 200);
	// gather lumber with the new peasant
	const int second = before;
	int tx = -1, ty = -1, best = 1 << 30;
	for (int y = 0; y < g->height; y++) for (int x = 0; x < g->width; x++) if (is_tree(x, y)) { const int d = distance(x, y, g->unit[hall].x, g->unit[hall].y, 4); if (d < best) { best = d; tx = x; ty = y; } }
	g->selected = 1; g->select[0] = second;
	const int wood = g->lumber[me];
	give_order(COMMAND_SMART, tx * TILE + 16, ty * TILE + 16, -1); CHECK(g->unit[second].order == ORDER_HARVEST);
	run(TICK_RATE * 60); printf("lumber %d -> %d\n", wood, g->lumber[me]); CHECK(g->lumber[me] >= wood + 100);
	// build a farm through the buttons
	set_order(&g->unit[second], ORDER_STOP, 0, 0, -1);
	g->unit[second].carry = 0; run(20);
	select_unit(second); CHECK(g->selected == 1);
	draw_screen(); shot("g_peasant.ppm");
	handle_key('e', true, false); CHECK(g->page == 1); shot("g_buildmenu.ppm");
	handle_key('h', true, false); CHECK(g->place == 58);
	g->gold[me] = 9000; g->lumber[me] = 9000;
	const int hx = g->unit[hall].x, hy = g->unit[hall].y;
	CHECK(place(58, hx, hy + 6, second)); g->place = 0;
	run(TICK_RATE * 15);
	int site = -1; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].built) site = i;
	CHECK(site >= 0);
	look(g->unit[site].x, g->unit[site].y); g->selected = 1; g->select[0] = site; shot("g_site.ppm");
	run(100 * 12); CHECK(site >= 0 && !g->unit[site].built && g->unit[site].hp == 400 && !g->unit[second].hidden);
	// build the rest and win
	const int types[] = { 58, 58, 60, 76 };
	for (int i = 0; i < 4 && state.ui.screen == SCREEN_GAME && !g->dialog; i++) {
		CHECK(place(types[i], hx + (i % 2 ? 6 : -4), hy + (i / 2 ? 8 : -2), second));
		run((info(types[i])->time + 60) * 12);
		if (!strcmp(g->message, localized(1, 391, ""))) { printf("  blocked, again\n"); g->message[0] = 0; CHECK(place(types[i], hx - 6, hy + 4, second)); run((info(types[i])->time + 60) * 12); }
	}
	run(TICK_RATE * 2);
	CHECK(g->dialog == DIALOG_VICTORY); shot("g_win.ppm");
	handle_key('i', true, false); CHECK(state.ui.screen == SCREEN_STATS);
	// a fight in the orc mission
	open_briefing(1); shot("g_brief2.ppm"); menu_action(ACT_PLAY);
	const int grunt = find(1, g->player), foe = find(0, g->player ^ 1);
	printf("player %d grunt %d foe %d\n", g->player, grunt, foe);
	int enemy = -1; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner != g->player && g->unit[i].owner != 15 && !is_building(g->unit[i].type)) enemy = i;
	CHECK(grunt >= 0 && enemy >= 0);
	select_unit(grunt);
	const int hp = g->unit[enemy].hp;
	give_order(COMMAND_ATTACK, g->unit[enemy].x * TILE, g->unit[enemy].y * TILE, enemy);
	for (int i = 0; i < 3000 && g->unit[enemy].used && g->unit[enemy].hp == hp; i++) run(1);
	CHECK(g->unit[enemy].hp < hp);
	look(g->unit[enemy].x, g->unit[enemy].y); run(5); shot("g_fight.ppm");
	run(TICK_RATE * 60); CHECK(!g->unit[enemy].used || !g->unit[grunt].used);
	handle_key(SDLK_F10, true, false); CHECK(g->dialog == DIALOG_MENU); shot("g_dialog.ppm");
	handle_key(SDLK_ESCAPE, true, false); CHECK(!g->dialog);
	// long run with a lot of random orders
	for (int n = 0; n < 4000 && state.ui.screen == SCREEN_GAME; n++) {
		if (SDL_rand(20) == 0) {
			int i = SDL_rand(g->units); if (!g->unit[i].used || g->unit[i].hidden || g->unit[i].owner != g->player) continue;
			g->selected = 1; g->select[0] = i;
			int t = SDL_rand(g->units);
			give_order(COMMAND_SMART, SDL_rand(g->width * TILE), SDL_rand(g->height * TILE), g->unit[t].used && !g->unit[t].hidden && SDL_rand(2) ? t : -1);
		}
		if (SDL_rand(100) == 0) { click(SDL_rand(640), SDL_rand(480), SDL_rand(2)); if (g->dialog) menu_action(ACT_RESUME); }
		run(3); if (n % 200 == 0) draw_screen();
	}
	printf("failed %d\n", failed);
	close_archives();
	return 0;
}
