#define main unused_main
#include "engine.c"
#undef main
int main(int argc, char **argv) {
	int failed = 0;
	state.core.running = true; state.music.track = -1;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0;
	auto g = &state.game;
	for (int race = 0; race < 2; race++) {
		state.mission = 1; start_map(mission_map(race), race); set_screen(SCREEN_GAME); g->cheats |= CHEAT_NEVER;
		static int hp[UNITS_MAX], owner[UNITS_MAX];
		int waiting = 0;
		for (int i = 0; i < g->units; i++) { hp[i] = g->unit[i].hp; owner[i] = g->unit[i].owner; waiting += g->rescue[g->unit[i].owner & 15]; }
		for (int k = 0; k < TICK_RATE * 300; k++) {
			update_game();
			for (int i = 0; i < g->units; i++) {
				const unit_t *u = &g->unit[i];
				if (!u->used || !g->rescue[u->owner & 15]) continue;
				if (u->order == ORDER_ATTACK || u->hp < hp[i]) { failed++; printf("race %d unit %d type %d order %d hp %d/%d\n", race, i, u->type, u->order, u->hp, hp[i]); k = INT32_MAX - 1; break; }
			}
			for (int i = 0; i < g->units; i++) { const unit_t *u = &g->unit[i]; if (u->used && u->order == ORDER_ATTACK && u->target >= 0 && g->unit[u->target].used && g->rescue[g->unit[u->target].owner & 15]) { failed++; puts("somebody attacks a waiting unit"); k = INT32_MAX - 1; break; } }
			if (k == INT32_MAX - 1) break;
		}
		// a rescued unit keeps its colour
		for (int i = 0; i < g->units; i++) if (g->unit[i].used && g->rescue[g->unit[i].owner & 15] && !is_building(g->unit[i].type)) {
			const int color = g->unit[i].owner; int x, y;
			if (!find_exit(&g->unit[i], false, &x, &y)) continue;
			add_unit(race, g->player, x, y); rescue_units();
			if (g->unit[i].owner != g->player || g->unit[i].color != color) { failed++; puts("colour or owner wrong"); }
			break;
		}
		printf("race %d: %d waiting\n", race, waiting);
	}
	// a corpse does not block
	state.mission = 0; start_map(mission_map(0), 0);
	int a = -1; for (int i = 0; i < g->units; i++) if (g->unit[i].used && !is_building(g->unit[i].type) && g->unit[i].owner == g->player) a = i;
	const int x = g->unit[a].x, y = g->unit[a].y; g->unit[a].hp = 1;
	unit_t foe = g->unit[a]; foe.owner = 1; for (int k = 0; k < 50 && !g->unit[a].dying; k++) damage(&foe, -1, a);
	if (!g->unit[a].dying || !is_free(x, y)) { failed++; puts("corpse blocks"); }
	const int b = add_unit(0, g->player, x, y); remove_unit(a); if (is_free(x, y) || g->occupied[y * g->width + x] != b + 1) { failed++; puts("unit above corpse lost its tile"); }
	// a destroyed wall makes a noise
	state.mission = 1; start_map(mission_map(0), 0); set_screen(SCREEN_GAME);
	for (int wy = 0; wy < g->height; wy++) for (int wx = 0; wx < g->width; wx++) if (wall_at(wx, wy)) {
		const int u = add_unit(0, g->player, wx, wy + 1); g->cam_x = SDL_max(wx * TILE - 224, 0); g->cam_y = SDL_max(wy * TILE - 224, 0); update_sight();
		const int before = state.sound.played;
		for (int k = 0; k < 100 && wall_at(wx, wy); k++) hit_wall(&g->unit[u], wx, wy);
		if (state.sound.played == before || state.sound.last < SFX_COLLAPSE || state.sound.last > SFX_COLLAPSE + 2) { failed++; printf("wall silent, last %d\n", state.sound.last); }
		wy = g->height; break;
	}
	printf("rescue failed %d\n", failed);
	return 0;
}
