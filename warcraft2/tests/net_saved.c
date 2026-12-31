#include "test.h"
// The lobby continues a saved match: usage net_saved data host|anna|other, the save is the one of net_allies
static void run(int ms) { if (SDL_GetTicks() > 60000) { puts("FAILED too slow"); exit(1); } const uint64_t end = SDL_GetTicks() + (uint64_t)ms; while (SDL_GetTicks() < end) { update_game(); SDL_Delay(3); } }
static bool spot(int what, int arg) { draw_screen(); for (int i = state.mp.spots - 1; i >= 0; i--) { const spot_t p = state.mp.spot[i]; if (p.what == what && (arg < 0 || p.arg == arg)) { click(p.x + p.w / 2, p.y + p.h / 2); return true; } } return false; }
int main(int argc, char **argv) {
	setvbuf(stdout, nullptr, _IOLBF, 0);
	state.core.running = true; state.music.track = -1;
	if (argc < 3 || setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0; state.settings.speed = 10; state.core.pref[0] = 0;
	const bool host = !strcmp(argv[2], "host"), anna = !strcmp(argv[2], "anna");
	auto n = &state.net;
	auto g = &state.game;
	SDL_strlcpy(state.mp.name, host ? "Host" : anna ? "Anna" : "Neu", NET_NAME);
	const char *error = host ? net_host(2, nullptr, 6399) : net_join("127.0.0.1", 6399, -1);
	CHECK(!error); open_screen(SCREEN_SETUP);
	if (host) {
		SDL_strlcpy(state.core.pref, "allies.dir/", sizeof(state.core.pref));
		CHECK(spot(SPOT_LIST, LIST_SEAT + 3) && spot(SPOT_ITEM, 1) && n->seats[3].state == SEAT_COMPUTER); state.ui.fade = FADE_TICKS; shot("saved_computer.ppm");
		CHECK(spot(SPOT_SCENARIOS, -1) && spot(SPOT_LIST, LIST_TYPE)); shot("saved_types.ppm"); CHECK(spot(SPOT_ITEM, 2)); shot("saved_list.ppm");
		CHECK(spot(SPOT_PICK, -1) && !state.mp.scenarios && n->loaded && n->starts == 3 && n->seats[3].state == SEAT_CLOSED && !strcmp(n->map, "Partie"));
		while (seats_taken() < 2) run(20);
		n->seats[1].ready = true; CHECK(spot(SPOT_START, -1) && strstr(state.mp.notice, "Zu wenig")); state.mp.notice[0] = 0; CHECK(!n->started);
		while (seats_taken() < 3) run(20);
		run(300); shot("saved_lobby.ppm"); while (!n->seats[1].ready || !n->seats[2].ready) run(20);
		CHECK(spot(SPOT_START, -1) && n->started);
	} else { run(600); CHECK(n->answered && n->loaded); CHECK(spot(SPOT_READY, -1)); for (int i = 0; i < 1000 && !n->started; i++) run(20); }
	CHECK(state.ui.screen == SCREEN_GAME && g->tick >= 600);
	CHECK(!strcmp(g->names[g->player], state.mp.name));
	if (anna) CHECK(g->allied[g->player]); // the slot belongs to the name
	if (!host && !anna) CHECK(!g->allied[g->player]);
	for (int last = 0; n->active && g->tick < 1500;) { if (SDL_GetTicks() > 60000) run(0); update_game(); if (g->tick != last) { last = g->tick; if (last % 50 == 0) printf("tick %d %016llx\n", last, (unsigned long long)game_hash()); } SDL_Delay(1); }
	CHECK(n->active); state.ui.fade = FADE_TICKS; if (host) shot("saved_game.ppm");
	printf("%s failed %d\n", argv[2], failed);
	run(500); net_close();
}
