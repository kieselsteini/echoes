// The demo of the main menu: four fights between computers and the intro take turns, any key ends it. And a screenshot.
#include "test.h"

static int people(const int owner) {
	int n = 0;
	for (int i = 0; i < state.game.units; i++) n += state.game.unit[i].used && !state.game.unit[i].dying && state.game.unit[i].owner == owner;
	return n;
}

int main(int argc, char **argv) {
	(void)argc;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings();
	auto g = &state.game;
	const bool intro = MUD_INTRO < state.data[ARC_MUD].count; // only on the CD, without it the maps follow each other
	open_menu(SCREEN_MENU);
	for (int k = 0; k < DEMO_WAIT - 5; k++) update_game();
	CHECK(state.ui.screen == SCREEN_MENU);
	set_mouse(100, 100); // starts the time again
	for (int k = 0; k < DEMO_WAIT - 1; k++) update_game();
	CHECK(state.ui.screen == SCREEN_MENU && !state.demo.active);
	update_game();
	for (int n = 0; n < DEMO_MAPS; n++) {
		CHECK(state.demo.active && state.ui.screen == SCREEN_GAME);
		const int one = people(0), two = people(1);
		char name[32];
		for (int k = 0; k < DEMO_TICKS - 1; k++) {
			update_game();
			if (k == 300 || k == 900) { SDL_snprintf(name, sizeof(name), "demo%d_%d.ppm", n, k); shot(name); }
		}
		printf("map %d: %d and %d units, %d and %d are left\n", n, one, two, people(0), people(1));
		CHECK(people(0) + people(1) < one + two); // they really fight
		CHECK(!g->dialog && state.ui.screen == SCREEN_GAME);
		update_game();
		CHECK(state.demo.active && state.ui.screen == (intro ? SCREEN_VIDEO : SCREEN_GAME));
		if (intro) play_video(state.ui.video + 1); // its end
	}
	CHECK(state.demo.active && state.ui.screen == SCREEN_GAME); // starts again
	handle_key(SDLK_SPACE, true, false);
	CHECK(!state.demo.active && state.ui.screen == SCREEN_MENU);
	for (int k = 0; k < DEMO_WAIT; k++) update_game();
	CHECK(state.demo.active && state.ui.screen == (intro ? SCREEN_VIDEO : SCREEN_GAME));
	handle_button(true, true);
	CHECK(!state.demo.active && state.ui.screen == SCREEN_MENU);
	open_menu(SCREEN_SINGLE); // only the main menu
	for (int k = 0; k < 2 * DEMO_WAIT; k++) update_game();
	CHECK(state.ui.screen == SCREEN_SINGLE);

	// the next free number is used
	SDL_strlcpy(state.core.pref, "./", sizeof(state.core.pref));
	for (int i = 0; i < VIDEO_WIDTH * VIDEO_HEIGHT; i++) state.video.pixels[i] = i % VIDEO_WIDTH < 320 ? 0xff8000ff : 0x0000ffff;
	save_screen(); save_screen();
	CHECK(SDL_GetPathInfo("screen01.png", nullptr) && !SDL_GetPathInfo("screen02.png", nullptr));
	SDL_Surface *s = SDL_LoadPNG("screen00.png");
	CHECK(s && s->w == VIDEO_WIDTH && s->h == VIDEO_HEIGHT);
	uint8_t c[4] = {};
	if (s) SDL_ReadSurfacePixel(s, 10, 10, &c[0], &c[1], &c[2], &c[3]);
	CHECK(c[0] == 255 && c[1] == 128 && c[2] == 0 && c[3] == 255);
	printf("failed %d\n", failed);
	return 0;
}
