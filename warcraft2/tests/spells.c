#include "test.h"
static void tick(int n) { while (n--) update_game(); }
static int at(int type, int owner, int x, int y) { const int i = add_unit(type, owner, x, y); if (i >= 0) state.game.unit[i].order = ORDER_STOP; return i; }
static void clean(void) { auto g = &state.game; for (int i = 0; i < g->units; i++) if (g->unit[i].used) remove_unit(i); g->units = 0; memset(g->effect, 0, sizeof(g->effect)); memset(g->rune, 0, sizeof(g->rune)); memset(g->blast, 0, sizeof(g->blast)); memset(g->missile, 0, sizeof(g->missile)); for (int i = 0; i < 16; i++) g->computer[i].active = false; g->army = false; g->over = false; g->cheats |= CHEAT_NEVER; }
static void flat(int x0, int y0) { auto g = &state.game; for (int y = y0; y < y0 + 20; y++) for (int x = x0; x < x0 + 20; x++) { g->map[y * g->width + x] = TILE_GRASS; g->look[y * g->width + x] = (uint16_t)tile_mega(TILE_GRASS); } }
static int slot(int command, int arg) { for (int i = 0; i < COMMANDS_MAX; i++) if (state.ui.command[i].command == command && state.ui.command[i].arg == arg) return i; return -1; }
static int casts(int who, int spell, int x, int y, int target, int mana) { state.game.unit[who].mana = (uint8_t)mana; if (!order_cast(who, spell, x, y, target)) return 0; int n = 0; while (state.game.unit[who].order == ORDER_CAST && n++ < 400) { if ((spell == SPELL_BLIZZARD || spell == SPELL_DECAY) && state.game.unit[who].mana < SPELL[spell].cost) break; tick(1); } return n; }
int main(int c, char **v) { (void)c; if (setjmp(state.core.error)) { puts(state.core.message); return 1; }
	open_archives(v[1]); load_settings(); state.settings.tips = 0; auto g = &state.game;
	state.mission = 13; start_map(mission_map(0), 0); set_screen(SCREEN_GAME); clean(); flat(10, 10); g->cheats |= CHEAT_SIGHT;
	const int me = g->player, foe = me == 1 ? 0 : 1; g->allowed[me] = g->upgrades_allowed[me] = g->spells_allowed[me] = ~0u; g->gold[me] = g->lumber[me] = g->oil[me] = 50000;
	memset(g->explored, 1, sizeof(g->explored)); g->cam_x = g->cam_y = 12 * TILE;
	// research
	g->spells[me] = SPELLS_KNOWN; int tower = at(80, me, 12, 12); g->select[0] = tower; g->selected = 1; draw_screen(); shot("s_tower.ppm");
	int n = 0; for (int k = 0; k < COMMANDS_MAX; k++) n += state.ui.command[k].command == COMMAND_RESEARCH; printf("tower buttons %d\n", n); CHECK(n >= 5);
	for (int k = 0; k < COMMANDS_MAX; k++) if (state.ui.command[k].command == COMMAND_RESEARCH) { run_command(k); break; }
	CHECK(g->unit[tower].research); tick(12000); printf("known %x\n", g->spells[me]); CHECK(g->spells[me] != SPELLS_KNOWN);
	g->spells[me] = g->spells[foe] = ~0u;
	// buttons and mana
	for (int t = 10; t < 14; t++) { clean(); const int u = at(t, me, 20, 20); CHECK(g->unit[u].mana == 85); g->select[0] = u; g->selected = 1; draw_screen(); int b = 0; for (int s = 0; s < SPELLS; s++) if (SPELL[s].cost && SPELL[s].caster == t) { b++; CHECK(slot(COMMAND_CAST, s) == SPELL[s].slot); } printf("type %d: %d spells\n", t, b); char f[32]; SDL_snprintf(f, sizeof f, "s_b%d.ppm", t); shot(f); tick(400); CHECK(g->unit[u].mana == 95); tick(8000); CHECK(g->unit[u].mana == 255); }
	int u, t, w;
	#define NEW(T) clean(); u = at(T, me, 18, 20)
	NEW(12); t = at(0, me, 21, 20); g->unit[t].hp = 10; CHECK(casts(u, SPELL_HEALING, 21, 20, t, 255)); printf("heal %d mana %d\n", g->unit[t].hp, g->unit[u].mana); CHECK(g->unit[t].hp == 50 && g->unit[u].mana == 15);
	NEW(12); t = at(55, foe, 21, 20); CHECK(casts(u, SPELL_EXORCISM, 21, 20, -1, 255)); printf("exo %d/%d\n", g->unit[t].hp, g->unit[u].mana); CHECK(g->unit[t].dying || !g->unit[t].used || g->unit[t].hp < 0 || g->unit[t].hp < 40);
	NEW(12); g->cheats &= ~CHEAT_SIGHT; memset(g->explored, 0, sizeof(g->explored)); CHECK(casts(u, SPELL_VISION, 60, 60, -1, 255)); tick(20); CHECK(g->explored[60 * g->width + 60]); CHECK(g->unit[u].mana <= 186); g->cheats |= CHEAT_SIGHT; memset(g->explored, 1, sizeof(g->explored));
	NEW(10); t = at(1, foe, 24, 20); w = at(1, foe, 26, 20); g->unit[t].hp = 60; CHECK(casts(u, SPELL_FIREBALL, 24, 20, -1, 255)); tick(12); shot("s_fire.ppm"); tick(100); printf("fireball %d %d\n", g->unit[t].hp, g->unit[w].hp); CHECK(g->unit[t].hp < 60);
	NEW(10); t = at(0, me, 20, 20); w = at(74, foe, 21, 18); int hp = g->unit[w].hp; CHECK(casts(u, SPELL_FLAME_SHIELD, 20, 20, t, 255)); tick(120); n = 0; for (int k = 0; k < EFFECTS_MAX; k++) n += g->effect[k].used; CHECK(n == 5); shot("s_flame.ppm"); printf("flames %d of %d\n", g->unit[w].hp, hp); CHECK(g->unit[w].hp < hp && g->unit[t].hp == 60); tick(600); for (int k = 0; k < EFFECTS_MAX; k++) CHECK(!g->effect[k].used);
	NEW(10); t = at(1, foe, 24, 20); g->unit[t].wait = 0; CHECK(casts(u, SPELL_SLOW, 24, 20, t, 85)); CHECK(g->unit[t].haste < 0 && g->unit[u].mana <= 37); const int un[] = { 0 }; (void)un;
	NEW(10); t = at(0, me, 20, 20); CHECK(casts(u, SPELL_INVISIBILITY, 20, 20, t, 255)); CHECK(g->unit[t].invisible > 1900 && is_unseen(&g->unit[t], foe)); w = at(1, foe, 21, 20); tick(100); CHECK(g->unit[w].target != t); g->unit[t].bloodlust = 100; g->unit[t].haste = 100; g->unit[t].armored = 100; draw_screen(); shot("s_signs.ppm");
	NEW(10); t = at(1, foe, 24, 20); CHECK(casts(u, SPELL_POLYMORPH, 24, 20, t, 255)); int animals = 0, orcs = 0; for (int k = 0; k < g->units; k++) if (g->unit[k].used) { animals += g->unit[k].type == UNIT_CRITTER; orcs += g->unit[k].type == 1; } CHECK(animals == 1 && !orcs);
	NEW(10); t = at(75, foe, 24, 18); hp = g->unit[t].hp; CHECK(casts(u, SPELL_BLIZZARD, 25, 19, -1, 100)); shot("s_bliz.ppm"); CHECK(g->unit[u].mana < 25); tick(900); printf("blizzard %d of %d\n", g->unit[t].hp, hp); CHECK(g->unit[t].hp < hp); for (int k = 0; k < EFFECTS_MAX; k++) CHECK(!g->effect[k].used);
	NEW(11); t = at(74, foe, 24, 18); hp = g->unit[t].hp; CHECK(casts(u, SPELL_DECAY, 25, 19, -1, 100)); shot("s_decay.ppm"); tick(900); printf("decay %d of %d\n", g->unit[t].hp, hp); CHECK(g->unit[t].hp < hp); for (int k = 0; k < EFFECTS_MAX; k++) CHECK(!g->effect[k].used);
	NEW(13); CHECK(casts(u, SPELL_EYE, 18, 20, -1, 255)); t = -1; for (int k = 0; k < g->units; k++) if (g->unit[k].used && g->unit[k].type == UNIT_EYE) t = k; CHECK(t >= 0); g->select[0] = t; g->selected = 1; draw_screen(); shot("s_eye.ppm"); n = 0; while (g->unit[t].used && !g->unit[t].dying && n++ < 5000) tick(1); printf("eye lives %d ticks\n", n); CHECK(n > 700 && n < 1100);
	NEW(13); t = at(1, me, 20, 20); CHECK(casts(u, SPELL_BLOODLUST, 20, 20, t, 85)); CHECK(g->unit[t].bloodlust > 900);
	NEW(13); CHECK(casts(u, SPELL_RUNES, 24, 20, -1, 255)); n = 0; for (int k = 0; k < RUNES_MAX; k++) n += g->rune[k].left > 0; CHECK(n == 5); shot("s_runes.ppm"); t = at(0, foe, 24, 23); hp = g->unit[t].hp; order_unit(t, COMMAND_MOVE, 24, 17, -1); tick(300); printf("runes: unit %s hp %d\n", g->unit[t].used && !g->unit[t].dying ? "alive" : "dead", g->unit[t].hp); CHECK(!g->unit[t].used || g->unit[t].dying || g->unit[t].hp < hp);
	NEW(11); t = at(0, foe, 22, 20); w = at(0, foe, 23, 20); g->unit[u].hp = 20; g->unit[w].hp = 30; CHECK(casts(u, SPELL_DEATH_COIL, 22, 20, -1, 255)); shot("s_coil.ppm"); CHECK(g->unit[u].hp >= 60); tick(60); printf("coil %d %d\n", g->unit[t].hp, g->unit[w].hp); CHECK(g->unit[t].hp <= 10);
	NEW(11); t = at(0, foe, 21, 20); w = at(1, foe, 22, 22); kill(t, -1); kill(w, -1); tick(150); CHECK(g->unit[t].dying == 2 && g->unit[w].dying == 2); shot("s_corpse.ppm"); CHECK(casts(u, SPELL_RAISE_DEAD, 22, 21, -1, 120)); n = 0; for (int k = 0; k < g->units; k++) n += g->unit[k].used && g->unit[k].type == UNIT_SKELETON && g->unit[k].owner == me; printf("skeletons %d\n", n); CHECK(n == 2); shot("s_skel.ppm");
	NEW(11); t = at(0, foe, 21, 20); kill(t, -1); n = 0; while (g->unit[t].used && n++ < 5000) tick(1); printf("corpse %d ticks\n", n); CHECK(n > 500 && n < 1500);
	NEW(11); t = at(74, foe, 24, 18); hp = g->unit[t].hp; CHECK(casts(u, SPELL_WHIRLWIND, 25, 19, -1, 255)); tick(200); shot("s_whirl.ppm"); tick(2400); printf("whirl %d of %d\n", g->unit[t].hp, hp); CHECK(g->unit[t].hp < hp); for (int k = 0; k < EFFECTS_MAX; k++) CHECK(!g->effect[k].used);
	NEW(11); t = at(1, me, 20, 20); CHECK(casts(u, SPELL_HASTE, 20, 20, t, 255)); CHECK(g->unit[t].haste > 900);
	for (int h = -1; h < 2; h++) { NEW(11); t = at(1, me, 12, 26); g->unit[t].haste = (int16_t)(h * 1000); order_unit(t, COMMAND_MOVE, 27, 26, -1); n = 0; while (g->unit[t].x < 24 && n++ < 3000) tick(1); printf("haste %d: %d ticks\n", h, n); }
	NEW(11); t = at(1, me, 20, 20); CHECK(casts(u, SPELL_UNHOLY_ARMOR, 20, 20, t, 255)); CHECK(g->unit[t].hp == 30 && g->unit[t].armored > 450); hurt(&g->unit[u], -1, t, 500); CHECK(g->unit[t].hp == 30);
	// without mana or knowledge nothing happens
	NEW(10); CHECK(!order_cast(u, SPELL_FIREBALL, 24, 20, -1)); g->spells[me] = SPELLS_KNOWN; g->unit[u].mana = 255; CHECK(!order_cast(u, SPELL_BLIZZARD, 24, 20, -1)); g->spells[me] = ~0u;
	// the player: button, then a click on the map
	g->select[0] = u; g->selected = 1; draw_screen(); run_command(slot(COMMAND_CAST, SPELL_FIREBALL)); CHECK(g->targeting == COMMAND_CAST); give_order(COMMAND_CAST, 24 * TILE, 20 * TILE, -1); tick(1); CHECK(g->unit[u].order == ORDER_CAST);
	// computers cast their spells
	for (int k = 10; k < 14; k++) { clean(); g->computer[foe].active = true; u = at(k, foe, 18, 20); g->unit[u].mana = 255; t = at(1, me, 24, 20); at(6, me, 25, 20); w = at(1, foe, 20, 22); g->unit[w].order = ORDER_ATTACK; g->unit[w].target = t; g->unit[w].hp = 20; at(2, me, 26, 21); const bool did = conjure(u); printf("computer type %d casts %d (%d)\n", k, did, g->unit[u].spell); CHECK(did); }
	printf("%d failed\n", failed); return failed;
}
