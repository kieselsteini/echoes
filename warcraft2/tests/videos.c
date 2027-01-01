// The videos of the CD: all frames can be decoded, and each one is shown where the original does it. Needs MUDDAT.CUD.
#include "test.h"

static void key(const SDL_Keycode k) { handle_key(k, true, false); handle_key(k, false, false); }
static bool shows(const int video) { return state.ui.screen == SCREEN_VIDEO && state.ui.video == video; }

int main(int argc, char **argv) {
	(void)argc;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings();
	if (!state.data[ARC_MUD].count) { puts("no MUDDAT.CUD\nfailed 0"); return 0; }

	static const int FRAMES[VIDEO_COUNT] = { 140, 1326, 110, 216, 314, 119, 194, 343, 594, 720 };
	state.demo.active = false;
	for (int v = 0; v < VIDEO_COUNT; v++) {
		play_video(v); CHECK(shows(v));
		int n = 0;
		while (next_frame()) if (++n == FRAMES[v] / 2) { char name[32]; SDL_snprintf(name, sizeof(name), "video%d.ppm", v); shot(name); }
		printf("video %d: %dx%d, %d frames\n", v, state.smk.width, state.smk.height, n);
		CHECK(n == FRAMES[v]);
	}

	// the first start shows the intro, later ones do not
	state.settings.intro = 0;
	play_video(VIDEO_LOGO); CHECK(shows(VIDEO_LOGO)); key(' '); CHECK(shows(VIDEO_INTRO)); key(' '); CHECK(state.ui.screen == SCREEN_TITLE);
	CHECK(state.settings.intro);
	play_video(VIDEO_LOGO); key(' '); CHECK(state.ui.screen == SCREEN_TITLE);
	menu_action(ACT_REPLAY); CHECK(shows(VIDEO_INTRO)); key(' '); CHECK(state.ui.screen == SCREEN_MENU);

	// old files of the settings are one byte shorter
	SDL_strlcpy(state.core.pref, "./", sizeof(state.core.pref));
	state.settings.music = 3; state.settings.intro = 1; save_settings(); load_settings(); CHECK(state.settings.music == 3 && state.settings.intro);
	SDL_SaveFile("settings.dat", &state.settings, offsetof(settings_t, intro)); load_settings(); CHECK(state.settings.music == 3 && !state.settings.intro);
	state.core.pref[0] = 0;

	for (int race = 0; race < 2; race++) {
		for (state.mission = 0; state.mission < MISSIONS; state.mission++) {
			const int m = state.mission, video = m == 4 ? 2 : m == 7 ? 4 : m == 11 ? 6 : 0;
			open_mission(race);
			if (!m || video) { CHECK(state.ui.screen == SCREEN_ACT); key(' '); }
			if (video) { CHECK(shows(video + race)); key(' '); }
			CHECK(state.ui.screen == SCREEN_BRIEFING);
			if (video) { open_mission(race); CHECK(state.ui.screen == SCREEN_BRIEFING); } // not again after a defeat
		}
		state.mission = MISSIONS - 1;
		open_ending(); CHECK(shows(VIDEO_ENDING + race)); choose_music(); CHECK(state.music.track == -1);
		key(' '); CHECK(state.ui.screen == SCREEN_ENDING);
	}

	// without the file everything goes on
	state.data[ARC_MUD].count = 0; state.settings.intro = 0; state.ui.replay = false; state.ui.last_act = state.ui.last_video = 0;
	play_video(VIDEO_LOGO); key(' '); CHECK(state.ui.screen == SCREEN_TITLE && !state.settings.intro);
	menu_action(ACT_REPLAY); CHECK(shows(VIDEO_LOGO)); key(' '); CHECK(state.ui.screen == SCREEN_MENU);
	state.mission = 4; open_mission(0); key(' '); CHECK(state.ui.screen == SCREEN_BRIEFING);
	open_ending(); CHECK(state.ui.screen == SCREEN_ENDING);
	printf("failed %d\n", failed);
	return 0;
}
