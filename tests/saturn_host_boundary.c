#include "runtime.h"
#include "runtime_diagnostics.h"
#include "loading.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
static void check(int ok){++checks;if(!ok){fprintf(stderr,"Saturn host check %u failed\n",checks);exit(1);}}
int main(int argc,char **argv){
 if(argc!=3)return 2;
 char error[256];
 check(!alpha_saturn_create(NULL,argv[2],error,sizeof(error)));check(*error!=0);
 check(!alpha_saturn_create("missing-saturn-test.chd",argv[2],error,sizeof(error)));check(*error!=0);
 check(!alpha_saturn_create(argv[1],"missing-saturn-firmware.bin",error,sizeof(error)));check(*error!=0);
 alpha_saturn_destroy(NULL);
 alpha_saturn_runtime *a=alpha_saturn_create(argv[1],argv[2],error,sizeof(error));
 if(!a){fprintf(stderr,"%s\n",error);return 1;}check(*error==0);
 alpha_saturn_loading_status loading;alpha_saturn_loading_status_get(alpha_saturn_diagnostic_machine(a),&loading);
 check(loading.enabled && loading.screen_enabled && !loading.screen_active && !loading.fault);
 alpha_saturn_runtime *b=alpha_saturn_create(argv[1],argv[2],error,sizeof(error));check(b!=NULL);
 alpha_saturn_status sa,sb;alpha_saturn_get_status(a,&sa);check(sa.fields==0 && sa.compiled_main==0 && !sa.halted);
 check(alpha_saturn_pad(a,0,ALPHA_SATURN_X|ALPHA_SATURN_START));check(!alpha_saturn_pad(a,0,0x0700));check(alpha_saturn_pad(a,0,0));
 check(alpha_saturn_pad(a,1,ALPHA_SATURN_C|ALPHA_SATURN_START));check(alpha_saturn_pad(a,1,0));check(!alpha_saturn_pad(a,2,0));
 size_t size=alpha_saturn_backup_size();check(size==65536);
 unsigned char *initial=malloc(size),*modified=malloc(size),*actual=malloc(size);check(initial&&modified&&actual);
 check(alpha_saturn_backup_read(a,initial,size));memcpy(modified,initial,size);modified[111]^=0x7f;
 check(!alpha_saturn_backup_write(a,modified,size-1));check(alpha_saturn_backup_read(a,actual,size));check(!memcmp(actual,initial,size));
 check(alpha_saturn_backup_write(a,modified,size));check(alpha_saturn_backup_read(a,actual,size));check(!memcmp(actual,modified,size));
 check(alpha_saturn_backup_write(a,initial,size));
 check(alpha_saturn_step(a));alpha_saturn_get_status(a,&sa);check(sa.fields==1 && sa.machine_cycles>0 && sa.compiled_main>0 && !sa.halted);
 check(alpha_saturn_step(b));alpha_saturn_get_status(b,&sb);check(sb.fields==1 && sb.compiled_main==sa.compiled_main);
 check(alpha_saturn_step(a));alpha_saturn_get_status(a,&sa);alpha_saturn_get_status(b,&sb);check(sa.fields==2 && sb.fields==1 && sb.compiled_main<sa.compiled_main);
 int16_t audio[2050];audio[0]=1234;audio[2049]=4321;
 size_t drained=alpha_saturn_audio(a,audio+1,1024);check(drained>0 && drained<=1024);check(audio[0]==1234 && audio[2049]==4321);
 uint32_t *pixels=malloc(704u*512u*sizeof(*pixels));check(pixels!=NULL);int width=-1,height=-1;
 check(!alpha_saturn_source_frame(a,pixels,1,&width,&height));check(alpha_saturn_source_frame(a,pixels,704u*512u,&width,&height));check(width>0 && width<=704 && height>0 && height<=512);
 int canvas_w=-1,canvas_h=-1;alpha_saturn_status before=sa,after;
 check(!alpha_saturn_frame(a,pixels,704u*512u,&canvas_w,&canvas_h));check(!alpha_saturn_screen(a,352));
 check(alpha_saturn_screen(a,384));check(alpha_saturn_screen(b,512));
 alpha_saturn_viewport_status policy;
 alpha_saturn_diagnostic_viewport(a,&policy);check(policy.width==384 && policy.features==7 && !policy.fault);
 alpha_saturn_diagnostic_viewport(b,&policy);check(policy.width==512 && policy.features==7 && !policy.fault);
 pixels[0]=0x12345678u;check(!alpha_saturn_frame(a,pixels,1,&canvas_w,&canvas_h));check(pixels[0]==0x12345678u);
 check(alpha_saturn_frame(a,pixels,704u*512u,&canvas_w,&canvas_h));check(canvas_w==384 && canvas_h==224);check(!*alpha_saturn_error(a));
 check(alpha_saturn_frame(b,pixels,704u*512u,&canvas_w,&canvas_h));check(canvas_w==512 && canvas_h==224);
 check(alpha_saturn_screen(a,512));check(alpha_saturn_frame(a,pixels,704u*512u,&canvas_w,&canvas_h));check(canvas_w==512 && canvas_h==224);
 alpha_saturn_diagnostic_viewport(a,&policy);check(policy.width==512 && policy.features==7 && !policy.fault);
 alpha_saturn_get_status(a,&after);check(!memcmp(&before,&after,sizeof(before)));
 check(alpha_saturn_source_frame(a,pixels,704u*512u,&width,&height));check(width==320 && height==224);
 free(initial);free(modified);free(actual);free(pixels);alpha_saturn_destroy(a);alpha_saturn_destroy(b);
 printf("{\"passed\":true,\"checks\":%u,\"sampled_frames\":2,\"stereo_frames_drained\":%zu,\"source_width\":%d,\"source_height\":%d}\n",checks,drained,width,height);return 0;
}
