/* Developer-only DAC routing check; no original instruction stream is resumed. */
#include "../third_party/SaturnRecomp/runner/src/scsp.c"
int main(void){
 unsigned checks=0;
 for(int sample=-30000;sample<=30000;sample+=3750)for(unsigned level=1;level<=7;++level){
  int32_t l=0,r=0;add_output(&l,&r,sample,level,0);
  if(l!=r)return 1;++checks;
  l=r=0;add_output(&l,&r,sample,level,0x0f);
  if(l!=0||r!=(sample>>(7-level)))return 2;++checks;
  l=r=0;add_output(&l,&r,sample,level,0x1f);
  if(r!=0||l!=(sample>>(7-level)))return 3;++checks;
  for(unsigned pan=0;pan<16;++pan){int32_t a=0,b=0,c=0,d=0;add_output(&a,&b,sample,level,pan);add_output(&c,&d,sample,level,pan|16);if(a!=d||b!=c)return 4;++checks;}
 }
 printf("{\"passed\":true,\"routing_checks\":%u,\"center_balanced\":true,\"hard_left_right_isolated\":true,\"mirrored_pan_equal\":true,\"physical_audio_verified\":false}\n",checks);return 0;
}
