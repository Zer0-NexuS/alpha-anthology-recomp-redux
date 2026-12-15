/* Exercise the production field wrapper with a deterministic guest audio source. */
#define ALPHA_SATURN_REFERENCE_CPU
#include "../src/saturn/runtime.c"
#include <assert.h>

enum { samples_per_field = 24 };
static unsigned queued, emitted, hidden;

uint64_t saturn_run_field(saturn *machine){
 ++machine->frames;
 queued+=samples_per_field;
 return 1;
}
void alpha_saturn_loading_status_get(const saturn *machine,alpha_saturn_loading_status *status){
 memset(status,0,sizeof(*status));
 status->screen_active=machine->frames==2||machine->frames==3;
}
void alpha_saturn_loading_frame_begin(saturn *machine){(void)machine;}
void alpha_saturn_loading_hidden_field(saturn *machine){(void)machine;++hidden;}
void alpha_saturn_canvas_bind(alpha_saturn_canvas *canvas){(void)canvas;}
void alpha_saturn_canvas_unbind(alpha_saturn_canvas *canvas){(void)canvas;}
void alpha_saturn_viewport_prepare_field(saturn *machine){(void)machine;}
void alpha_saturn_viewport_status_get(const saturn *machine,alpha_saturn_viewport_status *status){
 (void)machine;memset(status,0,sizeof(*status));
}

uint32_t sound_drain(saturn *machine,int16_t *stereo,uint32_t frames){
 (void)machine;
 unsigned count=queued<frames?queued:frames;
 for(unsigned i=0;i<count;++i){
  int16_t sample=(int16_t)++emitted;
  stereo[2*i]=sample;stereo[2*i+1]=(int16_t)-sample;
 }
 queued-=count;
 return count;
}

int main(void){
 static saturn machine;
 alpha_saturn_runtime runtime={.machine=&machine};
 unsigned received=0;
 int16_t output[16];
 for(unsigned field=1;field<=6;++field){
  int present=-1;
  assert(alpha_saturn_step_paced(&runtime,&present));
  assert(machine.frames==field);
  assert(present==(field!=2&&field!=3));
  size_t count;
  while((count=alpha_saturn_audio(&runtime,output,8)))for(size_t i=0;i<count;++i){
   int expected=(int)++received;
   assert(output[2*i]==expected&&output[2*i+1]==-expected);
  }
 }
 assert(hidden==2&&received==6*samples_per_field&&queued==0);
 machine.frames=1;hidden=0;
 assert(alpha_saturn_step(&runtime));
 assert(machine.frames==4&&hidden==2&&queued==samples_per_field);
 puts("Saturn paced audio retains every stereo frame across hidden video fields");
 return 0;
}
