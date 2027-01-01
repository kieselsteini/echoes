#include "test.h"
static void run(int n) { while (n--) update_game(); }
static void key(SDL_Keycode k, SDL_Keymod m) { SDL_SetModState(m); handle_key(k, true, false); SDL_SetModState(0); }
static void press(int i) { const button_t *b = &state.ui.button[i]; click(b->x + 5, b->y + 5); }
int main(int argc, char **argv) {
	(void)argc; state.core.running = true;
	if (setjmp(state.core.error)) return puts(state.core.message), 1;
	open_archives(argv[1]); auto g = &state.game;
	state.settings = SETTINGS_DEFAULT; state.settings.tips = 0;
	// credits from the menu
	open_menu(SCREEN_MENU); key('d', 0); CHECK(state.ui.screen == SCREEN_CREDITS && state.ui.count == 1);
	choose_music(); CHECK(state.music.track == 2); run(500); shot("hk_cr.ppm"); press(0); CHECK(state.ui.screen == SCREEN_MENU);
	press(3); CHECK(state.ui.screen == SCREEN_CREDITS); key('w', 0); CHECK(state.ui.screen == SCREEN_MENU);
	open_credits(); key(SDLK_ESCAPE, 0); CHECK(state.ui.screen == SCREEN_MENU);
	open_credits(); int n = 0; while (state.ui.screen == SCREEN_CREDITS && n < 60000) { run(1); n++; if (n == 9200) shot("hk_cr2.ppm"); } CHECK(state.ui.screen == SCREEN_MENU); printf("credits %d s, height %d\n", n / TICK_RATE, state.ui.scroll);
	for (int race = 0; race < 2; race++) {
		// the last words, then the credits
		g->race = race; open_last_words(); n = 0; while (!state.ui.credits && n < 9000) { run(1); n++; } CHECK(state.ui.credits && state.ui.screen == SCREEN_ENDING); printf("words %d s\n", n / TICK_RATE);
		run(400); shot(race ? "hk_e1.ppm" : "hk_e0.ppm"); key(SDLK_SPACE, 0); CHECK(state.ui.screen == SCREEN_MENU);
		open_last_words(); handle_button(true, true); CHECK(state.ui.credits); handle_button(true, true); CHECK(state.ui.screen == SCREEN_MENU);
		// help
		state.mission = 4; start_map(mission_map(race), race); set_screen(SCREEN_GAME); run(20);
		key(SDLK_F1, 0); CHECK(g->dialog == DIALOG_HELP); key('h', 0); CHECK(g->dialog == DIALOG_KEYS && state.ui.page == 0 && !state.ui.button[1].enabled);
		CHECK(key_pages() == 4); shot(race ? "hk_1.ppm" : "hk_0.ppm");
		press(2); CHECK(state.ui.page == 1); key('v', 0); CHECK(state.ui.page == 2); shot(race ? "hk_1b.ppm" : "hk_0b.ppm"); press(2); CHECK(state.ui.page == 3 && !state.ui.button[2].enabled); shot(race ? "hk_1c.ppm" : "hk_0c.ppm"); key('v', 0); press(2); CHECK(state.ui.page == 3);
		key('z', 0); CHECK(state.ui.page == 2); key('o', 0); CHECK(g->dialog == DIALOG_HELP); key('h', 0); CHECK(state.ui.page == 0); key(SDLK_ESCAPE, 0); CHECK(g->dialog == DIALOG_HELP);
		menu_action(ACT_RESUME); key('h', SDL_KMOD_LCTRL); CHECK(g->dialog == DIALOG_KEYS); press(2); press(0); CHECK(g->dialog == DIALOG_NONE);
		key('h', SDL_KMOD_LALT); key(SDLK_RETURN, 0); CHECK(g->dialog == DIALOG_NONE);
		// all others
		const struct { SDL_Keycode k; int d; } t[] = { { 'o', DIALOG_OPTIONS }, { 't', DIALOG_TIPS }, { 'm', DIALOG_SOUND }, { 's', DIALOG_SOUND } };
		for (int i = 0; i < 4; i++) { key(t[i].k, SDL_KMOD_LCTRL); CHECK(g->dialog == t[i].d); menu_action(ACT_RESUME); }
		const struct { SDL_Keycode k; int q; } a[] = { { 'q', STR_ASK_QUIT }, { 'r', STR_ASK_RESTART }, { 'x', STR_ASK_EXIT } };
		for (int i = 0; i < 3; i++) for (int m = 0; m < 2; m++) { key(a[i].k, m ? SDL_KMOD_LALT : SDL_KMOD_LCTRL); CHECK(g->dialog == DIALOG_ASK && g->question == a[i].q); if (m) key(SDLK_ESCAPE, 0); else press(1); CHECK(g->dialog == DIALOG_NONE && state.core.running && state.ui.screen == SCREEN_GAME); }
		menu_action(ACT_END_MENU); menu_action(ACT_ASK_QUIT); press(1); CHECK(g->dialog == DIALOG_END); menu_action(ACT_RESUME); // the way through the menus stays
		const bool mm = state.music.mute, sm = state.sound.mute; key('m', SDL_KMOD_LALT); key('s', SDL_KMOD_LALT); CHECK(state.music.mute != mm && state.sound.mute != sm && !g->dialog); key('m', SDL_KMOD_LALT); key('s', SDL_KMOD_LALT);
		// places
		const int x = g->cam_x, y = g->cam_y; move_camera(0, 0); key(SDLK_F3, 0); CHECK(g->cam_x == x && g->cam_y == y);
		move_camera(320, 480); const int px = g->cam_x, py = g->cam_y; key(SDLK_F2, SDL_KMOD_LSHIFT); move_camera(900, 900); key(SDLK_F4, 0); CHECK(g->cam_x == x); key(SDLK_F2, 0); CHECK(g->cam_x == px && g->cam_y == py);
		for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == g->player) { g->selected = 1; g->select[0] = i; break; }
		move_camera(2000, 0); key('z', SDL_KMOD_LCTRL); const unit_t *u = &g->unit[g->select[0]]; const int sx = u->x * TILE - g->cam_x, sy = u->y * TILE - g->cam_y; CHECK(sx >= 0 && sy >= 0 && sx < VIEW_W && sy < VIEW_H);
		// speed
		const int v = state.settings.speed; key(SDLK_PLUS, 0); CHECK(state.settings.speed == v + 1); key(SDLK_KP_MINUS, 0); key(SDLK_MINUS, 0); CHECK(state.settings.speed == v - 1); for (int i = 0; i < 20; i++) key(SDLK_MINUS, 0); CHECK(state.settings.speed == 0); for (int i = 0; i < 20; i++) key(SDLK_KP_PLUS, 0); CHECK(state.settings.speed == SLIDER_MAX); state.settings.speed = (uint8_t)v;
		state.net.active = true; key(SDLK_PLUS, 0); CHECK(state.settings.speed == v); state.net.active = false;
		// letters with control are no commands, typing does not trigger hotkeys
		g->typing = true; g->typed[0] = 0; key('+', 0); CHECK(state.settings.speed == v && g->typed[0] == '+'); g->typing = false;
	}
	printf("failed %d\n", failed); return failed != 0;
}
