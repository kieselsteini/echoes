#define main unused_main
#include "engine.c"
#undef main
int main(int argc, char **argv) {
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_instruments(); load_settings();
	SDL_setenv_unsafe("SDL_AUDIO_DRIVER", "dummy", 1); SDL_Init(SDL_INIT_AUDIO);
	const SDL_AudioSpec spec = { SDL_AUDIO_U8, 1, 11025 };
	state.audio.voices[0] = SDL_CreateAudioStream(&spec, &spec);
	int failed = 0;
	for (int k = 0; k < 28; k++) {
		state.mission = k / 2;
		open_briefing(k & 1);
		const int n = SDL_GetAudioStreamQueued(state.audio.voices[0]);
		if (n < 22050 * 10) { failed++; printf("briefing %d silent (%d)\n", k, n); }
		if (k < 6) printf("briefing %d: %.1f s\n", k, n / 22050.0);
		set_screen(SCREEN_GAME);
		if (SDL_GetAudioStreamQueued(state.audio.voices[0]) || SDL_GetAudioStreamAvailable(state.audio.voices[0])) { failed++; puts("narrator goes on"); }
	}
	state.mission = 0; open_mission(0); choose_music(); if (state.ui.screen != SCREEN_ACT || state.music.track != -1) { failed++; puts("music on act screen"); }
	open_briefing(0); choose_music(); if (state.music.track < 0) { failed++; puts("no briefing music"); }
	printf("narrator failed %d\n", failed);
}
