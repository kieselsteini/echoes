// whole numbers for everything in the air: the arithmetic, flights in all directions and saves with the old floating point numbers
#include "test.h"
static void to_float(fixed_t *v) { const float f = (float)*v / FIXED; memcpy(v, &f, sizeof(f)); }
int main(int argc, char **argv) {
	(void)argc; state.core.running = true; if (setjmp(state.core.error)) return puts(state.core.message), 1;
	open_archives(argv[1]); auto g = &state.game; state.ui.fade = FADE_TICKS; state.settings = SETTINGS_DEFAULT; state.settings.tips = 0;
	uint64_t seed = 3;
	for (int i = 0; i < 100000; i++) {
		const fixed_t x = SDL_rand_r(&seed, 8192 * 60000) - 4096 * 60000, y = SDL_rand_r(&seed, 8192 * 60000) - 4096 * 60000;
		const double want = SDL_sqrt((double)x * x + (double)y * y); const fixed_t d = length_of(x, y);
		if (d > want || d + 1 <= want - 0.001) { CHECK(!"distance"); break; }
	}
	CHECK(length_of(0, 0) == 0 && length_of(3 * FIXED, -4 * FIXED) == 5 * FIXED && length_of(1, 0) == 1);
	CHECK(scale(-4096 * FIXED + 1, FIXED, 4096 * FIXED) >= -FIXED && scale(5 * FIXED, 12 * FIXED, 10 * FIXED) == 6 * FIXED);
	CHECK(pixel(-FIXED / 2) == 0 && pixel(7 * FIXED + 1) == 7 && longer(-9, 4) == 9);
	state.mission = 4; start_map(mission_map(0), 0); set_screen(SCREEN_GAME); g->dialog = 0;
	for (int i = 0; i < g->units; i++) if (g->unit[i].used) remove_unit(i);
	const int far = g->width - 3; // also over the whole map
	for (int k = 0; k < 16; k++) {
		const int x = k < 8 ? 20 + 4 * DIR_X[k] : k & 1 ? far : 2, y = k < 8 ? 20 + 4 * DIR_Y[k] : k & 2 ? far : 2;
		const int a = add_unit(UNIT_ARCHER, 0, 20, 20), b = add_unit(UNIT_CATAPULT, 1, x, y); CHECK(a >= 0 && b >= 0);
		const int hp = g->unit[b].hp, m = shoot(a, b, 0, 0); CHECK(m >= 0);
		int t = 0; while (g->missile[m].used && t++ < 1000) update_missiles();
		CHECK(t < 400 && g->unit[b].hp < hp);
		const int s = shoot(b, a, 0, 0); CHECK(s >= 0 && g->missile[s].splash); t = 0; while (g->missile[s].used && t++ < 1000) update_missiles(); CHECK(t < 700);
		if (g->unit[a].used) remove_unit(a); if (g->unit[b].used) remove_unit(b);
	}
	// a save of version 1
	const int a = add_unit(UNIT_ARCHER, 0, 20, 20), b = add_unit(UNIT_CATAPULT, 1, 26, 23), m = shoot(b, a, 0, 0); CHECK(m >= 0); update_missiles();
	effect_t *e = add_effect(EFFECT_FIREBALL, 700 * FIXED, 650 * FIXED); e->gx = -FIXED / 2; e->gy = FIXED; e->left = 90 * FIXED; e->from = g->unit[a];
	SDL_strlcpy(state.core.pref, "saves/", sizeof(state.core.pref)); SDL_CreateDirectory("saves");
	const missile_t missile = g->missile[m]; const effect_t effect = *e; const int at = (int)(e - g->effect);
	CHECK(save_game(0, "new", DIALOG_NONE));
	size_t size; uint8_t *d = SDL_LoadFile(save_path(0, "sav"), &size); save_t h; memcpy(&h, d, sizeof(h)); CHECK(h.version == SAVE_VERSION);
	typeof(state.game) *old = SDL_malloc(sizeof(*old)); memcpy(old, d + sizeof(h), sizeof(*old));
	for (int i = 0; i < MISSILES_MAX; i++) { missile_t *v = &old->missile[i]; to_float(&v->x); to_float(&v->y); to_float(&v->gx); to_float(&v->gy); to_float(&v->left); to_float(&v->way); }
	for (int i = 0; i < EFFECTS_MAX; i++) { effect_t *v = &old->effect[i]; to_float(&v->x); to_float(&v->y); to_float(&v->gx); to_float(&v->gy); to_float(&v->left); }
	h.version = 1; h.size = (typeof(h.size))save_size(&h); size = sizeof(h) + save_size(&h); memcpy(d + sizeof(h), old, save_size(&h)); memcpy(d, &h, sizeof(h)); // without the plans
	h.check = SDL_crc32(0, d + offsetof(save_t, version), size - offsetof(save_t, version)); memcpy(d, &h, sizeof(h)); SDL_SaveFile(save_path(1, "sav"), d, size);
	for (int slot = 0; slot < 2; slot++) {
		memset(g->missile, 0, sizeof(g->missile)); memset(g->effect, 0, sizeof(g->effect)); CHECK(load_game(slot));
		const missile_t *l = &g->missile[m]; const effect_t *f = &g->effect[at]; const int off = 64; // a float has 24 bits
		CHECK(l->used && abs(l->x - missile.x) <= off && abs(l->y - missile.y) <= off && abs(l->gx - missile.gx) <= off && abs(l->left - missile.left) <= off && abs(l->way - missile.way) <= off);
		CHECK(f->used && f->x == effect.x && f->y == effect.y && f->gx == effect.gx && f->gy == effect.gy && f->left == effect.left);
	}
	CHECK(!g->unit[a].blocked);
	printf("failed %d\n", failed); return failed != 0;
}
