#define main unused_main
#include "engine.c"
#undef main
static void save(const char *name) {
	state.ui.fade = FADE_TICKS; draw_screen();
	FILE *f = fopen(name, "wb"); fprintf(f, "P6 640 480 255\n");
	for (int i = 0; i < VIDEO_WIDTH * VIDEO_HEIGHT; i++) { const uint32_t c = state.video.palette[state.video.screen[i]]; fputc(c >> 24, f); fputc(c >> 16, f); fputc(c >> 8, f); }
	fclose(f);
}
int main(int argc, char **argv) {
	int failed = 0;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.fog = 0;
	auto g = &state.game;
	for (int race = 0; race < 2; race++) {
		start_map(mission_map(race), race); set_screen(SCREEN_GAME);
		for (int i = 0; i < 2; i++) g->computer[i].active = false;
		const int cx = g->cam_x / TILE + 3, cy = g->cam_y / TILE + 4;
		for (int i = 0; i < g->width * g->height; i++) g->explored[i] = 1;
		const int a = add_unit(8 + race, g->player, cx, cy), t = add_unit(race ? 0 : 1, 1 - g->player, cx + 4, cy + (race ? 2 : 0));
		const int hp = g->unit[t].hp;
		set_order(&g->unit[a], ORDER_ATTACK, cx, cy, t);
		set_order(&g->unit[t], ORDER_STOP, 0, 0, -1);
		int flew = 0, hit_before = 0;
		for (int k = 0; k < 300 && g->unit[t].hp == hp; k++) {
			update_game();
			for (int m = 0; m < MISSILES_MAX; m++) if (g->missile[m].used) { if (!flew++) hit_before = g->unit[t].hp != hp; if (flew == 4) { char n[16]; snprintf(n, sizeof(n), "ar%d.ppm", race); save(n); } }
		}
		if (!flew || hit_before || g->unit[t].hp >= hp) { failed++; printf("FAIL race %d flew %d before %d hp %d/%d\n", race, flew, hit_before, g->unit[t].hp, hp); }
		for (int k = 0; k < 3000 && g->unit[t].used && !g->unit[t].dying; k++) update_game();
		if (g->unit[t].used && !g->unit[t].dying) { failed++; printf("FAIL target survives %d\n", g->unit[t].hp); }
	}
	printf("arrow failed %d\n", failed);
	return 0;
}
