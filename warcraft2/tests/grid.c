#include <SDL3/SDL.h>
#define main unused_main
#include "engine.c"
#undef main
// ships and flyers stay on their grid of 2x2 tiles
static int failed;
#define CHECK(c) do { if (!(c)) { failed++; printf("FAIL line %d\n", __LINE__); } } while (0)
int main(int argc, char **argv) {
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0;
	auto g = &state.game;
	start_map(mission_map(0), 0); set_screen(SCREEN_GAME);
	// an open lake of 30x20 tiles
	for (int i = 0; i < g->units; i++) if (g->unit[i].used) remove_unit(i);
	for (int y = 2; y < 22; y++) for (int x = 2; x < 32; x++) g->map[y * g->width + x] = 0x0010;
	for (int i = 0; i < PLAYERS; i++) g->computer[i].active = false;
	static const int types[] = { UNIT_DESTROYER, UNIT_DESTROYER + 2, UNIT_GRYPHON };
	for (int t = 0; t < 3; t++) {
		const int i = add_unit(types[t], g->player, 5, 5 + t * 4);
		unit_t *u = &g->unit[i];
		CHECK(info(types[t])->size == 2 && !(u->x & 1) && !(u->y & 1));
		set_order(u, ORDER_MOVE, 25, 5 + t * 4, -1);
		int steps = 0, lx = u->x, ticks = 0;
		while (u->order == ORDER_MOVE && ticks < 3000) {
			update_game(); ticks++;
			CHECK(!(u->x & 1) && !(u->y & 1));
			if (u->x != lx) { CHECK(abs(u->x - lx) == 2); lx = u->x; steps++; }
		}
		printf("type %d: %d steps, %d ticks, at %d,%d\n", types[t], steps, ticks, u->x, u->y);
		CHECK(unit_distance(u, 25, 5 + t * 4, 1) == 0);
		remove_unit(i);
	}
	// two ships never share tiles
	const int a = add_unit(UNIT_DESTROYER, g->player, 6, 6), b = add_unit(UNIT_DESTROYER, g->player, 20, 6);
	set_order(&g->unit[a], ORDER_MOVE, 20, 6, -1); set_order(&g->unit[b], ORDER_MOVE, 6, 6, -1);
	for (int k = 0; k < 1500; k++) { update_game(); CHECK(g->unit[a].x != g->unit[b].x || g->unit[a].y != g->unit[b].y); }
	printf("grid failed %d\n", failed);
}
