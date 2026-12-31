// Helpers for the tests: engine.c is war2.c without the callbacks of SDL, made by run.sh. Every test sees all of its functions.
#include <SDL3/SDL.h>
#define main unused_main
#include "engine.c"
#undef main
static int failed;
#define CHECK(c) do { if (!(c)) { failed++; printf("FAILED line %d: %s\n", __LINE__, #c); } } while (0)
static void shot(const char *name) { draw_screen(); FILE *f = fopen(name, "wb"); fprintf(f, "P6 640 480 255\n"); for (int i = 0; i < 640*480; i++) { uint32_t q = state.video.palette[state.video.screen[i]]; fputc((int)(q>>24),f); fputc((int)(q>>16&255),f); fputc((int)(q>>8&255),f);} fclose(f); }
static void mouse(int x, int y) { state.input.x = x; state.input.y = y; state.input.fx = (float)x; state.input.fy = (float)y; draw_screen(); }
static void click(int x, int y) { mouse(x, y); handle_button(true, true); draw_screen(); handle_button(true, false); draw_screen(); }
static void ppl(void) { auto g = &state.game; for (int k = 0; k < 8; k++) { int w=0,s=0,b=0,n=0,a=0; for (int i = 0; i < g->units; i++) { const unit_t *u=&g->unit[i]; if(!u->used||u->dying||u->owner!=k) continue; if(is_worker(u->type))w++; else if(is_building(u->type))b++; else if(is_naval(u->type))n++; else if(is_flyer(u->type))a++; else s++; } if(w+s+b+n+a) printf("  p%d side %d workers %d land %d sea %d air %d houses %d gold %d wood %d oil %d builds %d up %llx\n",k,side_of(k),w,s,n,a,b,g->gold[k],g->lumber[k],g->oil[k],g->computer[k].var[AI_BUILDS],(unsigned long long)g->researched[k]); } }
