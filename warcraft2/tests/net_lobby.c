#include "test.h"
// Three players: cheats which the host allows or not, the way back to the lobby for everybody and for a pair, also from a
// saved match. Usage: net_lobby data host|anna|bert
static char role[16];
static void key(SDL_Keycode k, SDL_Keymod mod) { SDL_SetModState(mod); handle_key(k, true, false); handle_key(k, false, false); SDL_SetModState(0); }
static void type(const char *text) { key(SDLK_RETURN, 0); mp_text(text); key(SDLK_RETURN, 0); }
static bool chatted(const char *text) { for (int i = 0; i < CHAT_LINES; i++) if (strstr(state.chat.line[i].text, text)) return true; return false; }
static void picture(const char *what) { char name[64]; snprintf(name, sizeof(name), "lobby_%s_%s.ppm", role, what); state.ui.fade = FADE_TICKS; shot(name); }
static int own_hall(int owner) { auto g = &state.game; for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->unit[i].owner == owner && !is_building(g->unit[i].type)) return i; return -1; }
static void to_lobby(const char *what) { // with the buttons of the menu
	key(SDLK_F10, 0); menu_action(ACT_END_MENU); picture(what);
	CHECK(state.ui.count == 5 && state.ui.button[1].action == ACT_ASK_LOBBY);
	click(state.ui.button[1].x + 20, state.ui.button[1].y + 10);
}

