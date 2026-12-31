// The ruins of buildings, the pictures of every tileset, the building sites and the sounds of some attacks.
#include "test.h"
static void run(int n) { for (int i = 0; i < n; i++) update_game(); }
static int find_ruin(void) { for (int i = 0; i < state.game.units; i++) if (state.game.unit[i].used && state.game.unit[i].type >= UNIT_RUIN) return i; return -1; }
static void clear_map(void) { for (int i = 0; i < state.game.units; i++) if (state.game.unit[i].used) remove_unit(i); }
static bool taken(int x, int y, int size) { for (int v = 0; v < size; v++) for (int u = 0; u < size; u++) if (state.game.occupied[(y + v) * state.game.width + x + u]) return true; return false; }
int main(int argc, char **argv) {
	state.core.running = true; state.music.track = -1; (void)argc;
	if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(argv[1]); load_settings(); state.settings.tips = 0; state.settings.fog = 0; SDL_Init(SDL_INIT_AUDIO);
	const SDL_AudioSpec spec = { SDL_AUDIO_S16, 1, 44100 };
	for (int i = 0; i < VOICES; i++) state.audio.voices[i] = SDL_CreateAudioStream(&spec, &spec);
	auto g = &state.game;
	// every type has a picture in every tileset
	state.mission = 0; start_map(mission_map(0), 0);
	for (g->era = 0; g->era < 3; g->era++) for (int i = 0; i < (int)SDL_arraysize(INFO); i++) {
		const int id = unit_sprite(&INFO[i]); const blob_t b = res(ARC_MAIN, id);
		CHECK(id > 0 && b.size > 6 && rd16(b, 0) < 256 && rd16(b, 2) <= 128);
		if (is_building(INFO[i].type) && INFO[i].icon && !is_inert(INFO[i].type) && INFO[i].type != UNIT_PORTAL && INFO[i].type != UNIT_RUNESTONE) { const blob_t s = res(ARC_MAIN, site_sprite(INFO[i].type)); CHECK(rd16(s, 0) >= 2 && rd16(s, 2) <= 96); }
		if (INFO[i].sprite && g->era == 1) CHECK(id == INFO[i].sprite); // those of the shareware
	}
	static const int looks[][4] = { { UNIT_PORTAL, 167, 184, 185 }, { UNIT_RUNESTONE, 181, 186, 181 }, { UNIT_SUBMARINE, 43, 43, 182 }, { UNIT_CRITTER, 64, 66, 65 }, { UNIT_MACHINE + 1, 63, 63, 63 }, { UNIT_KEEP, 86, 128, 86 }, { UNIT_CASTLE, 116, 158, 116 }, { UNIT_RUIN, 188, 189, 190 }, { UNIT_RUIN + 3, 121, 163, 191 } };
	for (int k = 0; k < (int)SDL_arraysize(looks); k++) for (g->era = 0; g->era < 3; g->era++) CHECK(unit_sprite(info(looks[k][0])) == looks[k][1 + g->era]);

	// the first mission of every tileset
	bool eras[3] = {};
	for (int k = 0; k < 14; k++) {
		state.mission = k; start_map(mission_map(0), 0);
		if (eras[g->era]) continue;
		eras[g->era] = true;
		set_screen(SCREEN_GAME); g->cheats |= CHEAT_NEVER | CHEAT_SIGHT;
		for (int i = 0; i < PLAYERS; i++) g->computer[i].active = false;
		clear_map(); update_sight();
		int lx = -1, ly = 0, wx = -1, wy = 0; // a place on land and one in the water
		for (int y = 0; y + 14 < g->height; y++) for (int x = 0; x + 14 < g->width; x++) {
			bool land = true, water = true;
			for (int v = 0; v < 9; v++) for (int u = 0; u < 13; u++) { land &= is_ground(x + u, y + v); water &= is_water(x + u, y + v); }
			if (land && lx < 0) { lx = x; ly = y; }
			if (water && wx < 0) { wx = x; wy = y; }
		}
		printf("mission %d era %d land %d,%d water %d,%d\n", k, g->era, lx, ly, wx, wy);
		static const struct { int type, dx, dy, ruin; bool wet; } houses[] = { { UNIT_FARM, 0, 0, 107, false }, { UNIT_TOWER, 3, 0, 107, false }, { UNIT_BARRACKS, 6, 0, 108, false }, { UNIT_HALL, 0, 4, 109, false }, { UNIT_PLATFORM, 0, 0, 108, true }, { UNIT_SHIPYARD, 4, 0, 108, true } };
		for (int wet = 0; wet < 2; wet++) {
			const int bx = wet ? wx : lx, by = wet ? wy : ly;
			if (bx < 0) continue;
			move_camera(bx * TILE - 40, by * TILE - 40);
			char n[40];
			for (int h = 0; h < (int)SDL_arraysize(houses); h++) if (houses[h].wet == wet) {
				const int i = add_unit(houses[h].type, g->player, bx + houses[h].dx, by + houses[h].dy);
				g->unit[i].value = is_platform(houses[h].type) ? 2500 : 0;
			}
			for (int q = 0; q < 4; q++) { // the construction
				for (int i = 0; i < g->units; i++) if (g->unit[i].used) { g->unit[i].built = true; g->unit[i].timer = build_ticks(unit_info(&g->unit[i])) * (2 * q + 1) / 8; }
				snprintf(n, sizeof(n), "site%d%d%d.ppm", g->era, wet, q); state.ui.fade = FADE_TICKS; if (q < 3) shot(n);
			}
			int count = 0, list[16];
			for (int i = 0; i < g->units; i++) if (g->unit[i].used) { g->unit[i].built = false; list[count++] = i; }
			for (int c = 0; c < count; c++) {
				const unit_t old = g->unit[list[c]];
				kill(list[c], -1);
				int found = -1;
				for (int i = 0; i < g->units; i++) { const unit_t *u = &g->unit[i]; if (u->used && u->type >= UNIT_RUIN && u->x == old.x && u->y == old.y) found = i; }
				CHECK(found >= 0); if (found < 0) continue;
				const unit_t *r = &g->unit[found];
				for (int h = 0; h < (int)SDL_arraysize(houses); h++) if (houses[h].type == old.type) CHECK(r->type == houses[h].ruin);
				CHECK(r->dying == 2 && unit_info(r)->size == unit_info(&old)->size);
				if (!is_platform(old.type)) CHECK(!taken(old.x, old.y, unit_info(&old)->size)); // nothing is in the way
				else { const int p = patch_at(old.x, old.y); CHECK(p >= 0 && taken(old.x, old.y, 3) && g->unit[p].value == 2500); }
			}
			run(20); const int first = find_ruin(); CHECK(g->unit[first].frame == (wet ? 2 : 0));
			snprintf(n, sizeof(n), "ruin%d%da.ppm", g->era, wet); shot(n);
			run(200); CHECK(first == find_ruin() && g->unit[first].frame == (wet ? 3 : 1));
			snprintf(n, sizeof(n), "ruin%d%db.ppm", g->era, wet); shot(n);
			int ticks = 220; while (find_ruin() >= 0 && ticks < 3000) { run(1); ticks++; }
			printf("  gone after %d ticks\n", ticks); CHECK(ticks > 390 && ticks < 410);
			clear_map();
		}
		if (lx < 0) continue;
		// nobody raises ruins, an empty mine and a cancelled building collapse too
		const int farm = add_unit(UNIT_FARM, g->player, lx, ly); kill(farm, -1);
		const int knight = add_unit(UNIT_DEATH_KNIGHT, g->player, lx + 4, ly); g->unit[knight].mana = 255;
		raise_dead(knight, lx, ly); CHECK(find_ruin() >= 0 && g->unit[knight].mana == 255);
		clear_map();
		const int site = add_unit(UNIT_FARM, g->player, lx, ly); g->unit[site].built = true; cancel_building(site); CHECK(find_ruin() >= 0);
		// a cancelled construction returns three quarters without the oil, everything else the whole price
		static const int prices[] = { UNIT_FARM, UNIT_HALL, UNIT_SHIPYARD, UNIT_FOUNDRY };
		for (int c = 0; c < (int)SDL_arraysize(prices); c++) {
			clear_map();
			const info_t *t = info(prices[c]); const int me = g->player, b = add_unit(prices[c], me, lx, ly);
			g->gold[me] = g->lumber[me] = g->oil[me] = 1000; g->unit[b].built = true; cancel_building(b);
			CHECK(g->gold[me] == 1000 + t->gold * 3 / 4 && g->lumber[me] == 1000 + t->lumber * 3 / 4 && g->oil[me] == 1000);
		}
		clear_map(); {
			const int me = g->player, hall = add_unit(UNIT_HALL, me, lx, ly);
			const int trains[] = { UNIT_PEASANT, UNIT_KEEP };
			for (int c = 0; c < 2; c++) { g->gold[me] = g->lumber[me] = g->oil[me] = 5000; pay(me, info(trains[c]), 1); g->unit[hall].train = (uint8_t)(trains[c] + 1); cancel_building(hall); CHECK(g->gold[me] == 5000 && g->lumber[me] == 5000 && g->oil[me] == 5000 && !g->unit[hall].train); }
			pay(me, &RESEARCH[UP_SWORDS], 1); g->unit[hall].research = UP_SWORDS + 1; cancel_building(hall); CHECK(g->gold[me] == 5000 && g->lumber[me] == 5000 && !g->unit[hall].research);
		}
		clear_map();
		const int mine = add_unit(UNIT_MINE, NEUTRAL, lx, ly); g->unit[mine].value = 100;
		const int w = add_unit(UNIT_PEASANT, g->player, lx + 4, ly); set_order(&g->unit[w], ORDER_HARVEST, lx, ly, mine); g->unit[w].mine = (int16_t)mine;
		for (int t = 0; t < 2000 && find_ruin() < 0; t++) run(1);
		CHECK(find_ruin() >= 0 && g->unit[w].used && g->unit[w].carry == CARRY_GOLD && !g->unit[w].hidden);
		// the sounds of the attacks
		static const int noises[][2] = { { UNIT_MAGE, 65 }, { UNIT_DEATH_KNIGHT, 112 }, { 49, 65 }, { 51, 65 }, { UNIT_OGRE, 63 }, { UNIT_BALLISTA, 55 } };
		for (int s = 0; s < (int)SDL_arraysize(noises); s++) {
			for (int v = 0; v < VOICES; v++) SDL_ClearAudioStream(state.audio.voices[v]);
			unit_t u = g->unit[w]; u.type = (uint8_t)noises[s][0]; move_camera(u.x * TILE - 200, u.y * TILE - 200); update_sight();
			sound_hit(&u); CHECK(state.sound.last == noises[s][1]);
		}
	}
	CHECK(eras[0] && eras[1] && eras[2]);
	printf("ruins failed %d\n", failed); close_archives(); return 0;
}
