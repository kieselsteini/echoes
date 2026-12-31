#include "test.h"
// Three players and a computer: chat, alliances, a saved, restarted and loaded match, a player who is thrown out, the shared
// victory, and a host who has lost. Usage: net_allies data host|anna|bert allies|watch
static char role[16];
static int slot_named(const char *name) { for (int k = 0; k < NET_PLAYERS; k++) if (!strcmp(state.game.names[k], name)) return k; return -1; }
static bool chatted(const char *text) { for (int i = 0; i < CHAT_LINES; i++) if (strstr(state.chat.line[i].text, text)) return true; return false; }
static void key(SDL_Keycode k, SDL_Keymod mod) { SDL_SetModState(mod); handle_key(k, true, false); handle_key(k, false, false); SDL_SetModState(0); }
static void type(const char *text) { key(SDLK_RETURN, 0); mp_text(text); key(SDLK_RETURN, 0); }
static void remove_player(int k) { auto g = &state.game; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == k) remove_unit(i); }
static bool foes(int a, int b) { return are_enemies(&(unit_t){ .owner = (uint8_t)a }, &(unit_t){ .owner = (uint8_t)b }); }
static void picture(const char *what) { char name[64]; snprintf(name, sizeof(name), "allies_%s_%s.ppm", role, what); state.ui.fade = FADE_TICKS; shot(name); }
static void check_box(int i) { const control_t c = state.ui.control[i]; click(c.x + 8, c.y + 8); }

