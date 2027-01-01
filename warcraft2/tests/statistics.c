#include "test.h"
static void run(int n) { while (n--) update_game(); }
static void png(const char *n) { draw_screen(); shot(n); }
int main(int argc, char **argv) {
	(void)argc; state.core.running = true;
	if (setjmp(state.core.error)) return puts(state.core.message), 1;
	open_archives(argv[1]);
	auto g = &state.game; auto s = &state.stats;
	state.settings = SETTINGS_DEFAULT; state.settings.tips = 0;
	for (int race = 0; race < 2; race++) {
		menu_action(race ? ACT_ORC : ACT_HUMAN); CHECK(state.score == 0 && state.mission == 0);
		open_briefing(race); menu_action(ACT_PLAY);
		CHECK(g->roster >> g->player & 1 && !g->cheated && !g->score);
		// a kill
		int own = -1, foe = -1, count = 0;
		for (int i = 0; i < g->units; i++) if (g->unit[i].used) { if (g->unit[i].owner == g->player) { count++; if (!is_building(g->unit[i].type)) own = i; } else if (foe < 0 && g->computer[g->unit[i].owner].active) foe = i; }
		CHECK(own >= 0 && foe >= 0);
		const int points = unit_info(&g->unit[foe])->points, building = is_building(g->unit[foe].type), enemy = g->unit[foe].owner;
		const unit_t me = g->unit[own];
		hurt(&me, own, foe, 10000);
		CHECK(points > 0 && g->points[g->player] == points && g->stat[g->player][building ? STAT_RAZINGS : STAT_KILLS] == 1 && g->stat[enemy][building ? STAT_BUILDINGS : STAT_UNITS] == 1);
		hurt(&me, own, own, 10000); CHECK(g->points[g->player] == points && g->stat[g->player][STAT_UNITS] == 1); // own ones give nothing
		run(300);
		g->dialog = DIALOG_NONE; open_dialog(DIALOG_VICTORY);
		handle_key(SDLK_RETURN, true, false);
		CHECK(state.ui.screen == SCREEN_STATS && s->won && s->campaign && s->score == points + 500 && state.score == s->score);
		CHECK(s->players >= 2 && s->player[0].number == g->player && s->player[0].value[STAT_UNITS] + s->player[0].value[STAT_BUILDINGS] >= count);
		printf("%s / %s\n", s->player[0].name, s->player[1].name);
		const int played = state.sound.played;
		run(100); png(race ? "st1a.ppm" : "st0a.ppm"); run(400); png(race ? "st1b.ppm" : "st0b.ppm");
		CHECK(stats_score(state.ui.ticks / STATS_TICKS) == s->score); CHECK(state.sound.played > played + 10);
		for (int k = 0; k < STATS; k++) CHECK(stats_column(state.ui.ticks / STATS_TICKS, k, s->player[0].value[k]) == s->player[0].value[k]);
		handle_key(SDLK_W, true, false);
		CHECK(state.mission == 1 && state.ui.screen == SCREEN_BRIEFING && g->race == race);
		menu_action(ACT_PLAY); CHECK(g->score == points + 500 && !g->points[g->player]);
		// a defeat repeats the mission with the old score
		g->points[g->player] = 700; menu_action(ACT_SURRENDER); CHECK(g->dialog == DIALOG_DEFEAT);
		menu_action(ACT_FINISH); CHECK(state.ui.screen == SCREEN_STATS && !s->won && s->score == points + 1200 && state.score == points + 500);
		run(600); png(race ? "st1c.ppm" : "st0c.ppm");
		choose_music(); CHECK(state.music.track == SONG_DEFEAT + race);
		handle_key(SDLK_ESCAPE, true, false); CHECK(state.mission == 1 && state.ui.screen == SCREEN_BRIEFING);
		// the act before mission 5, cheats spoil the rank
		state.mission = 3; menu_action(ACT_PLAY); enter_cheat("unite the clans"); CHECK(g->cheated && g->dialog == DIALOG_VICTORY);
		menu_action(ACT_FINISH); CHECK(s->cheated); menu_action(ACT_CONTINUE); CHECK(state.mission == 4 && state.ui.screen == SCREEN_ACT);
		// all missions follow each other
		state.mission = 0; state.score = 0;
		for (int m = 0; m < MISSIONS; m++) {
			CHECK(state.mission == m); menu_action(ACT_PLAY); CHECK(g->score == m * 500);
			open_dialog(DIALOG_VICTORY); menu_action(ACT_FINISH); CHECK(s->players <= 8); CHECK(state.score == (m + 1) * 500);
			if (m == 6) { run(600); png("st6.ppm"); }
			menu_action(ACT_CONTINUE);
		}
		if (state.ui.screen == SCREEN_VIDEO) handle_key(SDLK_SPACE, true, false);
		CHECK(state.ui.screen == SCREEN_ENDING); choose_music(); CHECK(state.music.track == (race ? 7 : 3)); run(400); png(race ? "st1e.ppm" : "st0e.ppm");
		handle_key(SDLK_SPACE, true, false); handle_key(SDLK_SPACE, true, false); CHECK(state.ui.screen == SCREEN_MENU);
	}
	// layouts for all numbers of players, extreme values
	state.mission = 0; menu_action(ACT_PLAY);
	for (int n = 1; n <= 8; n++) {
		g->roster = (1 << n) - 1; g->player = 0; g->points[0] = 100000 * n;
		for (int i = 0; i < 8; i++) for (int k = 0; k < STATS; k++) g->stat[i][k] = i * 1000 * (k + 1);
		open_stats(true); CHECK(s->players == n); CHECK(state.ui.count == (n <= 6));
		run(700); char f[32]; SDL_snprintf(f, sizeof(f), "st_n%d.ppm", n); png(f);
		if (n == 8) { state.input.x = 10; state.input.y = 10; handle_button(true, true); CHECK(state.ui.screen != SCREEN_STATS); }
	}
	// a match shows the names and ends in the menu
	state.mission = 0; menu_action(ACT_PLAY);
	auto net = &state.net; net->active = true; net->humans = 3; g->player = 1; g->roster = 3;
	SDL_strlcpy(g->names[0], "Otto", NET_NAME); SDL_strlcpy(g->names[1], "Anna", NET_NAME);
	g->dialog = DIALOG_VICTORY; g->over = true; net_abort("gone");
	CHECK(state.ui.screen == SCREEN_STATS && !net->active && !SDL_strcmp(s->player[0].name, "Anna") && !SDL_strcmp(s->player[1].name, "Otto - Feind"));
	menu_action(ACT_CONTINUE); CHECK(state.ui.screen == SCREEN_MENU);
	// own scenario
	net->custom = true; net->scenario = 0; net->rules = (rules_t){}; state.score = 4711; CHECK(read_map()); start_custom(); set_screen(SCREEN_GAME);
	CHECK(g->score == 0 && s->players); open_dialog(DIALOG_DEFEAT); menu_action(ACT_FINISH); CHECK(!s->campaign && s->score == 0 && s->players > 1 && state.score == 4711);
	menu_action(ACT_CONTINUE); CHECK(state.ui.screen == SCREEN_MENU && !net->custom);
	printf("failed %d\n", failed); return failed != 0;
}
