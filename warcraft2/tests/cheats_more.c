// "deck me out", "there can be only one", "noglues" and the spells of "every little thing she does"
#include "test.h"
static void say(const char *t) { handle_key(SDLK_RETURN, true, false); for (; *t; t++) handle_key((SDL_Keycode)*t, true, false); handle_key(SDLK_RETURN, true, false); }
int main(int argc, char **argv) {
	state.core.running = true; state.music.track = -1; (void)argc;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0; load_instruments();
	auto g = &state.game;
	for (int race = 0; race < 2; race++) {
		state.secrets = 0; state.mission = 5; open_mission(race); CHECK(state.ui.screen == SCREEN_BRIEFING); menu_action(ACT_PLAY); CHECK(state.ui.screen == SCREEN_GAME);
		const int p = g->player;
		uint64_t before[PLAYERS]; memcpy(before, g->researched, sizeof(before));
		const unit_t soldier = { .used = true, .type = (uint8_t)race, .owner = (uint8_t)p }, archer = { .used = true, .type = (uint8_t)(UNIT_RANGER + race), .owner = (uint8_t)p }, siege = { .used = true, .type = (uint8_t)(UNIT_BALLISTA + race), .owner = (uint8_t)p }, ship = { .used = true, .type = (uint8_t)(UNIT_BATTLESHIP + race), .owner = (uint8_t)p };
		say("deck me out"); CHECK(g->cheated);
		CHECK(extra_damage(&soldier) == 4 && extra_armor(&soldier) == 4 && extra_damage(&archer) == 2 && is_marksman(&archer) == !race && extra_range(&archer) == 1 && extra_sight(&archer) == 3 && extra_damage(&siege) == 30 && extra_damage(&ship) == 10 && extra_armor(&ship) == 10);
		CHECK(!has_upgrade(p, UP_PALADINS) && !has_upgrade(p, UP_OGRE_MAGES) && promoted(p, UNIT_ARCHER + race) == UNIT_RANGER + race);
		for (int i = 0; i < PLAYERS; i++) if (i != p) CHECK(g->researched[i] == before[i]);
		const uint64_t all = g->researched[p]; say("deck me out"); CHECK(g->researched[p] == all && steps_of(p, UP_SWORDS) == 2);
		CHECK(g->spells[p] != UINT32_MAX); say("every little thing she does"); CHECK(g->spells[p] == UINT32_MAX);
		say("every little thing she does"); CHECK(g->spells[p] == UINT32_MAX);
		// the end of the campaign
		say("there can be only one"); if (state.ui.screen == SCREEN_VIDEO) end_video(state.ui.video); CHECK(state.ui.screen == SCREEN_ENDING); shot(race ? "end1.ppm" : "end0.ppm");
		skip_ending(); CHECK(state.ui.credits); skip_ending(); CHECK(state.ui.screen == SCREEN_MENU);
		// no act, no briefing and no statistics, also after the next mission
		state.mission = 2; open_mission(race); menu_action(ACT_PLAY); say("noglues"); CHECK(state.secrets == SECRET_SKIP);
		for (int m = 3; m < 6; m++) { say("unite the clans"); menu_action(ACT_FINISH); CHECK(state.ui.screen == SCREEN_GAME && state.mission == m && g->race == race && !g->dialog); }
		say("you pitiful worm"); menu_action(ACT_FINISH); CHECK(state.ui.screen == SCREEN_GAME && state.mission == 5);
		say("noglues"); CHECK(!state.secrets); say("unite the clans"); menu_action(ACT_FINISH); CHECK(state.ui.screen == SCREEN_STATS && state.mission == 5);
		close_stats(); CHECK(state.mission == 6 && state.ui.screen == SCREEN_BRIEFING);
		// "tigerlily" is only needed once
		menu_action(ACT_PLAY); say("tigerlily"); say(race ? "orc 9" : "human 9"); CHECK(state.mission == 8); menu_action(ACT_PLAY); say(race ? "orc 10" : "human 10"); CHECK(state.mission == 9);
		say("noglues");
	}
	printf("more cheats failed %d\n", failed); close_archives(); return 0;
}