int main(int argc, char **argv) {
	setvbuf(stdout, nullptr, _IOLBF, 0);
	state.core.running = true; state.music.track = -1;
	if (argc < 4 || setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0; state.settings.speed = 10;
	SDL_strlcpy(role, argv[2], sizeof(role));
	const bool host = !strcmp(role, "host"), anna = !strcmp(role, "anna"), bert = !strcmp(role, "bert"), watch = !strcmp(argv[3], "watch");
	SDL_strlcpy(state.mp.name, host ? "Host" : anna ? "Anna" : "Bert", NET_NAME);
	state.core.pref[0] = 0;
	char map[1200]; snprintf(map, sizeof(map), "%s/MUTTON.PUD", argv[1]);
	if (host && !watch) { SDL_CreateDirectory("allies.dir"); SDL_strlcpy(state.core.pref, "allies.dir/", sizeof(state.core.pref)); for (int i = 0; i < SAVE_SLOTS; i++) SDL_RemovePath(save_path(i, "sav")); }
	net_open(host ? nullptr : "127.0.0.1", map, 3, 6299, -1);
	if (host) { auto n = &state.net; n->seats[1].state = SEAT_COMPUTER; for (int k = 4; k < NET_PLAYERS; k++) n->seats[k].state = SEAT_CLOSED; n->rules.resources = 3; }
	auto g = &state.game;
	int phase = 0, last = -1, ended = 0;
	uint64_t saved = 0;
	bool stalled = false, thrown = false, told = false, watched = false;
	const uint64_t start = SDL_GetTicks();
	while (SDL_GetTicks() - start < 90000) {
		update_game();
		if (!state.net.active) break;
		if (!state.net.started) { SDL_Delay(2); continue; }
		if (is_waiting() && host && !watch && phase == 2 && !thrown) {
			picture("waiting"); CHECK(missing_players() == 1 << slot_named("Bert"));
			key(SDLK_F2, SDL_KMOD_LALT); thrown = true; CHECK(state.net.peers == 1);
		}
		if (g->tick == last) { SDL_Delay(1); continue; }
		if (g->tick < last || (phase == 1 && g->tick > last + 1)) { phase++; printf("phase %d at %d\n", phase, g->tick); }
		last = g->tick;
		const int h = slot_named("Host"), a = slot_named("Anna"), b = slot_named("Bert"), me = g->player;
		const int computer = find_alive() & ~g->people;
		if (g->tick % 50 == 0) printf("tick %d %016llx\n", phase * 100000 + g->tick, (unsigned long long)game_hash());
		if (watch) {
			if (g->tick == 100) remove_player(h);
			if (g->tick == 150) { CHECK(g->fallen == 1 << h); CHECK((g->dialog == DIALOG_DEFEAT) == host); if (!host) CHECK(strstr(g->message, "Host") && strstr(g->message, "eliminiert")); }
			if (g->tick == 160 && host) { key(SDLK_RETURN, 0); CHECK(state.net.watching && !g->dialog && state.ui.screen == SCREEN_GAME); picture("watching"); watched = true; }
			if (g->tick == 600) { for (int k = 0; k < NET_PLAYERS; k++) if (k != a) remove_player(k); }
			if (g->tick == 660 && !host) CHECK(g->dialog == (anna ? DIALOG_VICTORY : DIALOG_DEFEAT));
			if (g->tick == 700 && !host) { key(SDLK_RETURN, 0); CHECK(state.ui.screen == SCREEN_STATS); }
			continue;
		}
		if (phase == 0) {
			if (g->tick == 10) { CHECK(h >= 0 && a >= 0 && b >= 0 && me == (host ? h : anna ? a : b)); CHECK(!(computer & (computer - 1)) && computer && (g->roster & computer)); CHECK(foes(h, a) && foes(a, b)); }
			if (g->tick == 60 && anna) type("Gr\xc3\xbc\xc3\x9f" "e an alle");
			if (g->tick == 100 && bert) { state.input.x = PANEL_X + PANEL_W + 9; state.input.y = 5; click(state.input.x, 5); CHECK(g->dialog == DIALOG_ADDRESSEES); picture("addressees");
				for (int i = 0; i < state.choice.count; i++) if (state.choice.slot[i] == a) check_box(i);
				picture("addressees2"); key(SDLK_RETURN, 0); CHECK(!g->dialog && state.chat.mask == (uint8_t)~(1 << b | 1 << a | ~g->people)); type("geheim"); CHECK(g->message_ticks); }
			if (g->tick == 400) { CHECK(chatted("Anna - Gr\x81\xe1" "e an alle") == !anna); CHECK(chatted("Bert - geheim") == host); picture("chat"); }
			if (g->tick == 300 && !bert) { click(PANEL_X + 9, 5); CHECK(g->dialog == DIALOG_ALLIES); const int friend = host ? a : h; for (int i = 0; i < state.choice.count; i++) if (state.choice.slot[i] == friend) check_box(i);
				check_box(state.choice.count); picture("allies"); key('o', 0); CHECK(!g->dialog); }
			if (g->tick == 350) { CHECK(!foes(h, a) && !foes(a, h) && foes(h, b) && foes(b, h) && g->shared == (1 << h | 1 << a)); for (int k = 0; k < NET_PLAYERS; k++) if (computer >> k & 1) CHECK(foes(k, h) && foes(a, k)); }
			if (g->tick == 500 && !host) { menu_action(ACT_LOAD); CHECK(strstr(state.mp.notice, "Host")); picture("notice"); state.mp.notice[0] = 0; CHECK(!g->dialog); }
			if (g->tick == 602 && host) { saved = game_hash(); key(SDLK_F11, 0); CHECK(g->dialog == DIALOG_SAVE); mp_text("Partie"); picture("save"); key(SDLK_RETURN, 0); CHECK(!g->dialog && state.saves.count == 0); list_saves(); CHECK(state.saves.count == 1 && state.saves.list[0].players == 3); }
			if (g->tick == 900 && host) { menu_action(ACT_RESTART); CHECK(g->tick == 0); }
		} else if (phase == 1) {
			if (g->tick == 100) CHECK(!g->allied[h] && !g->shared && foes(h, a));
			if (g->tick == 300 && host) { key(SDLK_F12, 0); CHECK(g->dialog == DIALOG_LOAD && state.saves.count == 1); key(SDLK_RETURN, 0); CHECK(g->tick == 602 && game_hash() == saved && !g->dialog); }
		} else {
			if (g->tick == 620) { int seen = 0; for (int i = 0; i < g->width * g->height; i++) seen += g->explored[i]; CHECK(seen > 50 && seen < 4000); CHECK(!foes(h, a) && foes(h, b) && state.net.loaded && !g->selected && g->race == g->nation[me]); picture("loaded"); }
			if (g->tick == 900 && bert && !stalled) { stalled = true; SDL_Delay(5000); }
			if (thrown || g->gone) { if (!told && g->gone) { told = true; CHECK(g->gone == 1 << b && strstr(g->message, "Bert") && strstr(g->message, "herausgeworfen")); } }
			if (g->tick == 1200) { CHECK(told && !g->dialog); for (int k = 0; k < NET_PLAYERS; k++) if (computer >> k & 1) remove_player(k); }
			if (g->tick == 1260) { CHECK(g->dialog == DIALOG_VICTORY); picture("victory"); }
			if (g->tick == 1300) ended = 1;
			if (ended && host) { for (int i = 0; i < 100; i++) { update_game(); SDL_Delay(10); if (!state.net.peers) break; } menu_action(ACT_FINISH); break; }
			if (ended) { menu_action(ACT_FINISH); break; }
		}
	}
	if (watch) { CHECK(host == watched); CHECK(state.ui.screen == SCREEN_STATS); state.ui.ticks = 1000; picture("stats"); }
	else if (bert) CHECK(stalled && state.ui.screen == SCREEN_MENU && strstr(state.mp.notice, "herausgeworfen"));
	else { CHECK(ended && phase == 2 && state.ui.screen == SCREEN_STATS && state.stats.won); state.ui.ticks = 1000; picture("stats"); }
	printf("%s failed %d\n", role, failed);
	net_close();
}
