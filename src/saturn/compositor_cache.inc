/* Frame-local palette decoding for the host canvas. The original machine is
 * immutable throughout composition; no guest memory or timing is changed.
 * Outside that scope, including developer cell probes, use the original
 * decoder. Keep MSB mode wrapping exactly as the retained renderer implements
 * it, independently of its RGB wrapping. */
static uint32_t alpha_canvas_palette[2048];
static uint8_t alpha_canvas_palette_msb[2048];
static saturn *alpha_canvas_palette_machine;
#ifdef ALPHA_SATURN_RENDER_CACHE_DIAGNOSTICS
static uint64_t alpha_pattern_cache_hits;
#endif
typedef struct {saturn *previous;} alpha_palette_scope;
static int alpha_canvas_cache_enabled(void){
 static int enabled=-1;
 if(enabled<0){const char *value=getenv("ALPHA_SATURN_RENDER_CACHE");enabled=!value||strcmp(value,"0");}
 return enabled;
}
static void alpha_palette_end(alpha_palette_scope *scope){alpha_canvas_palette_machine=scope->previous;}
static void alpha_palette_begin(saturn *s){
 if(!alpha_canvas_cache_enabled())return;
 for(unsigned i=0;i<2048;++i){alpha_canvas_palette[i]=alpha_cram_colour_source(s,i);alpha_canvas_palette_msb[i]=(uint8_t)alpha_cram_msb_source(s,i);}
 alpha_canvas_palette_machine=s;
}
static uint32_t cram_colour(saturn *s,uint32_t index){
 return alpha_canvas_palette_machine==s?alpha_canvas_palette[index&2047u]:alpha_cram_colour_source(s,index);
}
static int cram_msb(saturn *s,uint32_t index){
 return alpha_canvas_palette_machine==s?alpha_canvas_palette_msb[index&2047u]:alpha_cram_msb_source(s,index);
}
