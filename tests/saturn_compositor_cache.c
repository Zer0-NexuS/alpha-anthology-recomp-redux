#include <stdio.h>
int alpha_canvas_cache_diagnostics(unsigned long long *,unsigned long long *);
int main(void){unsigned long long checks,hits;int ok=alpha_canvas_cache_diagnostics(&checks,&hits);printf("{\"passed\":%s,\"point_comparisons\":%llu,\"source_pattern_hits\":%llu,\"palette_modes\":4,\"configurations_per_mode\":80}\n",ok?"true":"false",checks,hits);return ok?0:1;}
