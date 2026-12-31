#include "test.h"
int main(int c, char **v) {
	state.core.running = true; if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(v[1]); load_settings(); state.settings.tips = 0;
	open_menu(SCREEN_SINGLE); state.ui.fade = FADE_TICKS; draw_screen();
	menu_action(ACT_CUSTOM); CHECK(state.ui.screen == SCREEN_CUSTOM); mouse(630, 200); shot("cg_menu.ppm");
	click(500, 380); CHECK(state.mp.scenarios); 
	// filter 128
	const int counts[5] = { 28, 0, 0, 0, 0 }; (void)counts; int sum = 0;
	for (int s = 0; s < 5; s++) { state.mp.size = s; int l[SCENARIOS]; const int n = filtered(l); printf("size %d: %d\n", s, n); if (s) sum += n; }
	CHECK(sum == 28); state.mp.size = 0; draw_screen();
	// drag the knob
	const int kx = state.mp.bar.x + 8, ky = state.mp.bar.y + 28, max = state.mp.bar.max;
	mouse(kx, ky); handle_button(true, true); CHECK(state.mp.bar.held); mouse(kx, ky + 30); CHECK(state.mp.scroll > 5 && state.mp.scroll < max); shot("cg_drag.ppm");
	mouse(kx + 60, ky + 300); CHECK(state.mp.scroll == max); handle_button(true, false); CHECK(!state.mp.bar.held && state.mp.scenarios); draw_screen(); CHECK(state.mp.scroll == max);
	mouse(kx, ky); handle_button(true, true); handle_button(true, false); draw_screen(); CHECK(state.mp.scroll == max - SCENARIO_ROWS);
	state.mp.scroll = 0; draw_screen(); state.mp.pick = c > 2 ? atoi(v[2]) : 2;
	shot("cg_scen.ppm"); click(144 + 60, 64 + 330); CHECK(!state.mp.scenarios && state.net.scenario == state.mp.pick);
	click(100, 285); shot("cg_side.ppm"); CHECK(state.mp.open == LIST_SIDE); mouse(10, 10); handle_button(true, true); handle_button(true, false);
	choose(LIST_SIDE, 0); choose(LIST_RESOURCES, 3); choose(LIST_UNITS, c > 4 ? atoi(v[4]) : 1); choose(LIST_ENEMIES, 7);
	click(100, 335); shot("cg_enemy.ppm"); mouse(630, 100); handle_button(true, true); handle_button(true, false); shot("cg_set.ppm");
	click(500, 415); CHECK(state.ui.screen == SCREEN_GAME);
	auto g = &state.game; int comps = 0; for (int i = 0; i < 8; i++) comps += g->computer[i].active; printf("computers %d player %d\n", comps, g->player); CHECK(comps == state.net.starts - 1); CHECK(g->gold[g->player] == 10000);
	const int ticks = c > 3 ? atoi(v[3]) : 27000; int hits = 0; (void)hits; g->cheats |= CHEAT_NEVER;
	ppl();
	for (int t = 1; t <= ticks; t++) { g->dialog = 0; state.input.x = 300; state.input.y = 200; update_game(); if (t % 9000 == 0) { printf("tick %d\n", g->tick); ppl(); }
		if (t % 900 == 0) for (int i = 0; i < g->units; i++) { const unit_t *u = &g->unit[i]; if (u->used && !u->dying && u->order == ORDER_ATTACK && u->target >= 0) CHECK(u->owner == g->player || g->unit[u->target].owner == g->player); } }
	g->cheats |= CHEAT_SIGHT; update_sight(); shot("cg_end.ppm");
	g->cheats = 0; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner < 8 && g->unit[i].owner != g->player) g->unit[i].used = false;
	bool me = false; for (int i = 0; i < g->units; i++) me |= g->unit[i].used && g->unit[i].owner == g->player && !g->unit[i].dying;
	g->dialog = 0; check_goal(); CHECK(g->dialog == (me ? DIALOG_VICTORY : DIALOG_DEFEAT));
	g->dialog = 0; menu_action(ACT_RESTART); CHECK(state.ui.screen == SCREEN_GAME && state.net.custom);
	menu_action(ACT_QUIT); state.game.race = 0; state.mission = 0; menu_action(ACT_PLAY); CHECK(!state.net.custom);
	printf("cg failed %d\n", failed);
}
