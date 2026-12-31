// own texts of the engine: both languages are complete, the language follows the data, and all keys of a screen differ
#include "test.h"
static void keys(const char *name) {
	draw_screen();
	for (int i = 0; i < state.ui.count; i++) for (int k = 0; k < i; k++) if (state.ui.button[i].key && state.ui.button[i].key == state.ui.button[k].key) { CHECK(!"the same key twice"); puts(name); }
}
int main(int argc, char **argv) {
	(void)argc; state.core.running = true; if (setjmp(state.core.error)) return puts(state.core.message), 1;
	open_archives(argv[1]); auto g = &state.game; state.ui.fade = FADE_TICKS; state.settings = SETTINGS_DEFAULT; state.settings.tips = 0;
	for (int i = 0; i < (int)SDL_arraysize(PHRASES); i++) for (int k = 0; k < 2; k++) {
		const char *t = PHRASES[i][k]; CHECK(t && *t); if (!t) continue;
		CHECK(strlen(t) < sizeof(state.mp.notice)); if (i >= PHRASE_DESYNC) CHECK(strlen(to_utf8(t)) >= strlen(t));
	}
	CHECK(phrase(PHRASE_MAP) == PHRASES[PHRASE_MAP][1]); // the data of the tests is the German version
	CHECK(!strcmp(to_utf8("k\x94nnen \x99l"), "k\u00f6nnen \u00d6l"));
	open_menu(SCREEN_SINGLE); keys("single"); open_menu(SCREEN_MENU); keys("menu");
	// messages of the network fit into their window
	for (int i = PHRASE_DESYNC; i < (int)SDL_arraysize(PHRASES); i++) for (int k = 0; k < 2; k++) {
		open_menu(SCREEN_MENU); SDL_strlcpy(state.mp.notice, PHRASES[i][k], sizeof(state.mp.notice));
		char name[32]; SDL_snprintf(name, sizeof(name), "phrase_%d_%d.ppm", i, k); shot(name); state.mp.notice[0] = 0;
	}
	// not enough mana tells about mana
	state.mission = 4; start_map(mission_map(0), 0); set_screen(SCREEN_GAME); g->dialog = 0;
	const int u = add_unit(UNIT_MAGE, 0, 20, 20); CHECK(u >= 0); g->unit[u].mana = 0; g->selected = 1; g->select[0] = (int16_t)u; state.ui.command[0] = (command_t){ .command = COMMAND_CAST, .arg = SPELL_FIREBALL };
	run_command(0); CHECK(strstr(g->message, "magische Kraft"));
	printf("failed %d\n", failed); return failed != 0;
}
