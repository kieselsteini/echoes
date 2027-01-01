#define main unused_main
#include "engine.c"
#undef main
#define CHECK(c) do { if (!(c)) { failed++; printf("FAIL line %d (screen %d dialog %d)\n", __LINE__, state.ui.screen, state.game.dialog); } } while (0)
static void save(const char *name) {
	state.ui.fade = FADE_TICKS; draw_screen();
	FILE *f = fopen(name, "wb"); fprintf(f, "P6 640 480 255\n");
	for (int i = 0; i < VIDEO_WIDTH * VIDEO_HEIGHT; i++) { const uint32_t c = state.video.palette[state.video.screen[i]]; fputc(c >> 24, f); fputc(c >> 16, f); fputc(c >> 8, f); }
	fclose(f);
}
static void click(int x, int y) { state.input.x = x; state.input.y = y; handle_button(true, true); handle_button(true, false); }
static void key(SDL_Keycode k) { handle_key(k, true, false); handle_key(k, false, false); }
static void press(int i) { const button_t *b = &state.ui.button[i]; click(b->x + 5, b->y + 5); }
int main(int argc, char **argv) {
	int failed = 0;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings();
	auto g = &state.game;
	open_menu(SCREEN_MENU); save("u_menu.ppm");
	open_menu(SCREEN_SINGLE); CHECK(state.ui.count == 4); save("u_single.ppm");
	key('n'); CHECK(state.ui.screen == SCREEN_CAMPAIGN); save("u_camp.ppm");
	press(1); CHECK(state.ui.screen == SCREEN_ACT && g->race == 0);
	for (int t = 0; t < 8; t++) update_game(); save("u_act0.ppm");
	while (state.ui.ticks < ACT_FADE_IN + 30) update_game(); save("u_act1.ppm");
	while (state.ui.screen == SCREEN_ACT) update_game(); state.ui.last_act = 0; CHECK(state.ui.screen == SCREEN_BRIEFING);
	for (int r = 0; r < 2; r++) for (int m = 0; m < 14; m++) {
		state.mission = m; open_mission(r);
		CHECK((state.ui.screen == SCREEN_ACT) == (m == 0 || m == 4 || m == 7 || m == 11));
		if (state.ui.screen == SCREEN_ACT) { while (state.ui.ticks < ACT_FADE_IN + 30) update_game(); char n[32]; snprintf(n, sizeof(n), "act%d%d.ppm", r, act_of(m)); save(n); key(' '); if (state.ui.screen == SCREEN_VIDEO) key(' '); CHECK(state.ui.screen == SCREEN_BRIEFING); }
	}
	state.mission = 0; open_briefing(0); key('w'); CHECK(state.ui.screen == SCREEN_GAME && g->dialog == DIALOG_TIPS); save("u_tips.ppm");
	const int tick = g->tick; update_game(); CHECK(g->tick == tick);
	key('n'); CHECK(g->dialog == DIALOG_TIPS && state.settings.tip == 1); save("u_tips2.ppm");
	click(state.ui.control[0].x + 3, state.ui.control[0].y + 3); CHECK(!state.settings.tips);
	key('o'); CHECK(!g->dialog);
	key(SDLK_F10); save("u_game.ppm"); key(SDLK_F5); CHECK(g->dialog == DIALOG_OPTIONS); save("u_options.ppm");
	key(SDLK_F7); CHECK(g->dialog == DIALOG_SOUND); save("u_sound.ppm");
	const control_t *music = &state.ui.control[0];
	click(music->x + 3, music->y + 3); CHECK(state.settings.music == 7);
	click(music->x + music->w - 3, music->y + 3); click(music->x + music->w - 3, music->y + 3); CHECK(state.settings.music == 9);
	state.input.x = music->x + 40; state.input.y = music->y + 5; handle_button(true, true); state.input.x = 0; update_game(); handle_button(true, false); CHECK(state.settings.music == 0 && state.ui.held < 0);
	key('e'); CHECK(!state.settings.speech); press(1); CHECK(g->dialog == DIALOG_OPTIONS && state.settings.music == 8 && state.settings.speech);
	key(SDLK_F8); CHECK(g->dialog == DIALOG_SPEED); save("u_speed.ppm"); key('o'); CHECK(g->dialog == DIALOG_OPTIONS);
	key(SDLK_F9); CHECK(g->dialog == DIALOG_PREFS); save("u_prefs.ppm");
	key('a'); CHECK(g->dialog == DIALOG_PREFS || g->dialog == DIALOG_OPTIONS);
	if (g->dialog != DIALOG_PREFS) key(SDLK_F9);
	click(state.ui.control[1].x + 3, state.ui.control[1].y + 3); click(state.ui.control[3].x + 3, state.ui.control[3].y + 3); click(state.ui.control[5].x + 3, state.ui.control[5].y + 3);
	CHECK(state.settings.war1_mouse && !state.settings.fog && !state.settings.terrain); press(0); CHECK(g->dialog == DIALOG_OPTIONS);
	key(SDLK_ESCAPE); CHECK(g->dialog == DIALOG_MENU); key(SDLK_F1); CHECK(g->dialog == DIALOG_HELP); save("u_help.ppm"); key('t'); CHECK(g->dialog == DIALOG_TIPS); key('o'); CHECK(!g->dialog);
	key(SDLK_F10); for (int i = 0; i < state.ui.count; i++) printf("b %d key %d act %d %s\n", i, state.ui.button[i].key, state.ui.button[i].action, state.ui.button[i].text); key('z'); CHECK(g->dialog == DIALOG_OBJECTIVES); save("u_obj.ppm"); key(SDLK_ESCAPE); CHECK(!g->dialog);
	for (int t = 0; t < 30; t++) update_game(); save("u_nofog.ppm");
	printf("ui failed %d\n", failed);
	return 0;
}
