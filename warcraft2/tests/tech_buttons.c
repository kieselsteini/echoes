#define main unused_main
#include "engine.c"
#undef main
#define CHECK(x) do { if (!(x)) { failed++; printf("FAIL line %d race %d\n", __LINE__, race); } } while (0)
static int failed;
static int slot_of(int command, int arg) { for (int i = 0; i < COMMANDS_MAX; i++) if (state.ui.command[i].command == command && state.ui.command[i].arg == arg) return i; return -1; }
static void show(int i) { auto g = &state.game; g->selected = 1; g->select[0] = i; g->page = 0; g->place = 0; update_commands(); }
static int build(int type) { static int n; if (!state.game.units) n = 0; const int i = add_unit(type, state.game.player, 4 + (n % 9) * 5, 4 + (n / 9) * 5); n++; return i; }
static void shot(const char *name) {
	draw_screen();
	FILE *f = fopen(name, "wb"); fprintf(f, "P6 640 480 255\n");
	for (int k = 0; k < VIDEO_WIDTH * VIDEO_HEIGHT; k++) { const uint32_t c = state.video.palette[state.video.screen[k]]; fputc(c >> 24, f); fputc(c >> 16, f); fputc(c >> 8, f); }
	fclose(f);
}
int main(int argc, char **argv) {
	state.core.running = true;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0;
	auto g = &state.game;
	for (int race = 0; race < 2; race++) {
		state.mission = 27; start_map(mission_map(race), race); set_screen(SCREEN_GAME);
		for (int i = 0; i < g->units; i++) if (g->unit[i].used) remove_unit(i);
		g->units = 0; memset(g->occupied, 0, sizeof(g->occupied));
		g->gold[g->player] = g->lumber[g->player] = g->oil[g->player] = 100000;
		const int hall = build(74 + race), barracks = build(60 + race), tower = build(64 + race), worker = build(race ? UNIT_PEON : UNIT_PEASANT);
		show(hall); CHECK(slot_of(COMMAND_UPGRADE, 88 + race) >= 0);
		show(barracks); CHECK(slot_of(COMMAND_TRAIN, race) >= 0 && slot_of(COMMAND_TRAIN, 8 + race) < 0 && slot_of(COMMAND_TRAIN, 6 + race) < 0);
		show(tower); CHECK(slot_of(COMMAND_UPGRADE, 96 + race) < 0);
		build(76 + race); build(82 + race);
		show(tower); CHECK(slot_of(COMMAND_UPGRADE, 96 + race) >= 0 && slot_of(COMMAND_UPGRADE, 98 + race) >= 0);
		// upgrade the hall to a keep, then to a castle
		show(hall); run_command(slot_of(COMMAND_UPGRADE, 88 + race)); CHECK(g->unit[hall].train == 89 + race);
		for (int k = 0; k < 40000 && g->unit[hall].train; k++) update_game(), g->dialog = 0;
		CHECK(g->unit[hall].type == 88 + race && is_hall(g->unit[hall].type));
		build(66 + race);
		show(hall); CHECK(slot_of(COMMAND_UPGRADE, 90 + race) >= 0); run_command(slot_of(COMMAND_UPGRADE, 90 + race));
		for (int k = 0; k < 40000 && g->unit[hall].train; k++) update_game(), g->dialog = 0;
		CHECK(g->unit[hall].type == 90 + race);
		show(barracks); CHECK(slot_of(COMMAND_TRAIN, 6 + race) >= 0 && slot_of(COMMAND_TRAIN, 4 + race) >= 0 && slot_of(COMMAND_TRAIN, 8 + race) >= 0);
		shot(race ? "tc_b1.ppm" : "tc_b0.ppm");
		show(worker); run_command(slot_of(COMMAND_PAGE, 1)); CHECK(slot_of(COMMAND_PLACE, 82 + race) >= 0 && slot_of(COMMAND_PLACE, 64 + race) >= 0);
		shot(race ? "tc_w1.ppm" : "tc_w0.ppm");
		build(UNIT_SHIPYARD + race); build(68 + race); build(70 + race); build(80 + race); build(78 + race);
		show(worker); run_command(slot_of(COMMAND_PAGE, 2));
		const int advanced[] = { UNIT_SHIPYARD, UNIT_REFINERY, 78, 66, 68, 62, 70, 80 };
		for (int k = 0; k < 8; k++) CHECK(slot_of(COMMAND_PLACE, advanced[k] + race) >= 0);
		shot(race ? "tc_a1.ppm" : "tc_a0.ppm");
		for (int k = 0; k < 20; k++) build(58 + race); // food
		// every unit can be trained and shows up
		for (int i = 0; i < g->units; i++) {
			if (!g->unit[i].used || !is_building(g->unit[i].type) || is_shipyard(g->unit[i].type)) continue;
			show(i);
			for (int c = 0; c < COMMANDS_MAX; c++) {
				if (state.ui.command[c].command != COMMAND_TRAIN) continue;
				const int type = state.ui.command[c].arg;
				run_command(c); CHECK(g->unit[i].train == type + 1);
				for (int k = 0; k < 40000 && g->unit[i].train; k++) update_game(), g->dialog = 0;
				bool there = false; for (int u = 0; u < g->units; u++) there |= g->unit[u].used && g->unit[u].type == type;
				if (!there) printf("missing type %d from %d train %d occupied units %d\n", type, g->unit[i].type, g->unit[i].train, g->units); CHECK(there);
				show(i);
			}
		}
		// the first missions stay as they were
		g->allowed[g->player] = CAMPAIGN_ALLOWED[0]; show(barracks); CHECK(slot_of(COMMAND_TRAIN, 6 + race) < 0 && slot_of(COMMAND_TRAIN, 4 + race) < 0);
		show(worker); run_command(slot_of(COMMAND_PAGE, 1)); CHECK(slot_of(COMMAND_PLACE, 82 + race) < 0 && slot_of(COMMAND_PLACE, 64 + race) < 0 && slot_of(COMMAND_PLACE, 76 + race) < 0 && slot_of(COMMAND_PLACE, 58 + race) >= 0);
		run_command(slot_of(COMMAND_CANCEL, 0)); CHECK(slot_of(COMMAND_PAGE, 2) < 0); // nothing advanced
		// each mission offers what the original allows
		state.mission = 1; start_map(mission_map(race), race); CHECK(is_unlocked(8 + race) && is_unlocked(76 + race) && !is_unlocked(UNIT_SHIPYARD + race));
		state.mission = 2; start_map(mission_map(race), race); CHECK(is_unlocked(UNIT_SHIPYARD + race) && is_unlocked(UNIT_TANKER + race) && !is_unlocked(UNIT_REFINERY + race));
	}
	printf("tech failed %d\n", failed);
}
