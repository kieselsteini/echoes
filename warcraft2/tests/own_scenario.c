#include "test.h"
// The end menu has one button for a mission and another one for an own scenario, which leads to its settings. Buildings burn.
static void end_menu(const char *name) { handle_key(SDLK_F10, true, false); menu_action(ACT_END_MENU); state.ui.fade = FADE_TICKS; shot(name); }
int main(int c, char **v) { (void)c;
	state.core.running = true; state.music.track = -1; if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(v[1]); load_settings(); state.settings.tips = 0; auto g = &state.game;
	start_map(mission_map(0), 0); set_screen(SCREEN_GAME); state.ui.fade = FADE_TICKS;
	int hurt = 0; for (int i = 0; i < g->units; i++) if (g->unit[i].owner == g->player && is_building(g->unit[i].type)) { g->unit[i].hp = unit_info(&g->unit[i])->hp * (hurt++ & 1 ? 4 : 6) / 10; move_camera(g->unit[i].x * TILE - 200, g->unit[i].y * TILE - 200); }
	CHECK(hurt); shot("fire.ppm");
	end_menu("end_mission.ppm"); CHECK(state.ui.count == 5 && state.ui.button[1].action == ACT_ASK_RESTART); menu_action(ACT_RESUME);
	open_custom(); state.net.scenario = 25; read_map(); choose(LIST_ENEMIES, 1); start_custom();
	end_menu("end_custom.ppm"); CHECK(state.ui.count == 5 && state.ui.button[1].action == ACT_ASK_CUSTOM);
	click(state.ui.button[1].x + 20, state.ui.button[1].y + 10); CHECK(g->dialog == DIALOG_ASK && g->question == STR_ASK_CUSTOM); shot("ask_custom.ppm");
	click(state.ui.button[1].x + 20, state.ui.button[1].y + 10); CHECK(g->dialog == DIALOG_END);
	menu_action(ACT_ASK_CUSTOM); click(state.ui.button[0].x + 20, state.ui.button[0].y + 10);
	CHECK(state.ui.screen == SCREEN_CUSTOM && !g->dialog && state.net.custom && !state.net.active); shot("custom_again.ppm");
	start_custom(); CHECK(state.ui.screen == SCREEN_GAME && !g->dialog);
	handle_key(SDLK_ESCAPE, true, false); SDL_SetModState(SDL_KMOD_LCTRL); handle_key(SDLK_R, true, false); SDL_SetModState(0); CHECK(g->dialog == DIALOG_ASK && g->question == STR_ASK_RESTART);
	menu_action(ACT_RESTART); CHECK(state.net.custom && !g->tick && !g->dialog && state.ui.screen == SCREEN_GAME);
	printf("failed %d\n", failed);
}
