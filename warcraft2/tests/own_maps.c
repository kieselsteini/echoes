#include "test.h"
#include <unistd.h>
#include <sys/wait.h>
static void key(SDL_Keycode k) { handle_key(k, true, false); draw_screen(); }
static void run(int n) { while (n--) { if (state.game.dialog) { state.game.dialog = 0; state.ui.count = 0; } update_game(); } }
static uint32_t hash(void) { return SDL_crc32(SDL_crc32(0, state.game.unit, sizeof(state.game.unit)), state.game.map, sizeof(state.game.map)); }
static bool spot(int what, int arg) { draw_screen(); for (int i = 0; i < state.mp.spots; i++) { spot_t p = state.mp.spot[i]; if (p.what == what && (arg < 0 || p.arg == arg)) { click(p.x + p.w / 2, p.y + p.h / 2); return true; } } return false; }
static void copy(const char *root, const char *from, const char *to) { char a[1100], b[1100]; snprintf(a, sizeof(a), "%s/%s", root, from); snprintf(b, sizeof(b), "pf/%s", to); if (!SDL_CopyFile(a, b)) { failed++; printf("copy %s\n", SDL_GetError()); } }
static int named(const char *s) { for (int i = 0; i < state.mp.map_count; i++) if (!strcmp(state.mp.maps[i].name, s)) return i; return -1; }
int main(int argc, char **argv) {
	(void)argc; state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) return puts(state.core.message), 1;
	open_archives(argv[1]); auto g = &state.game; auto n = &state.net; state.ui.fade = FADE_TICKS; state.settings = SETTINGS_DEFAULT; state.settings.tips = 0;
	SDL_strlcpy(state.core.pref, "pf/", sizeof(state.core.pref));
	SDL_CreateDirectory("pf/maps");
	for (int i = 0; i < 40; i++) SDL_RemovePath(save_path(i, "sav"));
	// the maps next to the data (one level above DATA), none twice, then own ones
	find_maps(); CHECK(state.mp.map_count == 8); printf("root %s: %d\n", state.core.root, state.mp.map_count);
	copy(argv[1], "MUTTON.PUD", "maps/Grüne Hügel.pud"); copy(argv[1], "ALAMO.PUD", "maps/A very long name of a map which does not fit into the list at all, really.PuD"); copy(argv[1], "DEATH.PUD", "maps/mutton.pud"); copy(argv[1], "DEATH.PUD", "Combin\xcc\x83""e u\xcc\x88""ber \xe6\x97\xa5.PUD");
	SDL_SaveFile("pf/maps/broken.pud", "hello", 5); SDL_SaveFile("pf/maps/empty.pud", "", 0); SDL_CreateDirectory("pf/maps/dir.pud"); SDL_SaveFile("pf/maps/notes.txt", "x", 1);
	find_maps(); CHECK(state.mp.map_count == 11); for (int i = 0; i < state.mp.map_count; i++) { printf("  %s %d %d\n", state.mp.maps[i].name, state.mp.maps[i].players, state.mp.maps[i].width); CHECK(text_width(ids->font + 1, state.mp.maps[i].name) <= MAP_NAME_WIDTH); }
	const int hill = named("Gr\x81ne H\x81gel"); CHECK(hill >= 0 && state.mp.maps[hill].width == 32); CHECK(named("mutton") >= 0 && state.mp.maps[named("mutton")].width == 64); // the own directory wins
	// the dialog of the own scenario
	open_custom(); CHECK(n->scenario == 0); spot(SPOT_SCENARIOS, -1); CHECK(state.mp.scenarios && !state.mp.type && state.mp.pick == 0);
	CHECK(spot(SPOT_LIST, LIST_TYPE)); shot("om_type.ppm"); CHECK(spot(SPOT_ITEM, 1)); CHECK(state.mp.type == 1 && state.mp.pick >= SCENARIOS); shot("om_list.ppm");
	spot(SPOT_LIST, LIST_SIZE); spot(SPOT_ITEM, 1); { int l[SCENARIOS + MAPS_MAX]; CHECK(filtered(l) == 1 && l[0] == SCENARIOS + hill); } // only 32 x 32
	CHECK(spot(SPOT_MAP, SCENARIOS + hill)); CHECK(spot(SPOT_PICK, -1)); CHECK(n->scenario == -1 && n->starts == 4 && n->width == 32 && !state.mp.scenarios); shot("om_custom.ppm");
	spot(SPOT_SCENARIOS, -1); CHECK(state.mp.type == 1 && state.mp.pick == SCENARIOS + hill); // it is still chosen
	state.mp.size = 0; spot(SPOT_LIST, LIST_TYPE); spot(SPOT_ITEM, 0); CHECK(state.mp.pick >= 0 && state.mp.pick < SCENARIOS); spot(SPOT_CLOSE, -1); CHECK(n->scenario == -1);
	// play, save, load without the file, restart
	CHECK(spot(SPOT_START, -1)); CHECK(state.ui.screen == SCREEN_GAME && g->width == 32); run(3000); CHECK(save_game(0, "own", 0)); run(1500); const uint32_t want = hash();
	SDL_RemovePath("pf/maps/Grüne Hügel.pud"); state.mp.scenario = 3; open_custom(); set_map((blob_t){}, ""); list_saves(); CHECK(state.saves.count == 1);
	CHECK(load_game(0)); CHECK(n->scenario == -1 && n->custom && !strcmp(n->map, "Gr\x81ne H\x81gel")); run(1500); CHECK(hash() == want);
	menu_action(ACT_RESTART); CHECK(g->tick == 0 && g->width == 32); run(200); CHECK(save_game(1, "again", 0));
	open_custom(); CHECK(n->scenario == -1 && n->starts == 4); shot("om_again.ppm"); // the last map is offered again
	spot(SPOT_SCENARIOS, -1); CHECK(state.mp.pick < 0); shot("om_none.ppm"); CHECK(!spot(SPOT_PICK, -1)); spot(SPOT_CLOSE, -1); // its file is gone
	{ size_t size; uint8_t *d = SDL_LoadFile("pf/save1.sav", &size); SDL_SaveFile("pf/save2.sav", d, size - 100); SDL_free(d); list_saves(); CHECK(!load_game(1)); } // a cut file
	// a file which disappears while the dialog is open
	spot(SPOT_SCENARIOS, -1); spot(SPOT_LIST, LIST_TYPE); spot(SPOT_ITEM, 0); spot(SPOT_LIST, LIST_TYPE); spot(SPOT_ITEM, 1); state.mp.pick = SCENARIOS + named("mutton"); SDL_RemovePath("pf/maps/mutton.pud"); CHECK(spot(SPOT_PICK, -1)); CHECK(state.mp.notice[0] && n->scenario == -1); shot("om_gone.ppm"); key(SDLK_RETURN); CHECK(!state.mp.notice[0]); state.mp.scenarios = false;
	// no maps at all
	{ char root[1024]; SDL_strlcpy(root, state.core.root, 1024); SDL_strlcpy(state.core.root, "nowhere", 1024); SDL_strlcpy(state.core.pref, "nothing/", 1024); state.mp.scenario = 0; open_custom(); spot(SPOT_SCENARIOS, -1); spot(SPOT_LIST, LIST_TYPE); spot(SPOT_ITEM, 1); CHECK(!state.mp.map_count); shot("om_no.ppm"); CHECK(!spot(SPOT_PICK, -1)); key(SDLK_ESCAPE); SDL_strlcpy(state.core.root, root, 1024); SDL_strlcpy(state.core.pref, "pf/", 1024); }
	// lobby: the guest sees the name of the map
	fflush(stdout); const pid_t child = fork();
	if (!child) { SDL_Delay(1500); failed = 0; const char *e = net_join("127.0.0.1", NET_PORT, -1); if (e) { puts(e); _exit(1); } int ok = 0; for (int i = 0; i < 400 && !ok; i++) { net_poll(); SDL_Delay(10); ok = n->answered && n->scenario == -1 && !strcmp(n->map, "DRAGON") && n->width == 128; } if (ok) { shot("om_guest.ppm"); for (int i = 0; i < 600 && !n->started; i++) { net_poll(); SDL_Delay(10); } ok = n->started && g->width == 128; } printf("guest %d\n", ok); fflush(stdout); _exit(!ok); }
	host_game(); CHECK(n->host && !state.mp.notice[0]); spot(SPOT_SCENARIOS, -1); spot(SPOT_LIST, LIST_TYPE); spot(SPOT_ITEM, 1); spot(SPOT_MAP, -1); state.mp.pick = SCENARIOS + named("DRAGON"); spot(SPOT_PICK, -1); CHECK(n->scenario == -1 && !strcmp(n->map, "DRAGON")); shot("om_lobby.ppm");
	for (int i = 0; i < 300; i++) { net_poll(); SDL_Delay(10); } CHECK(seats_taken() == 2); n->seats[1].ready = true; net_begin_match(); for (int i = 0; i < 100; i++) { net_poll(); SDL_Delay(10); }
	int status = 1; waitpid(child, &status, 0); CHECK(!status); net_close();
	// damaged maps are refused or can be played
	size_t size; uint8_t *d = SDL_LoadFile("pf/Combin\xcc\x83""e u\xcc\x88""ber \xe6\x97\xa5.PUD", &size); CHECK(d); uint64_t seed = 5; int good = 0, tries = 250;
	for (int t = 0; t < tries; t++) {
		uint8_t *c = SDL_malloc(size); memcpy(c, d, size); const int k = 1 + SDL_rand_r(&seed, 40); size_t len = t % 5 == 4 ? 1 + (size_t)SDL_rand_r(&seed, (int)size - 1) : size;
		for (int i = 0; i < k; i++) c[SDL_rand_r(&seed, t % 3 ? (int)size : 7000)] = (uint8_t)SDL_rand_r(&seed, 256);
		if (t % 2) { const blob_t u = pud_chunk((blob_t){ c, size }, "UNIT"); for (size_t i = 0; i < u.size; i++) if (!SDL_rand_r(&seed, 12)) c[(size_t)(u.data - c) + i] = (uint8_t)SDL_rand_r(&seed, 256); }
		blob_t b = { SDL_malloc(len), len }; memcpy((void *)b.data, c, len); SDL_free(c); if (!check_map(b)) { SDL_free((void *)b.data); continue; }
		good++; set_map(b, "x"); state.mp.scenario = -1; open_custom(); start_custom(); run(150); shot("om_fuzz.ppm");
	}
	printf("played %d of %d damaged maps\n", good, tries); CHECK(good > 30);
	printf("failed %d\n", failed); return failed != 0;
}
