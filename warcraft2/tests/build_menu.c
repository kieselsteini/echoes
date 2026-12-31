#define main unused_main
#include "engine.c"
#undef main
static bool advanced(void) { update_commands(); return state.ui.command[7].command == COMMAND_PAGE; }
int main(int argc, char **argv) {
	state.core.running = true;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0;
	auto g = &state.game;
	int failed = 0;
	for (int race = 0; race < 2; race++) {
		state.mission = 2; start_map(mission_map(race), race); set_screen(SCREEN_GAME);
		for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == g->player && (g->unit[i].type & ~1) == 76) remove_building(i);
		int w = -1; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == g->player && is_worker(g->unit[i].type)) w = i;
		if (w < 0) w = add_unit(UNIT_PEASANT + race, g->player, 5, 5);
		g->select[0] = w; g->selected = 1; g->page = 0;
		if (advanced()) { failed++; puts("shown without mill"); }
		add_unit(76 + race, g->player, 20, 20);
		if (!advanced()) { failed++; puts("missing with mill"); }
	}
	printf("menu failed %d\n", failed);
}
