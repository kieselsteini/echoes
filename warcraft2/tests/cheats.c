#define main unused_main
#include "engine.c"
#undef main
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d\n", __LINE__); failed++; } } while (0)
static void say(const char *t) {
	handle_key(SDLK_RETURN, true, false);
	for (; *t; t++) handle_key((SDL_Keycode)*t, true, false);
	handle_key(SDLK_RETURN, true, false);
}
static void run(int n) { for (int i = 0; i < n; i++) update_game(); }
static void save(const char *name) {
	state.ui.fade = FADE_TICKS; draw_screen();
	FILE *f = fopen(name, "wb"); fprintf(f, "P6 640 480 255\n");
	for (int i = 0; i < VIDEO_WIDTH * VIDEO_HEIGHT; i++) { const uint32_t c = state.video.palette[state.video.screen[i]]; fputc(c >> 24, f); fputc(c >> 16, f); fputc(c >> 8, f); }
	fclose(f);
}
int main(int argc, char **argv) {
	int failed = 0;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0; load_instruments();
	auto g = &state.game;
	for (int race = 0; race < 2; race++) {
		const int map = race ? (ids->map+1) : ids->map;
		start_map(map, race); set_screen(SCREEN_GAME);
		const int p = g->player, gold = g->gold[p], lumber = g->lumber[p], oil = g->oil[p];
		handle_key(SDLK_RETURN, true, false); CHECK(g->typing);
		handle_key(SDLK_X, true, false); handle_key(SDLK_BACKSPACE, true, false); CHECK(!g->typed[0]);
		handle_key(SDLK_ESCAPE, true, false); CHECK(!g->typing && !g->dialog);
		say("glittering prizes"); CHECK(g->gold[p] == gold + 10000 && g->lumber[p] == lumber + 5000 && g->oil[p] == oil + 5000);
		say("valdez"); CHECK(g->oil[p] == oil + 10000);
		say("nonsense"); CHECK(!g->cheats);
		handle_key(SDLK_RETURN, true, false); for (const char *t = "on scr"; *t; t++) handle_key(*t, true, false); save("c_typing.ppm"); handle_key(SDLK_ESCAPE, true, false);
		int hall = -1, worker = -1, enemy = -1;
		for (int i = 0; i < g->units; i++) {
			const unit_t *u = &g->unit[i];
			if (u->owner == p && is_hall(u->type)) hall = i;
			if (u->owner == p && is_worker(u->type) && worker < 0) worker = i;
			if (u->owner != p && u->owner != NEUTRAL && !is_building(u->type) && enemy < 0) enemy = i;
		}
		CHECK(!g->explored[0]); say("showpath"); CHECK(g->explored[0]); run(1); CHECK(!g->visible[0]);
		say("on screen"); CHECK(g->visible[0]); run(1); CHECK(g->visible[0]); say("on screen"); run(1); CHECK(!g->visible[0]);
		say("it is a good day to die");
		if (enemy >= 0) {
			const int mine_hp = g->unit[worker].hp, foe = g->unit[enemy].hp;
			damage(&g->unit[enemy], enemy, worker); CHECK(g->unit[worker].hp == mine_hp);
			damage(&g->unit[worker], worker, enemy); CHECK(g->unit[enemy].hp == 0 && foe > 0);
		} else puts("no enemy on the map");
		if (food_used(p) >= food_supply(p)) add_unit(race ? 59 : 58, p, 2, 2); int n0 = 0; for (int i = 0; i < g->units; i++) n0 += g->unit[i].used; say("make it so"); const int type = race ? UNIT_PEON : UNIT_PEASANT, before = g->units;
		train_unit(hall, type); CHECK(g->unit[hall].train == type + 1); run(train_ticks(info(type)) / CHEAT_SPEED + 2); int n1 = 0; for (int i = 0; i < g->units; i++) n1 += g->unit[i].used; printf("train %d left %d ticks %d units %d->%d food %d/%d hall %d\n", g->unit[hall].train, g->unit[hall].timer, train_ticks(info(type)), n0, n1, food_used(p), food_supply(p), hall); CHECK(!g->unit[hall].train && n1 == n0 + 1); (void)before;
		say("disco"); choose_music(); CHECK(state.music.track == SONG_DISCO); say("disco"); choose_music(); CHECK(state.music.track == (race ? SONG_ORC : SONG_HUMAN));
		say("hatchet"); CHECK(g->cheats & CHEAT_HATCHET);
		int tx = -1, ty = -1; for (int y = 0; y < g->height && tx < 0; y++) for (int x = 0; x < g->width; x++) { int a = x, b = y; if (is_tree(x, y) && find_tree(&g->unit[worker], TREE_RANGE, &a, &b)) { tx = a; ty = b; break; } }
		give_order(0, 0, 0, -1); g->selected = 1; g->select[0] = worker; give_order(COMMAND_SMART, tx * TILE, ty * TILE, -1);
		int ticks = 0; while (g->unit[worker].carry != CARRY_LUMBER && ticks < 3000) { run(1); ticks++; }
		CHECK(ticks < CHOP_TICKS); printf("race %d: lumber after %d ticks\n", race, ticks);
		say("never a winner"); g->unit[hall].owner = p; for (int i = 0; i < g->units; i++) if (g->unit[i].owner == p) g->unit[i].used = false; run(TICK_RATE * 2); CHECK(!g->dialog);
		say("unite the clans"); CHECK(g->dialog == DIALOG_VICTORY && state.ui.count);
		start_map(map, race); set_screen(SCREEN_GAME); CHECK(!g->cheats);
		say("you pitiful worm"); CHECK(g->dialog == DIALOG_DEFEAT);
	}
	printf("cheats failed %d\n", failed); close_archives(); return 0;
}
