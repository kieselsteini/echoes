#define main unused_main
#include "engine.c"
#undef main
#define CHECK(c) do { if (!(c)) { failed++; printf("FAIL line %d (last %d)\n", __LINE__, state.sound.last); } } while (0)
int main(int argc, char **argv) {
	int failed = 0;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0;
	SDL_Init(SDL_INIT_AUDIO);
	const SDL_AudioSpec spec = { SDL_AUDIO_S16, 1, 44100 };
	for (int i = 0; i < VOICES; i++) state.audio.voices[i] = SDL_CreateAudioStream(&spec, &spec);
	auto g = &state.game;
	for (int i = 2; i < state.data[ARC_SND].count; i++) { const blob_t b = res(ARC_SND, i); CHECK(b.size > 44 && !memcmp(b.data, "RIFF", 4)); }
	for (int race = 0; race < 2; race++) {
		start_map(mission_map(race), race); set_screen(SCREEN_GAME);
		int w = -1, hall = -1;
		for (int i = 0; i < g->units; i++) {
			if (g->unit[i].owner == g->player && is_worker(g->unit[i].type) && w < 0) w = i;
			if (g->unit[i].owner == g->player && is_hall(g->unit[i].type)) hall = i;
		}
		g->selected = 1; g->select[0] = w; state.sound.unit = 0;
		for (int k = 0; k < 12; k++) {
			for (int v = 0; v < VOICES; v++) SDL_ClearAudioStream(state.audio.voices[v]);
			sound_selection();
			CHECK(race ? (state.sound.last >= 5 && state.sound.last <= 30) : (state.sound.last >= (k < 3 ? 270 : 263) && state.sound.last <= (k < 3 ? 273 : 269)));
		}
		CHECK(SDL_GetAudioStreamQueued(state.audio.voices[0]) > 0);
		for (int v = 0; v < VOICES; v++) SDL_ClearAudioStream(state.audio.voices[v]);
		give_order(COMMAND_SMART, (g->unit[w].x + 2) * TILE, g->unit[w].y * TILE, -1);
		CHECK(race ? (state.sound.last >= 33 && state.sound.last <= 39) : (state.sound.last >= 274 && state.sound.last <= 277));
		for (int v = 0; v < VOICES; v++) SDL_ClearAudioStream(state.audio.voices[v]);
		state.sound.last = 0; train_unit(hall, race ? UNIT_PEON : UNIT_PEASANT);
		for (int k = 0; k < 2000 && g->unit[hall].train; k++) update_game();
		CHECK(state.sound.last == (race ? 114 : 262));
		state.sound.mute = true; const int n = state.sound.played; sound_work_done(); CHECK(n == state.sound.played); state.sound.mute = false;
	}
	printf("sound failed %d, played %d\n", failed, state.sound.played);
	return 0;
}
