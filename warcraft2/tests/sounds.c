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
			const bool angry = k >= 3 && k < 10; // seven lines, then the unit has calmed down
			CHECK(race ? (state.sound.last >= 5 && state.sound.last <= 30) : angry ? state.sound.last == 264 + k - 3 : (state.sound.last >= 271 && state.sound.last <= 274));
		}
		CHECK(SDL_GetAudioStreamQueued(state.audio.voices[0]) > 0);
		for (int v = 0; v < VOICES; v++) SDL_ClearAudioStream(state.audio.voices[v]);
		give_order(COMMAND_SMART, (g->unit[w].x + 2) * TILE, g->unit[w].y * TILE, -1);
		CHECK(race ? (state.sound.last >= 33 && state.sound.last <= 39) : (state.sound.last >= 275 && state.sound.last <= 278));
		for (int v = 0; v < VOICES; v++) SDL_ClearAudioStream(state.audio.voices[v]);
		state.sound.last = 0; train_unit(hall, race ? UNIT_PEON : UNIT_PEASANT);
		for (int k = 0; k < 2000 && g->unit[hall].train; k++) update_game();
		CHECK(state.sound.last == (race ? 115 : 263));
		state.sound.mute = true; const int n = state.sound.played; sound_work_done(); CHECK(n == state.sound.played); state.sound.mute = false;
	}
	// the voices of all other units, {} is only a click
	static const struct { int type, selected[2], annoyed[2], order[2], ready; } voices[] = {
		{ UNIT_KNIGHT, { 175, 178 }, { 171, 173 }, { 179, 182 }, 174 }, { UNIT_PALADIN, { 187, 190 }, { 183, 185 }, { 191, 194 }, 186 }, { UNIT_OGRE, { 201, 204 }, { 195, 199 }, { 205, 207 }, 200 },
		{ UNIT_OGRE_MAGE, { 212, 215 }, { 208, 210 }, { 216, 218 }, 211 }, { UNIT_BALLISTA, { SFX_CLICK, SFX_CLICK }, { SFX_CLICK, SFX_CLICK }, { 292, 292 }, 43 },
		{ UNIT_CATAPULT, { SFX_CLICK, SFX_CLICK }, { SFX_CLICK, SFX_CLICK }, { 292, 292 }, 44 }, { UNIT_MACHINE, { SFX_CLICK, SFX_CLICK }, { 148, 152 }, { 154, 154 }, 153 },
		{ UNIT_MACHINE + 1, { SFX_CLICK, SFX_CLICK }, { 167, 168 }, { 170, 170 }, 169 }, { UNIT_GRYPHON, { 283, 283 }, { 283, 283 }, { 284, 285 }, 283 }, { UNIT_DRAGON, { 280, 280 }, { 280, 280 }, { 281, 282 }, 279 },
		{ UNIT_SUBMARINE, { 227, 231 }, { 219, 223 }, { 233, 237 }, 225 }, { UNIT_SUBMARINE + 1, { 228, 232 }, { 239, 242 }, { 234, 238 }, 226 } };
#define SILENCE() for (int v = 0; v < VOICES; v++) SDL_ClearAudioStream(state.audio.voices[v])
#define IN(range) (state.sound.last >= range[0] && state.sound.last <= range[1])
	for (int k = 0; k < (int)SDL_arraysize(voices); k++) {
		const unit_t u = { .used = true, .type = (uint8_t)voices[k].type, .owner = (uint8_t)g->player };
		for (int n = 0; n < 20; n++) {
			SILENCE(); state.sound.clicks = 1; speak(&u, SPEECH_SELECTED); CHECK(IN(voices[k].selected));
			SILENCE(); state.sound.clicks = 4; speak(&u, SPEECH_ANNOYED); CHECK(IN(voices[k].annoyed));
			SILENCE(); speak(&u, SPEECH_ORDER); CHECK(IN(voices[k].order));
		}
		SILENCE(); sound_ready(&u); CHECK(state.sound.last == voices[k].ready);
	}
	// buildings, also in flames
	static const int houses[][3] = { { UNIT_FARM, 74, 75 }, { UNIT_BARRACKS, SFX_CLICK, SFX_CLICK }, { UNIT_CHURCH, 70, 71 }, { UNIT_STABLES, 72, 73 }, { UNIT_INVENTOR, 90, 91 }, { UNIT_AVIARY, 87, 88 },
		{ UNIT_SHIPYARD, 80, 80 }, { UNIT_HALL, SFX_CLICK, SFX_CLICK }, { UNIT_MILL, 84, 84 }, { UNIT_FOUNDRY, 89, 89 }, { UNIT_MAGE_TOWER, 92, 93 }, { UNIT_SMITH, 69, 69 }, { UNIT_REFINERY, 83, 83 }, { UNIT_PLATFORM, 82, 82 } };
	const int h = add_unit(UNIT_FARM, g->player, 4, 4); g->selected = 1; g->select[0] = h;
	unit_t *u = &g->unit[h];
	for (int k = 0; k < (int)SDL_arraysize(houses); k++) for (int orc = 0; orc < 2; orc++) {
		u->type = (uint8_t)(houses[k][0] + orc); const int max = unit_info(u)->hp;
		u->hp = max; SILENCE(); sound_selection(); CHECK(state.sound.last == houses[k][1 + orc] && !find_fire(u));
		u->hp = max * 3 / 4 - 1; SILENCE(); sound_selection(); CHECK(state.sound.last == houses[k][1 + orc] && find_fire(u) == BLAST_FIRE);
		u->hp = max / 2 - 1; SILENCE(); sound_selection(); CHECK(state.sound.last == SFX_BURNING && find_fire(u) == BLAST_FIRE + 1);
	}
	remove_unit(h);
	// animals explode, but not in a match
	for (int era = 0; era < 3; era++) for (int match = 0; match < 2; match++) {
		g->era = era; state.net.active = match;
		const int c = add_unit(UNIT_CRITTER, NEUTRAL, 4, 4); g->select[0] = c; g->selected = 1; state.sound.unit = 0;
		for (int k = 1; k <= 10; k++) {
			CHECK(!g->unit[c].dying); SILENCE(); sound_selection();
			CHECK(state.sound.last == (k == 10 && !match ? SFX_EXPLOSION : 286 + era * 2 + (k == 4)));
		}
		CHECK(!g->unit[c].dying == match); state.net.active = false; g->unit[c].used = false; occupy(c, false);
	}
	printf("sound failed %d, played %d\n", failed, state.sound.played);
	return 0;
}
