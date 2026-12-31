#include "test.h"
// expected: read by hand from the conditions of WAR2.EXE, counters mapped with the table at 0x819b0. 1 = keep or castle
static const struct { int house, slot, type, need[4]; } want[] = {
	{74,0,2,{0}},{74,1,88,{60}},{88,1,90,{66,76,82}},{60,0,0,{0}},{60,1,8,{76}},{60,2,4,{82,76}},{60,3,6,{82,66}},
	{72,0,26,{0}},{72,1,30,{0}},{72,2,28,{78}},{72,3,32,{78}},{72,4,38,{68}},{68,0,40,{76,68}},{70,0,42,{70}},{80,0,10,{0}},
	{-1,0,58,{0}},{-1,1,60,{0}},{-1,2,74,{0}},{-1,3,76,{0}},{-1,4,82,{0}},{-1,6,64,{0}},
	{-2,0,72,{76}},{-2,1,78,{72}},{-2,2,84,{72}},{-2,3,68,{1}},{-2,4,66,{1}},{-2,5,62,{90}},{-2,6,80,{90}},{-2,7,70,{90}} };
static int H[20], T[] = { 60,62,64,66,68,70,72,74,76,78,80,82,84,88,90 };
static void only(int gone1, int gone2) { for (int i = 0; i < 15; i++) state.game.unit[H[i]].used = T[i] != gone1 && T[i] != gone2; }
static int house(int t) { for (int i = 0; i < 15; i++) if (T[i] == t) return H[i]; return -1; }
int main(int c, char **v) { (void)c; state.core.running = true; if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(v[1]); load_settings(); state.settings.tips = 0; int checks = 0;
	for (int race = 0; race < 2; race++) { open_custom(); state.net.scenario = 25; read_map(); choose(LIST_SIDE, race); choose(LIST_UNITS, 1); choose(LIST_ENEMIES, 1); start_custom(); auto g = &state.game;
		int w = -1; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == g->player) w = i;
		memset(g->occupied, 0, sizeof g->occupied);
		for (int i = 0; i < 15; i++) { H[i] = add_unit(T[i] + race, g->player, 10 + (i % 5) * 8, 10 + i / 5 * 8); CHECK(H[i] >= 0); }
		for (int k = 0; k < (int)SDL_arraysize(want); k++) for (int m = -1; m < 16; m++) { // each building missing, 15 = keep and castle
			const int gone = m < 0 ? 0 : m < 15 ? T[m] : 88, gone2 = m == 15 ? 90 : 0; if (want[k].house > 0 && (gone == want[k].house || gone2 == want[k].house)) continue;
			only(gone, gone2); bool ok = true; for (int n = 0; n < 4; n++) { const int need = want[k].need[n]; if (need == 1) ok &= m != 15; else if (need) ok &= gone != need && gone2 != need; }
			g->selected = 1; g->select[0] = want[k].house > 0 ? house(want[k].house) : w; g->page = want[k].house < 0 ? -want[k].house : 0; g->place = 0; update_commands();
			const command_t *q = &state.ui.command[want[k].slot]; const bool there = q->command && (q->arg & ~1) == want[k].type && (q->arg & 1) == race; checks++;
			if (there != ok) { failed++; printf("race %d type %d without %d,%d: %d expected %d\n", race, want[k].type, gone, gone2, there, ok); } }
		// towers: the cannon tower moves up without a mill
		g->page = 0; g->select[0] = house(64); only(0,0); update_commands(); CHECK((state.ui.command[0].arg & ~1) == 96 && (state.ui.command[1].arg & ~1) == 98);
		only(76,0); update_commands(); CHECK((state.ui.command[0].arg & ~1) == 98 && !state.ui.command[1].command); only(82,0); update_commands(); CHECK((state.ui.command[0].arg & ~1) == 96 && !state.ui.command[1].command);
		// orders without the needed building are refused
		only(82,0); g->gold[g->player] = g->lumber[g->player] = g->oil[g->player] = 50000; g->unit[house(60)].train = 0; g->selected = 1; g->select[0] = house(60); issue_selected(DO_TRAIN, 6 + race, 0, 0, -1); CHECK(!g->unit[house(60)].train);
		only(0,0); issue_selected(DO_TRAIN, 6 + race, 0, 0, -1); printf("train %d food %d/%d\n", g->unit[house(60)].train, food_used(g->player), food_supply(g->player));
		// worker: harvest and return
		only(0,0); g->select[0] = w; g->unit[w].carry = 0; update_commands(); CHECK(state.ui.command[4].command == COMMAND_HARVEST && !state.ui.command[5].command && state.ui.command[7].command);
		g->unit[w].carry = CARRY_GOLD; update_commands(); CHECK(!state.ui.command[4].command && state.ui.command[5].command == COMMAND_RETURN); g->unit[w].carry = 0; if (!race) { g->page = 2; update_commands(); state.ui.fade = FADE_TICKS; shot("tt.ppm"); }
		menu_action(ACT_QUIT); }
	printf("tt %d checks, failed %d\n", checks, failed); }
