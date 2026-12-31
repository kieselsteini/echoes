#include "test.h"
int main(int c, char **v) { (void)c; state.core.running = true; if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(v[1]); load_settings(); state.settings.tips = 0; int houses[2];
	for (int fast = 0; fast < 2; fast++) { open_custom(); state.net.scenario = 25; read_map(); choose(LIST_RESOURCES, 3); choose(LIST_UNITS, 1); choose(LIST_ENEMIES, 3); start_custom(); auto g = &state.game; g->cheats |= CHEAT_NEVER;
		int before[8]; for (int i = 0; i < 8; i++) before[i] = g->gold[i];
		if (fast) { enter_cheat("make it so"); CHECK(g->cheats & CHEAT_BUILD); enter_cheat("glittering prizes"); int n = 0; for (int i = 0; i < 8; i++) { const bool in = i == g->player || g->computer[i].active; CHECK(g->gold[i] == before[i] + (in ? 10000 : 0)); n += in; } CHECK(n == 4); }
		for (int t = 0; t < 6000; t++) { g->dialog = 0; state.input.x = 300; state.input.y = 200; update_game(); }
		houses[fast] = 0; for (int i = 0; i < g->units; i++) houses[fast] += g->unit[i].used && is_building(g->unit[i].type) && g->unit[i].owner < 8 && g->unit[i].owner != g->player; ppl(); menu_action(ACT_QUIT); }
	printf("houses %d, with cheat %d\n", houses[0], houses[1]); CHECK(houses[1] > houses[0]); printf("cp failed %d\n", failed); }
