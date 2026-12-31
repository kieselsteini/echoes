#define main unused_main
#include "engine.c"
#undef main
static void save(const char *name) {
	state.ui.fade = FADE_TICKS; draw_screen();
	FILE *f = fopen(name, "wb"); fprintf(f, "P6 640 480 255\n");
	for (int i = 0; i < VIDEO_WIDTH * VIDEO_HEIGHT; i++) { const uint32_t c = state.video.palette[state.video.screen[i]]; fputc(c >> 24, f); fputc(c >> 16, f); fputc(c >> 8, f); }
	fclose(f);
}
static void click(const int b) { if (b >= state.ui.count) { puts("FAIL button"); exit(1); } menu_action(state.ui.button[b].action); }
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d\n", __LINE__); failed++; } } while (0)
int main(int argc, char **argv) {
	int failed = 0;
	state.core.running = true;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0;
	auto g = &state.game;
	for (int race = 0; race < 2; race++) {
		start_map(race ? (ids->map+1) : ids->map, race); set_screen(SCREEN_GAME);
		state.input.x = 5; state.input.y = 470;
		open_dialog(DIALOG_MENU); CHECK(state.ui.count == 7); save(race ? "d_menu_o.ppm" : "d_menu_h.ppm");
		click(6); CHECK(g->dialog == DIALOG_END && state.ui.count == 5); save(race ? "d_end_o.ppm" : "d_end_h.ppm");
		click(3); CHECK(g->dialog == DIALOG_ASK && state.ui.count == 2); save(race ? "d_ask_o.ppm" : "d_ask_h.ppm");
		click(1); CHECK(g->dialog == DIALOG_END);
		click(0); CHECK(g->dialog == DIALOG_MENU);
		handle_key(SDLK_ESCAPE, true, false); CHECK(g->dialog == DIALOG_NONE);
		g->gold[g->player] = 5; open_dialog(DIALOG_END); click(1); CHECK(g->dialog == DIALOG_ASK); click(0); CHECK(g->dialog == DIALOG_NONE && g->gold[g->player] != 5 && g->race == race);
		open_dialog(DIALOG_END); click(2); click(0); CHECK(g->dialog == DIALOG_DEFEAT);
		start_map(race ? (ids->map+1) : ids->map, race); set_screen(SCREEN_GAME);
		open_dialog(DIALOG_END); click(3); click(0); CHECK(state.ui.screen == SCREEN_MENU);
		start_map(race ? (ids->map+1) : ids->map, race); set_screen(SCREEN_GAME);
		state.core.running = true; open_dialog(DIALOG_END); click(4); click(0); CHECK(!state.core.running);
		start_map(race ? (ids->map+1) : ids->map, race); set_screen(SCREEN_GAME);
		for (int i = 0; i < g->units; i++) if (g->unit[i].owner == g->player && is_worker(g->unit[i].type)) { g->selected = 1; g->select[0] = i; break; }
		update_commands(); save(race ? "d_peon.ppm" : "d_peas.ppm");
		open_briefing(race); state.ui.ticks = 200; save(race ? "d_brief_o.ppm" : "d_brief_h.ppm");
	}
	printf("dialogs failed %d\n", failed);
	close_archives(); return 0;
}
