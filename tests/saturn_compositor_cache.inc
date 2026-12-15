/* Appended only to the developer checker, never the shipping compositor.
 * Reference pixel function above is the unchanged pinned source body. */
static unsigned alpha_cache_random(unsigned *state){*state=*state*1664525u+1013904223u;return *state;}
int alpha_canvas_cache_diagnostics(unsigned long long *checks,unsigned long long *hits){
 saturn *s=calloc(1,sizeof(*s));if(!s)return 0;unsigned seed=0x3a55u;*checks=0;
 for(unsigned i=0;i<VDP2_VRAM_SZ;++i)s->vdp2_vram[i]=alpha_cache_random(&seed)>>24;
 for(unsigned i=0;i<CRAM_SIZE;++i)s->cram[i]=alpha_cache_random(&seed)>>24;
 int ok=1;int32_t lx[512],ly[512],lz[512];
 for(unsigned y=0;y<512;++y){lx[y]=(int32_t)(alpha_cache_random(&seed)&0x7ffffu);ly[y]=(int32_t)(alpha_cache_random(&seed)&0x7ffffu);lz[y]=(int32_t)(alpha_cache_random(&seed)&0x7ffu);}
 for(unsigned mode=0;ok&&mode<4;++mode){
  s->vdp2_reg[0x0e/2]=mode<<12;
  alpha_palette_scope palette_scope __attribute__((cleanup(alpha_palette_end)))={alpha_canvas_palette_machine};
  alpha_palette_begin(s);
  for(unsigned index=0;index<8192;++index){
   ++*checks;if(cram_colour(s,index)!=alpha_cram_colour_source(s,index)||cram_msb(s,index)!=alpha_cram_msb_source(s,index)){ok=0;break;}
  }
  for(unsigned variant=0;ok&&variant<80;++variant){
   cell_cfg a;memset(&a,0,sizeof(a));a.enabled=1;a.colours=variant%5;a.cellsz=(variant&1)?2:1;a.grid=(variant&4)?4:2;a.plsz=(variant>>3)&3;
   a.pnc=(variant&1?0x8000:0)|(variant&2?0x4000:0)|(alpha_cache_random(&seed)&1023u);a.caos=(variant>>1)&7;
   for(unsigned n=0;n<16;++n)a.page[n]=((n*0x1400u+variant*0x800u)&(VDP2_VRAM_SZ-1u));
   a.scroll_fx=(int)(alpha_cache_random(&seed)&0x7ffffu)-0x40000;a.scroll_fy=(int)(alpha_cache_random(&seed)&0x7ffffu)-0x40000;
   a.zoom_h=(variant%3==0)?256:(int)(alpha_cache_random(&seed)&0x7ffu);a.zoom_v=(variant%4==0)?256:(int)(alpha_cache_random(&seed)&0x7ffu);
   a.bitmap=(variant&8)!=0;a.bmw=variant&16?1024:512;a.bmh=variant&32?512:256;a.bmpal=(variant>>2)&7;a.bmbase=variant*0x1000u;
   a.transparent=variant&1;a.screen_over=(variant>>1)&3;a.over_pattern=alpha_cache_random(&seed)&65535u;
   a.lsc_on=(variant&16)!=0;a.ls_x=lx;a.ls_y=ly;a.ls_z=lz;
   a.vcell_on=(variant&32)!=0;a.vcell_base=0x12000;a.vcell_inc=8;a.vcell_offset=4;a.vcell_delay=variant&1;a.vcell_repeat=(variant>>1)&1;
   cell_prep(&a);cell_cfg b=a;
   for(int y=-24;ok&&y<240;y+=17)for(int x=-300;ok&&x<1300;++x){
    int oa=0,ob=0;uint32_t ca=alpha_reference_cell_pixel(s,&a,x,y,&oa),cb=cell_pixel(s,&b,x,y,&ob);++*checks;
    if(ca!=cb||oa!=ob||a.sp_bit!=b.sp_bit||a.sp_code!=b.sp_code||a.color_msb!=b.color_msb||a.pn_raw1!=b.pn_raw1||a.pn_raw2!=b.pn_raw2){fprintf(stderr,"Cache mismatch mode=%u variant=%u x=%d y=%d colours=%08x/%08x opaque=%d/%d\n",mode,variant,x,y,ca,cb,oa,ob);ok=0;}
   }
  }
 }
 *hits=alpha_pattern_cache_hits;free(s);return ok&&*hits>100000;
}
