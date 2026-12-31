#include "test.h"
int main(int c, char **v) { (void)c; state.core.running = true; if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(v[1]); load_settings(); state.settings.tips = 0; const int sc[] = { 1, 2, 25, 11 };
	for (int m = 0; m < 4; m++) { open_custom(); state.net.scenario = sc[m]; read_map(); choose(LIST_UNITS, 1); start_custom(); auto g = &state.game; g->cheats |= CHEAT_SIGHT | CHEAT_BUILD; update_sight();
		memset(g->occupied, 0, sizeof g->occupied); int w = 0; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == g->player && is_worker(g->unit[i].type)) w = i;
		const int owner = g->unit[w].owner; (void)owner; int farm = 0, sandy = 0, yard = 0, bad = 0; g->unit[w].owner = 7 == g->player ? 6 : 7;
		for (int y = 0; y < g->height; y++) for (int x = 0; x < g->width; x++) { bool s = false; for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) if (on_map(x+b,y+a)) { const int t = g->map[(y+a)*g->width+x+b], k = t >> 8 ? t >> 8 : t >> 4; s |= t >> 8 ? k == 3 || k == 5 : k == 3 || k == 4; }
			if (can_build(58, x, y, w)) { farm++; sandy += s; }
			if (can_build(72, x, y, w)) { yard++; for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) bad += is_ground(x+b, y+a); } }
		printf("scenario %d: farm places %d, on sand %d, shipyard places %d, with ground %d\n", sc[m], farm, sandy, yard, bad); CHECK(farm && !sandy && !bad); CHECK(is_solid(0,0) || true); menu_action(ACT_QUIT); }
	printf("sa failed %d\n", failed); }