int main(int argc, char **argv) {
	setvbuf(stdout, nullptr, _IOLBF, 0);
	state.core.running = true; state.music.track = -1;
	if (argc < 3 || setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0; state.settings.speed = 10;
	SDL_strlcpy(role, argv[2], sizeof(role));
	const bool host = !strcmp(role, "host"), anna = !strcmp(role, "anna"), bert = !strcmp(role, "bert");
	SDL_strlcpy(state.mp.name, host ? "Host" : anna ? "Anna" : "Bert", NET_NAME);
	state.core.pref[0] = 0;
	if (host) { SDL_CreateDirectory("lobby.dir"); SDL_strlcpy(state.core.pref, "lobby.dir/", sizeof(state.core.pref)); for (int i = 0; i < SAVE_SLOTS; i++) SDL_RemovePath(save_path(i, "sav")); }
	char map[1200]; snprintf(map, sizeof(map), "%s/MUTTON.PUD", argv[1]);
	net_open(host ? nullptr : "127.0.0.1", map, 3, 6399, -1);
	auto g = &state.game;
	auto n = &state.net;
	if (host) { click(100, 383); click(100, 403); CHECK(n->cheats && list_current(LIST_CHEATS) == 1); picture("cheats"); }
	int phase = 0, last = -1, gold = 0, oil = 0;
	bool was = false;
	const uint64_t start = SDL_GetTicks();
	while (SDL_GetTicks() - start < 60000 && phase < 4) {
		update_game();
		if (!n->active) break;
		if (!n->started) {
			if (was) { // everybody is back in the lobby
				was = false; last = -1; phase++;
				printf("phase %d\n", phase);
				CHECK(state.ui.screen == SCREEN_SETUP && !g->dialog && !g->typing);
				for (int i = 0; i < 40; i++) { update_game(); SDL_Delay(5); }
				CHECK(n->active && !n->started && seats_taken() == (phase == 1 ? 3 : 2)); CHECK(host || !n->seats[n->seat].ready || phase == 4);
				CHECK(n->cheats == (phase == 1)); CHECK(n->loaded == (phase == 3));
				picture(phase == 1 ? "back" : phase == 2 ? "pair" : "saved");
				if (phase == 3) { phase = 4; const uint64_t end = SDL_GetTicks() + 500; while (SDL_GetTicks() < end) { update_game(); SDL_Delay(5); } break; }
				if (host && phase == 1) { click(100, 383); click(100, 365); CHECK(!n->cheats); }
				if (!host) { click(510, 414); CHECK(n->seats[n->seat].ready); }
			}
			if (host && phase) {
				bool ready = seats_taken() == (phase == 1 ? 3 : 2);
				for (int s = 0; s < NET_PLAYERS; s++) if (n->seats[s].state == SEAT_TAKEN) ready &= n->seats[s].ready;
				if (ready) { SDL_Delay(100); click(510, 414); CHECK(n->started); }
			}
			SDL_Delay(2); continue;
		}
		was = true;
		if (g->tick == last) { SDL_Delay(1); continue; }
		last = g->tick;
		const int me = g->player;
		if (g->tick % 25 == 0) printf("tick %d %016llx\n", phase * 100000 + g->tick, (unsigned long long)game_hash());
		if (phase == 0) {
			if (g->tick == 5) { CHECK(n->cheats && !g->cheats); gold = g->gold[me]; oil = g->oil[me]; }
			if (g->tick == 20 && anna) type("on screen");
			if (g->tick == 60) { CHECK(g->cheats == CHEAT_SIGHT && g->visible[0] && g->cheated); CHECK(strstr(g->message, "Anna - ") && strstr(g->message, "aktiviert")); CHECK(g->seen[0] == g->people); picture("sight"); }
			if (g->tick == 70 && bert) type("It is a good day to die");
			if (g->tick == 100) { CHECK(g->cheats == (CHEAT_SIGHT | CHEAT_GOD));
				for (int k = 0; k < NET_PLAYERS; k++) if (g->people >> k & 1) { const int i = own_hall(k); CHECK(i >= 0 && is_godlike(k)); const int hp = g->unit[i].hp; hurt(&(unit_t){ .owner = NEUTRAL }, -1, i, 10); CHECK(g->unit[i].hp == hp); } }
			if (g->tick == 110 && host) { type("glittering prizes"); type("make it so"); }
			if (g->tick == 120 && anna) type("valdez");
			if (g->tick == 130 && bert) type("unite the clans");
			if (g->tick == 135 && anna) type("on screen");
			if (g->tick == 180) { CHECK(g->gold[me] == gold + 10000 && g->oil[me] == oil + 10000); CHECK(g->cheats == (CHEAT_GOD | CHEAT_BUILD) && !g->dialog && !g->visible[0]); CHECK(chatted("Bert - unite the clans") == !bert); }
			if (g->tick == 190 && anna) { menu_action(ACT_ASK_LOBBY); CHECK(!g->dialog && strstr(state.mp.notice, "Host")); state.mp.notice[0] = 0; } // three players need the host
			if (g->tick == 250 && host) { to_lobby("menu"); CHECK(g->dialog == DIALOG_ASK); picture("ask"); click(state.ui.button[0].x + 20, state.ui.button[0].y + 10); CHECK(!n->started); }
		} else if (phase == 1) {
			if (g->tick == 5) CHECK(!n->cheats && !g->cheats && count_bits(g->people) == 3);
			if (g->tick == 20 && anna) type("on screen");
			if (g->tick == 60) { CHECK(!g->cheats && !g->visible[0]); CHECK(chatted("Anna - on screen") == !anna); }
			if (g->tick == 80 && bert) { menu_action(ACT_QUIT); break; }
			if (g->tick == 200) CHECK(count_bits(g->people & ~g->gone) == 2);
			if (g->tick == 250 && anna) { to_lobby("menu"); CHECK(g->dialog == DIALOG_ASK); click(state.ui.button[0].x + 20, state.ui.button[0].y + 10); } // two do not
		} else if (phase == 2) {
			if (g->tick == 52 && host) { key(SDLK_F11, 0); mp_text("Partie"); key(SDLK_RETURN, 0); list_saves(); CHECK(state.saves.count == 1); key(SDLK_F12, 0); key(SDLK_RETURN, 0); CHECK(n->loaded && g->tick == 52); last = 52; }
			if (g->tick == 150 && host) { key(SDLK_R, SDL_KMOD_LCTRL); CHECK(g->dialog == DIALOG_ASK && g->question == STR_ASK_RESTART); key(SDLK_ESCAPE, 0); CHECK(!g->dialog); menu_action(ACT_ASK_LOBBY); menu_action(ACT_LOBBY); }
			if (g->tick == 100 && anna) { key(SDLK_R, SDL_KMOD_LCTRL); CHECK(!g->dialog && strstr(state.mp.notice, "Host")); state.mp.notice[0] = 0; }
		}
	}
	CHECK(phase == (bert ? 1 : 4)); if (bert) CHECK(state.ui.screen == SCREEN_MENU);
	printf("%s failed %d\n", role, failed);
	net_close();
}
