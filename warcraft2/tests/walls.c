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
		state.mission = 1;
		start_map(mission_map(race), race); set_screen(SCREEN_GAME); g->cheats |= CHEAT_NEVER;
		for (int i = 0; i < PLAYERS; i++) g->computer[i].active = false;
		for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].type != UNIT_MINE && g->unit[i].owner != g->player) remove_unit(i);
		int count = 0, wx = -1, wy = -1;
		for (int y = 0; y < g->height; y++) for (int x = 0; x < g->width; x++) if (wall_at(x, y) == 2 - race) {
			count++;
			if (wx < 0 && ((is_ground(x, y + 1) && is_free(x, y + 1)) && wall_at(x - 1, y) && wall_at(x + 1, y))) { wx = x; wy = y; }
		}
		printf("race %d: %d enemy walls, hp %d armor %d, target %d,%d\n", race, count, g->wall_hp[1 - race], g->wall_armor[1 - race], wx, wy);
		if (wx < 0) { failed++; continue; }
		memset(g->explored, 1, sizeof(g->explored));
		for (int shooter = 0; shooter < 2; shooter++) {
			int tx = wx + shooter, ty = wy;
			const int type = shooter ? 8 + race : race;
			int u = -1;
			for (int r = 1; r < 6 && u < 0; r++) if (is_free(tx, ty + r)) u = add_unit(type, g->player, tx, ty + r);
			if (u < 0 || !wall_at(tx, ty)) { printf("skip %d\n", shooter); continue; }
			g->cam_x = SDL_clamp(tx * TILE - 224, 0, g->width * TILE - VIEW_W); g->cam_y = SDL_clamp(ty * TILE - 224, 0, g->height * TILE - VIEW_H);
			g->selected = 1; g->select[0] = (uint16_t)u;
			give_order(shooter ? COMMAND_ATTACK : COMMAND_SMART, tx * TILE + 5, ty * TILE + 5, -1);
			if (g->unit[u].order != ORDER_WALL) { failed++; puts("FAIL order"); }
			char n[32]; bool damaged = false;
			for (int k = 0; k < 6000 && wall_at(tx, ty); k++) {
				update_game();
				if (!damaged && g->wall_damage[ty * g->width + tx] * 2 >= g->wall_hp[1 - race]) { damaged = true; snprintf(n, sizeof(n), "wa%d%da.ppm", race, shooter); save(n); }
			}
			for (int k = 0; k < 30; k++) update_game();
			snprintf(n, sizeof(n), "wa%d%db.ppm", race, shooter); save(n);
			if (wall_at(tx, ty) || !damaged || !is_ground(tx, ty) || g->unit[u].order != ORDER_STOP) { failed++; printf("FAIL wall %d damaged %d order %d\n", wall_at(tx, ty), damaged, g->unit[u].order); }
			remove_unit(u);
		}
	}
	printf("wall failed %d\n", failed);
	return 0;
}
