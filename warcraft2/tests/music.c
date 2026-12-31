#define main unused_main
#include "engine.c"
#undef main
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d\n", __LINE__); failed++; } } while (0)
int main(int argc, char **argv) {
	int failed = 0;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0; load_instruments(); CHECK(state.music.bank.size == 3622);
	static int16_t buf[AUDIO_CHUNK];
	open_menu(SCREEN_MENU); choose_music(); CHECK(state.music.track == SONG_MENU);
	for (int r = 0; r < 2; r++) {
		open_briefing(r); choose_music(); CHECK(state.music.track == SONG_BRIEFING + r);
		start_map(r ? (ids->map+1) : ids->map, r); set_screen(SCREEN_GAME); choose_music();
		const int first = r ? SONG_ORC : SONG_HUMAN; CHECK(state.music.track == first);
		int changes = 0, last = first;
		for (int n = 0; n < AUDIO_RATE / AUDIO_CHUNK * 700; n++) { mix_music(buf, AUDIO_CHUNK); choose_music(); if (state.music.track != last) { CHECK(state.music.track == first || state.music.track == first + 1); last = state.music.track; changes++; } }
		printf("race %d: %d song changes in 700 s\n", r, changes); CHECK(changes >= 4);
		state.stats.won = true; state.ui.screen = SCREEN_STATS; choose_music(); CHECK(state.music.track == SONG_VICTORY + r);
		for (int n = 0; n < AUDIO_RATE / AUDIO_CHUNK * 60; n++) mix_music(buf, AUDIO_CHUNK);
		CHECK(state.music.track == SONG_VICTORY + r);
		state.stats.won = false; choose_music(); CHECK(state.music.track == SONG_DEFEAT + r); state.ui.screen = SCREEN_GAME;
	}
	state.music.mute = true; mix_music(buf, AUDIO_CHUNK); for (int i = 0; i < AUDIO_CHUNK; i++) CHECK(!buf[i]);
	printf("music failed %d\n", failed); close_archives(); return 0;
}
