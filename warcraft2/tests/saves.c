#include "test.h"
static void key(SDL_Keycode k) { handle_key(k, true, false); handle_key(k, false, false); draw_screen(); }
static uint32_t hash(void) { return SDL_crc32(SDL_crc32(SDL_crc32(0, state.game.unit, sizeof(state.game.unit)), state.game.map, sizeof(state.game.map)), &state.game.computer, sizeof(state.game.computer)) ^ (uint32_t)state.game.seed ^ (uint32_t)state.game.gold[state.game.player]; }
static uint32_t infos(void) { return SDL_crc32(SDL_crc32(0, INFO, sizeof(INFO)), RESEARCH, sizeof(RESEARCH)); }
static void run(int n) { for (int i = 0; i < n; i++) { if (state.game.dialog) { state.game.dialog = 0; state.ui.count = 0; } update_game(); } }
static void spot(int what, int arg) { draw_screen(); for (int i = 0; i < state.mp.spots; i++) { spot_t p = state.mp.spot[i]; if (p.what == what && (arg < 0 || p.arg == arg)) { click(p.x + p.w / 2, p.y + p.h / 2); return; } } failed++; printf("no spot %d %d\n", what, arg); }
int main(int argc, char **argv) {
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings();
	SDL_strlcpy(state.core.pref, "svdir/", sizeof(state.core.pref));
	SDL_CreateDirectory("svdir"); for (int i = 0; i < 40; i++) { SDL_RemovePath(save_path(i, "sav")); }
	auto g = &state.game;
	state.ui.fade = FADE_TICKS;
	// empty list in the menu
	open_menu(SCREEN_SINGLE); key('s'); CHECK(state.ui.screen == SCREEN_LOAD && !state.saves.count); shot("sv_empty.ppm"); key(SDLK_RETURN); key(SDLK_ESCAPE); CHECK(state.ui.screen == SCREEN_SINGLE);
	// the same future after loading, in a mission and in own scenarios
	uint32_t want[4], data[4];
	const int maps[4] = { 0, 27, -3, -20 }; // missions or scenarios
	for (int k = 0; k < 4; k++) {
		if (maps[k] >= 0) { net_reset(); state.mission = maps[k] / 2; start_map(mission_map(maps[k] & 1), maps[k] & 1); set_screen(SCREEN_GAME); }
		else { state.mp.scenario = -maps[k]; open_custom(); state.net.rules.enemies = 0; state.net.rules.resources = 3; state.net.seats[0].side = 2; read_map(); start_custom(); }
		g->cheats |= CHEAT_NEVER;
		run(4000);
		char name[20]; snprintf(name, sizeof(name), "Test %d", k);
		CHECK(save_game(k, name, DIALOG_NONE));
		data[k] = infos();
		run(3000); want[k] = hash();
	}
	for (int k = 3; k >= 0; k--) {
		CHECK(load_game(k)); CHECK(infos() == data[k]); CHECK(state.ui.screen == SCREEN_GAME && !g->dialog && state.net.custom == (k > 1));
		if (k < 2) CHECK(state.mission == maps[k] / 2); else { CHECK(state.net.scenario == -maps[k] && state.net.rules.resources == 3 && state.net.seats[0].side == 2); }
		run(3000); printf("map %d %s\n", maps[k], hash() == want[k] ? "equal" : "DIFFERS"); CHECK(hash() == want[k]);
		if (k == 3) { menu_action(ACT_RESTART); CHECK(state.ui.screen == SCREEN_GAME && g->tick == 0 && state.net.custom && g->gold[g->player] == 10000); }
		if (k == 1) { menu_action(ACT_RESTART); CHECK(g->tick == 0 && g->race == 1); g->dialog = 0; }
	}
	// windows in a game of both races
	for (int r = 0; r < 2; r++) {
		state.net.custom = false; state.mission = 2; start_map(mission_map(r), r); set_screen(SCREEN_GAME); state.ui.fade = FADE_TICKS; run(30);
		key(SDLK_F11); CHECK(g->dialog == DIALOG_SAVE && state.saves.count == 4 + r && state.saves.chosen == 0);
		const int tick = g->tick; run(0); update_game(); CHECK(g->tick == tick);
		mp_text(r ? "Orks \xc3\xa4\xc3\xb6\xc3\xbc" : "Menschen"); CHECK(state.saves.chosen == -1); shot(r ? "sv_orc.ppm" : "sv_human.ppm");
		CHECK(!strcmp(state.saves.name, r ? "Orks \x84\x94\x81" : "Menschen"));
		key(SDLK_RETURN); CHECK(!g->dialog);
		// overwrite with a question
		key(SDLK_F10); key(SDLK_F11); CHECK(g->dialog == DIALOG_SAVE && state.saves.count == 5 + r); CHECK(!strncmp(state.saves.list[0].name, r ? "Orks" : "Mens", 4));
		spot(SPOT_SAVED, 1); spot(SPOT_STORE, -1); CHECK(state.saves.question == SPOT_STORE); shot(r ? "sv_ask1.ppm" : "sv_ask0.ppm"); spot(SPOT_NO, -1); CHECK(g->dialog == DIALOG_SAVE && !state.saves.question);
		spot(SPOT_ABORT, -1); CHECK(g->dialog == DIALOG_MENU);
		key(SDLK_F12); CHECK(g->dialog == DIALOG_LOAD); shot(r ? "sv_load1.ppm" : "sv_load0.ppm"); key(SDLK_ESCAPE); key(SDLK_ESCAPE); CHECK(!g->dialog);
		const int gold = g->gold[g->player]; g->gold[g->player] = 7; key(SDLK_F12); key(SDLK_L); CHECK(g->gold[g->player] == gold && !g->dialog);
	}
	// same name in other letters replaces, spaces do not count
	key(SDLK_F11); state.saves.fresh = true; mp_text("mENSCHEN  "); key(SDLK_RETURN); CHECK(state.saves.question == SPOT_STORE); key(SDLK_RETURN); CHECK(!g->dialog);
	list_saves(); CHECK(state.saves.count == 6 && !strcmp(state.saves.list[0].name, "mENSCHEN"));
	// an empty name does nothing, the length is limited
	key(SDLK_F11); state.saves.fresh = false; while (state.saves.name[0]) key(SDLK_BACKSPACE); key(SDLK_RETURN); CHECK(g->dialog == DIALOG_SAVE && state.saves.count == 6);
	for (int i = 0; i < 50; i++) mp_text("W"); CHECK(strlen(state.saves.name) == 31); shot("sv_long.ppm");
	key(SDLK_ESCAPE);
	// delete
	key(SDLK_F11); spot(SPOT_DELETE, -1); CHECK(state.saves.question == SPOT_DELETE); shot("sv_del.ppm"); spot(SPOT_YES, -1); CHECK(state.saves.count == 5 && g->dialog == DIALOG_SAVE); key(SDLK_ESCAPE);
	// fill all places, scroll
	for (int i = 0; i < 40; i++) { key(SDLK_F11); char t[20]; snprintf(t, sizeof(t), "Spiel %02d", i); state.saves.fresh = true; mp_text(t); key(SDLK_RETURN); if (state.mp.notice[0]) { CHECK(i == 27); shot("sv_full.ppm"); spot(SPOT_NOTICE, -1); CHECK(g->dialog == DIALOG_SAVE); key(SDLK_ESCAPE); break; } CHECK(!g->dialog); }
	open_menu(SCREEN_SINGLE); key('s'); CHECK(state.saves.count == 32); for (int i = 0; i < 12; i++) key(SDLK_DOWN); CHECK(state.saves.chosen == 12 && state.mp.scroll == 5); shot("sv_menu.ppm");
	for (int i = 0; i < 60; i++) key(SDLK_DOWN); CHECK(state.saves.chosen == 31); for (int i = 0; i < 60; i++) key(SDLK_UP); CHECK(!state.saves.chosen && !state.mp.scroll);
	// damaged, cut, foreign and old files
	size_t size; const int slot = state.saves.list[0].slot; uint8_t *d = SDL_LoadFile(save_path(slot, "sav"), &size);
	start_map(mission_map(0), 0); const uint32_t before = hash();
	for (int i = 0; i < 300; i++) { size_t at = (size_t)i < sizeof(save_t) - 8 ? 8 + (size_t)i : 8 + (size_t)SDL_rand((Sint32)size - 8); d[at] ^= 1; SDL_SaveFile(save_path(slot, "sav"), d, size); CHECK(!load_game(slot)); d[at] ^= 1; }
	for (size_t n = 0; n < size; n += size / 7) { SDL_SaveFile(save_path(slot, "sav"), d, n); CHECK(!load_game(slot)); } CHECK(hash() == before);
	list_saves(); CHECK(state.saves.count == 31); SDL_SaveFile(save_path(slot, "sav"), d, size);
	// a file which breaks while the window is open
	open_menu(SCREEN_SINGLE); key('s'); d[size - 1] ^= 1; SDL_SaveFile(save_path(slot, "sav"), d, size); spot(SPOT_LOAD, -1); CHECK(state.mp.notice[0] && state.ui.screen == SCREEN_LOAD); shot("sv_bad.ppm"); key(SDLK_RETURN); d[size - 1] ^= 1; SDL_SaveFile(save_path(slot, "sav"), d, size); key(SDLK_RETURN); CHECK(state.ui.screen == SCREEN_GAME);
	// victory
	open_dialog(DIALOG_VICTORY); shot("sv_won.ppm"); key(SDLK_F11); CHECK(g->dialog == DIALOG_SAVE); key(SDLK_ESCAPE); CHECK(g->dialog == DIALOG_VICTORY); key(SDLK_F11); key(SDLK_RETURN); CHECK(state.saves.question); key('a'); mp_text("a"); CHECK(!state.saves.question && strlen(state.saves.name) > 1); key(SDLK_RETURN); key('o'); mp_text("o"); CHECK(state.ui.screen == SCREEN_STATS && state.stats.won);
	open_menu(SCREEN_SINGLE); key('s'); key('l'); CHECK(state.ui.screen == SCREEN_GAME && g->dialog == DIALOG_VICTORY && state.ui.count == 2); open_dialog(DIALOG_DEFEAT); shot("sv_lost.ppm");
	// nothing can be written
	SDL_strlcpy(state.core.pref, "/nowhere/", sizeof(state.core.pref)); open_dialog(DIALOG_NONE); key(SDLK_F11); mp_text("x"); key(SDLK_RETURN); CHECK(state.mp.notice[0] && g->dialog == DIALOG_SAVE); key(SDLK_RETURN); key(SDLK_ESCAPE);
	open_dialog(DIALOG_DEFEAT); key(SDLK_RETURN); CHECK(state.ui.screen == SCREEN_STATS && !state.stats.won); set_screen(SCREEN_GAME);
	// not during a match
	state.net.active = true; CHECK(!can_save_game()); open_dialog(DIALOG_MENU); shot("sv_net.ppm"); key(SDLK_F11); CHECK(g->dialog == DIALOG_MENU); state.net.active = false;
	SDL_free(d); printf("size %zu failed %d\n", size, failed); return failed != 0;
}
