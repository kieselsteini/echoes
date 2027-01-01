#define main unused_main
#include "engine.c"
#undef main
static void say(const char *t) { handle_key(SDLK_RETURN, true, false); for (; *t; t++) handle_key((SDL_Keycode)*t, true, false); handle_key(SDLK_RETURN, true, false); }
static void save(const char *name) {
	state.ui.fade = FADE_TICKS; draw_screen();
	FILE *f = fopen(name, "wb"); fprintf(f, "P6 640 480 255\n");
	for (int i = 0; i < VIDEO_WIDTH * VIDEO_HEIGHT; i++) { const uint32_t c = state.video.palette[state.video.screen[i]]; fputc(c >> 24, f); fputc(c >> 16, f); fputc(c >> 8, f); }
	fclose(f);
}
int main(int argc, char **argv) {
	state.core.running = true; state.music.track = -1; setvbuf(stdout, 0, _IONBF, 0);
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0; load_instruments();
	auto g = &state.game;
	int failed = 0;
	start_map(mission_map(0), 0); set_screen(SCREEN_GAME);
	say("human 5"); if (state.ui.screen != SCREEN_GAME) failed++;
	for (int m = 0; m < 14; m++) for (int race = 0; race < 2; race++) {
		if (state.ui.screen != SCREEN_GAME) { start_map(mission_map(g->race), g->race); set_screen(SCREEN_GAME); }
		say("tigerlily");
		char t[16]; snprintf(t, sizeof(t), "%s %d", race ? "orc" : "human", m + 1); say(t); if (state.ui.screen == SCREEN_ACT) handle_key(32, true, false); if (state.ui.screen == SCREEN_VIDEO) handle_key(32, true, false);
		if (state.ui.screen != SCREEN_BRIEFING || state.mission != m || g->race != race) failed++;
		state.ui.ticks = 250; char n[32]; snprintf(n, sizeof(n), "b%02d_%d.ppm", m, race); save(n);
		menu_action(ACT_PLAY);
		snprintf(n, sizeof(n), "m%02d_%d.ppm", m, race); save(n);
		int own = 0; for (int i = 0; i < g->units; i++) own += g->unit[i].used && g->unit[i].owner == g->player;
		for (int k = 0; k < TICK_RATE * 120; k++) update_game();
		printf("%s: era %d size %d own %d units %d dialog %d\n", t, g->era, g->width, own, g->units, g->dialog);
		save("x.ppm");
	}
	printf("mission failed %d\n", failed);
	close_archives(); return 0;
}
