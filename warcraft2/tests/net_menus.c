#include <SDL3/SDL.h>
#define main unused_main
#include "engine_lan.c"
#undef main
// drives the menus with the mouse, usage: gm data host|join|lan|refuse
static void shot(const char *name) {
	draw_screen();
	FILE *f = fopen(name, "wb"); fprintf(f, "P6 640 480 255\n");
	for (int k = 0; k < VIDEO_WIDTH * VIDEO_HEIGHT; k++) { const uint32_t c = state.video.palette[state.video.screen[k]]; fputc(c >> 24, f); fputc(c >> 16, f); fputc(c >> 8, f); }
	fclose(f);
}
static void run(int ms) { const uint64_t e = SDL_GetTicks() + ms; while (SDL_GetTicks() < e) { update_game(); SDL_Delay(5); } }
static void click(int x, int y) { draw_screen(); state.input.x = x; state.input.y = y; handle_button(true, true); handle_button(true, false); run(20); draw_screen(); }
static void key(SDL_Keycode k) { handle_key(k, true, false); handle_key(k, false, false); }
#define CHECK(x) do { if (!(x)) { failed++; printf("FAIL line %d screen %d notice '%s'\n", __LINE__, state.ui.screen, state.mp.notice); } } while (0)
int main(int argc, char **argv) {
	setvbuf(stdout, nullptr, _IOLBF, 0);
	state.core.running = true;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0; state.core.pref[0] = 0;
	const char *role = argv[2];
	const bool host = !strcmp(role, "host"), lan = !strcmp(role, "lan");
	int failed = 0;
	auto g = &state.game;
	open_menu(SCREEN_MENU);
	char n[64];
#define SHOT(x) do { snprintf(n, sizeof(n), "%s_%s.ppm", role, x); shot(n); } while (0)
	click(320, 289); CHECK(state.ui.screen == SCREEN_NAME); // multiplayer
	for (int i = 0; i < 10; i++) key(SDLK_BACKSPACE);
	mp_text(host ? "Sebastian" : lan ? "J\xc3\xb6rg" : "Gast"); SHOT("name"); click(250, 354); CHECK(state.ui.screen == SCREEN_CONNECT);
	SHOT("connect");
	if (host) {
		click(60, 303); click(500, 306); CHECK(state.ui.screen == SCREEN_GAMES); // network
		click(490, 308); CHECK(state.ui.screen == SCREEN_SETUP); // create
		SHOT("setup");
		click(510, 374); CHECK(state.mp.scenarios); SHOT("scen");
		click(440, 140); SHOT("scenlist"); click(400, 141); // players filter: any
		click(250, 233); SHOT("scen2"); // third row: bridge to bridge
		click(241, 396); CHECK(!state.mp.scenarios && state.net.scenario == 2 && state.net.starts == 8);
		click(296, 283); SHOT("res"); click(296, 339); CHECK(state.net.rules.resources == 3); // high
		click(500, 283); click(500, 303); CHECK(state.net.rules.units == 1); // one worker
		click(296, 333); SHOT("era"); click(296, 371); CHECK(state.net.rules.era == 2);
		click(100, 175); click(100, 193); CHECK(state.net.seats[5].state == SEAT_COMPUTER); click(100, 175); click(100, 193); CHECK(state.net.seats[5].state == SEAT_CLOSED);
		for (int i = 0; i < 400 && !(seats_taken() == 3 && state.net.seats[1].ready && state.net.seats[2].ready); i++) run(50);
		CHECK(seats_taken() == 3); SHOT("full");
		click(510, 414); CHECK(state.ui.screen == SCREEN_GAME);
	} else {
		if (lan) {
			click(60, 303); click(500, 306); CHECK(state.ui.screen == SCREEN_GAMES);
			for (int i = 0; i < 100 && !state.net.games; i++) run(50);
			CHECK(state.net.games == 1); run(1200); SHOT("games");
			click(100, 221); click(490, 276);
		} else {
			click(60, 285); click(500, 306); CHECK(state.ui.screen == SCREEN_ADDRESS);
			mp_text("127.0.0.1"); SHOT("address"); click(518, 350);
		}
		CHECK(state.ui.screen == SCREEN_SETUP);
		run(2000); CHECK(state.net.answered);
		click(100, 283); SHOT("side"); click(100, lan ? 267 : 249); // side
		click(510, 414); run(200); SHOT("ready");
		for (int i = 0; i < 600 && state.ui.screen == SCREEN_SETUP; i++) run(50);
		CHECK(state.ui.screen == SCREEN_GAME);
	}
	while (state.ui.screen == SCREEN_GAME && g->tick < 600) run(20);
	int units = 0; for (int i = 0; i < g->units; i++) units += g->unit[i].used && g->unit[i].owner < 8;
	printf("%s tick %d slot %d race %d units %d gold %d era %d hash %016llx\n", role, g->tick, g->player, g->race, units, g->gold[g->player], g->era, (unsigned long long)game_hash());
	{ int ex = 0, vis = 0; for (int i = 0; i < g->width * g->height; i++) ex += g->explored[i], vis += g->visible[i];
	  printf("explored %d visible %d cam %d,%d fade %d dialog %d size %d fog %d\n", ex, vis, g->cam_x / 32, g->cam_y / 32, state.ui.fade, g->dialog, g->width, state.net.rules.fog);
	  for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == g->player) printf("unit %d at %d,%d hidden %d type %d\n", i, g->unit[i].x, g->unit[i].y, g->unit[i].hidden, g->unit[i].type); }
	SHOT("game");
	run(1500);
	if (host) { key(SDLK_F10); menu_action(ACT_QUIT); }
	printf("%s failed %d\n", role, failed);
	net_close();
}
