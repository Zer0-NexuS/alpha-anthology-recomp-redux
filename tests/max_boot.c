/* Strict original MAX boot probe. No guest instruction interpretation. */
#include <psprecomp/cpu.h>
#include <psprecomp/mem.h>
#include <psprecomp/hle.h>
#include <psprecomp/dispatch.h>
#include <psprecomp/recomp_rt.h>
#include <psprecomp/render.h>
#include <psprecomp/host_policy.h>
#include "../src/max_timing.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../src/max_psp_firmware.h"
#include "../src/max_video_output.h"
#ifdef ALPHA_MAX_NATIVE_LAYOUT
#include "../src/max/native_stage_view.h"
#endif

void psp_recomp_register(void);
void __real_psp_hle_call(uint32_t);
void __real_psp_trace_enter(uint32_t);
int alpha_max_video_patch_labels(void);
void alpha_max_sas_register(void);
uint64_t alpha_max_sas_frames(void);
uint64_t alpha_max_sas_nonzero(void);
#ifdef ALPHA_MAX_AUDIO_REFERENCE
int alpha_max_audio_reference_install(void);
void alpha_max_audio_reference_before(uint32_t,const uint32_t*);
void alpha_max_audio_reference_after(uint32_t,const uint32_t*,uint32_t);
void alpha_max_audio_reference_finish(void);
#endif
static uint64_t entries, max_entries=1000000, hle_calls;
#ifndef _WIN32
static int realtime_clock;
static int check_startup;
static unsigned startup_autoload_seen;
static uint64_t clock_started,presentation_started,presentation_frame;
static uint64_t monotonic_us(void *unused) {
    (void)unused;struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);
    return (uint64_t)ts.tv_sec*1000000u+(uint64_t)ts.tv_nsec/1000u;
}
static void wait_for_presentation(void *p) {
    uint64_t due=*(uint64_t*)p,now=monotonic_us(NULL);
    while(now<due){uint64_t left=due-now;struct timespec delay={(time_t)(left/1000000u),(long)(left%1000000u)*1000};nanosleep(&delay,NULL);now=monotonic_us(NULL);}
}
static void pace_reference_host(void) {
    uint64_t frame=psp_display_vblanks(),now=monotonic_us(NULL);
    if(!presentation_started){presentation_started=now;presentation_frame=frame;}
    uint64_t due=presentation_started+(uint64_t)((unsigned __int128)(frame-presentation_frame)*1000000u*ALPHA_MAX_RATE_DENOMINATOR/ALPHA_MAX_RATE_NUMERATOR);
    const char *stall=getenv("MAX_PRESENT_STALL");if(stall){
        unsigned at=0,ms=0;if(sscanf(stall,"%u,%u",&at,&ms)==2&&frame==at&&ms<=1000){due=now+(uint64_t)ms*1000;fprintf(stderr,"MAX_PRESENT_STALL frame=%u milliseconds=%u hold_cpu=%d\n",at,ms,getenv("MAX_TEST_RETAIN_CPU")!=NULL);}
    }
    if(getenv("MAX_TEST_RETAIN_CPU"))wait_for_presentation(&due);
    else psp_threadman_host_wait(wait_for_presentation,&due);
}
#endif
static const char *capture;
static uint64_t capture_frame;
static uint64_t capture_every,capture_from,last_periodic_capture=~(uint64_t)0;
#ifdef ALPHA_MAX_NATIVE_LAYOUT
static int capture_camera_midpoint;
static int midpoint_distance = 3;
#endif
static const char *live_input_path;
int alpha_max_wide_reference_install(void);
int alpha_max_wide_reference_capture(const char *);
#ifdef ALPHA_MAX_NATIVE_LAYOUT
void alpha_max_native_layout_mode(int value);
int alpha_max_native_layout_wide(void);
#endif
typedef struct {uint64_t frame;uint32_t buttons;} input_event;
static input_event inputs[1024];static unsigned input_count,input_cursor;
#ifdef ALPHA_MAX_NATIVE_LAYOUT
static input_event layouts[128];static unsigned layout_count,layout_cursor;
#endif
static int capture_video(const char *path) {
    if(getenv("MAX_NATIVE_WIDE_REFERENCE"))return alpha_max_wide_reference_capture(path);
    return getenv("MAX_CAPTURE_PSP_DISPLAY") ? psp_display_capture(path) : alpha_max_video_capture(path);
}

static void finish(int status, const char *reason) {
#ifdef ALPHA_MAX_AUDIO_REFERENCE
    alpha_max_audio_reference_finish();
#endif
    fprintf(stderr,"MAX_BOOT status=%d reason=%s entries=%"PRIu64" hle=%"PRIu64
        " dispatch=%"PRIu64" missing=%"PRIu64" bad_memory=%"PRIu64
        " vblank=%"PRIu64" framebuffer=%08X io_bytes=%"PRIu64
        " threads=%"PRIu64"/%"PRIu64"\n",status,reason,entries,hle_calls,
        psp_dispatch_calls(),psp_dispatch_misses(),psp_mem_bad_access,
        psp_display_vblanks(),psp_display_framebuffer(),psp_io_bytes_read(),
        psp_threadman_started(),psp_threadman_created());
    for(int i=0;i<32;i+=4) fprintf(stderr,
        "%4s=%08X %4s=%08X %4s=%08X %4s=%08X\n",
        psp_reg_names[i],psp_cpu.r[i],psp_reg_names[i+1],psp_cpu.r[i+1],
        psp_reg_names[i+2],psp_cpu.r[i+2],psp_reg_names[i+3],psp_cpu.r[i+3]);
    fprintf(stderr,"MAX audio sas_frames=%"PRIu64" nonzero=%"PRIu64" blocks=%"PRIu64" virtual_us=%"PRIu64"\n",alpha_max_sas_frames(),alpha_max_sas_nonzero(),psp_audio_blocks(),psp_threadman_vtime_us());
#ifndef _WIN32
    if(realtime_clock)fprintf(stderr,"MAX_CLOCK_CHECK wall_us=%"PRIu64" game_us=%"PRIu64" shared_monotonic=true gpu_executed=false\n",monotonic_us(NULL)-clock_started,psp_threadman_vtime_us());
#endif
    uint64_t atrac_calls,atrac_samples,atrac_nonzero;alpha_max_atrac_stats(&atrac_calls,&atrac_samples,&atrac_nonzero);
    fprintf(stderr,"MAX ATRAC calls=%"PRIu64" samples=%"PRIu64" nonzero=%"PRIu64"\n",atrac_calls,atrac_samples,atrac_nonzero);
    psp_hle_dump_counts(stderr,128);
    psp_hle_dump_recent(stderr);
    psp_threadman_dump(stderr);
    psp_ge_dump_stats(stderr);
    psp_trace_dump();
    if(capture && psp_display_framebuffer()&&!getenv("MAX_GPU_BRIDGE_PROBE"))
        fprintf(stderr,"capture=%s result=%d source=%s internal_bilinear=off\n",capture,capture_video(capture),
            getenv("MAX_CAPTURE_PSP_DISPLAY")?"PSP-480x272-diagnostic":"native-384x224");
    const char *ram_path=getenv("MAX_DUMP_RAM"),*vram_path=getenv("MAX_DUMP_VRAM");
    if(ram_path){FILE *file=fopen(ram_path,"wb");if(file){fwrite(psp_mem.ram,1,PSP_RAM_SIZE,file);fclose(file);}}
    if(vram_path){FILE *file=fopen(vram_path,"wb");if(file){fwrite(psp_mem.vram,1,PSP_VRAM_SIZE,file);fclose(file);}}
    fflush(NULL);
    /* A probe ends the whole process, including any guest worker threads. */
    _Exit(status);
}
void __wrap_psp_trace_enter(uint32_t addr) {
    __real_psp_trace_enter(addr);
#ifdef ALPHA_MAX_NATIVE_LAYOUT
    /* QA-only camera coverage: use the original fighter-span routine and
     * original camera clamp. Never linked into the Windows desktop player. */
    if(addr==0x0881E760u && getenv("MAX_QA_STAGE_SWEEP") &&
       psp_read8(0x08E75912u)==2 && psp_read16(0x08E75914u)==3){
        uint64_t field=psp_display_vblanks();
        if(field>=4300 && field<5400){
            int left=(int16_t)psp_read16(0x092E88A0u+68),right=(int16_t)psp_read16(0x092E88A0u+70);
            int desired=field<4600?left+(right-left)/2:field<4950?left:right;int anchor=desired+72;
            for(unsigned side=0;side<2;++side){uint32_t fighter=psp_cpu.r[PSP_REG_A0+side];
                if(fighter>=0x08804000u&&fighter<0x09fff000u){psp_write32(fighter+16,(uint32_t)(anchor+(int)side*240)*65536u);
                    if(field%50==0)fprintf(stderr,"MAX_QA_CAMERA_SPAN field=%llu side=%u fighter=%08X x=%d\n",(unsigned long long)field,side,fighter,anchor+(int)side*240);}

            }
        }
    }
#endif
    if(check_startup){
        if(addr==0x0888BFBCu && psp_read16(0x08E75912u)==4)
            startup_autoload_seen=1;
        int was_hidden=alpha_max_video_startup_hidden();
        alpha_max_video_startup_step(addr);
        if(was_hidden && !alpha_max_video_startup_hidden()){
            fprintf(stderr,"MAX_STARTUP frame=%llu autoload_done=%u result=%d first_visible_pc=%08X\n",
                (unsigned long long)psp_display_vblanks(),startup_autoload_seen,
                (int)(int8_t)psp_read8(0x09525880u),addr);
        }
    }
    if(++entries>=max_entries) finish(75,"native_function_budget");
}
void __wrap_psp_unimplemented(uint32_t addr,const char *what) {
    fprintf(stderr,"unsupported instruction at %08X: %s\n",addr,what);
    finish(70,"unsupported_instruction");
}
void __wrap_psp_syscall(uint32_t id) {
    fprintf(stderr,"unresolved syscall %08X\n",id);
    finish(71,"unresolved_syscall");
}
void __wrap_psp_hle_call(uint32_t nid) {
#ifdef ALPHA_MAX_AUDIO_REFERENCE
    uint32_t audio_args[5];for(unsigned i=0;i<5;++i)audio_args[i]=psp_arg(i);
    alpha_max_audio_reference_before(nid,audio_args);
#endif
    uint32_t device_command=0,device_out=0;
    if(nid==0x54F5FB11u&&getenv("MAX_TRACE_SAVE_STATE")){device_command=psp_arg(1);device_out=psp_arg(4);}
    if(nid==0x1F803938u && (input_count||live_input_path)){
        uint64_t frame=psp_display_vblanks();while(input_cursor+1<input_count&&inputs[input_cursor+1].frame<=frame)++input_cursor;
        uint32_t buttons=input_count&&inputs[input_cursor].frame<=frame?inputs[input_cursor].buttons:0;
        if(live_input_path){
            FILE *file=fopen(live_input_path,"r");
            if(file){uint64_t start,end;uint32_t live_buttons;unsigned rows=0;
                /* Bounded future intervals allow replayable presses without
                 * depending on host command latency. Development probe only. */
                while(rows++<128 && fscanf(file,"%"SCNu64" %"SCNu64" %"SCNx32,&start,&end,&live_buttons)==3)
                    if(frame>=start&&frame<end)buttons|=live_buttons;
                fclose(file);
            }
        }
        static uint32_t previous_buttons;
        if(getenv("MAX_TRACE_INPUTS") && buttons!=previous_buttons)
            fprintf(stderr,"MAX input frame=%"PRIu64" buttons=%04X\n",frame,buttons);
        previous_buttons=buttons;
        psp_ctrl_set(buttons,128,128);
    }
    if(getenv("MAX_TRACE_GE_CALLBACKS") && (nid==0xA4FC06A4u||nid==0xAB49E76Au)){
        static unsigned queue_traces;
        if(nid==0xA4FC06A4u){uint32_t address=psp_arg(0);fprintf(stderr,"GE callback record %08X signal=%08X/%08X finish=%08X/%08X\n",address,psp_read32(address),psp_read32(address+4),psp_read32(address+8),psp_read32(address+12));}
        else if(queue_traces++<8)fprintf(stderr,"GE queue list=%08X stall=%08X cbid=%08X arg=%08X\n",psp_arg(0),psp_arg(1),psp_arg(2),psp_arg(3));
    }
    const char *name=psp_hle_name(nid);
    if(!name) {
        int count;const psp_hle_entry *list=psp_hle_entries(&count);
        for(int i=0;i<count;++i) if(list[i].nid==nid) {name="registered unnamed firmware";break;}
    }
    if(!name) {
        fprintf(stderr,"missing firmware NID %08X from %08X a0=%08X a1=%08X a2=%08X a3=%08X\n",
            nid,psp_trace_last(),psp_arg(0),psp_arg(1),psp_arg(2),psp_arg(3));
        finish(72,"missing_firmware");
    }
    ++hle_calls;
    if(getenv("MAX_TRACE_MEMORY_SERVICES") && (nid==0x617F3FE6u || nid==0xD97F94D8u || nid==0x383F7BCCu))
        fprintf(stderr,"MAX_MEMORY_SERVICE frame=%"PRIu64" name=%s a0=%08X a1=%08X a2=%08X\n",
                psp_display_vblanks(),name,psp_arg(0),psp_arg(1),psp_arg(2));
    if(hle_calls<=80) fprintf(stderr,"hle %08X %-40s a0=%08X a1=%08X a2=%08X a3=%08X t0=%08X\n",
        nid,name,psp_arg(0),psp_arg(1),psp_arg(2),psp_arg(3),psp_arg(4));
    uint64_t before=psp_hle_unimplemented_calls();
    __real_psp_hle_call(nid);
#ifdef ALPHA_MAX_AUDIO_REFERENCE
    alpha_max_audio_reference_after(nid,audio_args,psp_cpu.r[PSP_REG_V0]);
#endif
    if(device_command)fprintf(stderr,"MAX_SAVE_DEVICE command=%08X out=%08X value=%08X result=%08X\n",device_command,device_out,device_out?psp_read32(device_out):0,psp_cpu.r[PSP_REG_V0]);
    if(psp_hle_unimplemented_calls()!=before) finish(72,"unimplemented_firmware");
#ifndef _WIN32
    if(realtime_clock && nid==0x289D82FEu)pace_reference_host();
#endif
    if(nid==0x289D82FEu && capture_every){
        uint64_t frame=psp_display_vblanks();
        int due = frame % capture_every == 0;
#ifdef ALPHA_MAX_NATIVE_LAYOUT
        if(capture_camera_midpoint && frame>=capture_from && frame!=last_periodic_capture &&
           psp_read8(0x08E75910u+2)==2 && psp_read16(0x08E75910u+4)==3){
            const uint32_t camera=0x092E88A0u;
            const int stage=psp_read16(0x092E1228u);
            int first,last;
            alpha_max_stage_camera_bounds(stage,(int16_t)psp_read16(camera+68),
                                          (int16_t)psp_read16(camera+70),&first,&last);
            const int x=(int16_t)psp_read16(camera+34);
            const int distance=abs(x-(first+(last-first)/2));
            if(distance<midpoint_distance){
                midpoint_distance=distance;
                due=1;
            }
        }
#endif
        if(frame>=capture_from && due && frame!=last_periodic_capture){
            if(getenv("MAX_TRACE_SELECTION"))fprintf(stderr,"MAX_SELECTION frame=%llu character=%u row=%u column=%u state=%u colour=%u\n",
                (unsigned long long)frame,psp_read8(0x092E3EA0u+338),psp_read16(0x092E3EA0u+22),psp_read16(0x092E3EA0u+18),psp_read8(0x092E3EA0u+4),psp_read8(0x092E3EA0u+376));
            if(getenv("MAX_TRACE_SELECTION"))for(unsigned slot=0;slot<4;++slot){
                const uint32_t f=0x092E3EA0u+slot*0x498u;
                fprintf(stderr,"MAX_SELECTION_SLOT frame=%llu slot=%u character=%u state=%u step=%u ism=%d colour=%u done=%04X\n",
                    (unsigned long long)frame,slot,psp_read8(f+338),psp_read8(f+4),psp_read8(f+5),(int)(int8_t)psp_read8(f+386),psp_read8(f+376),psp_read16(f+424));
            }
            if(getenv("MAX_TRACE_SELECTION"))fprintf(stderr,"MAX_STAGE_ROUTE frame=%llu mode=%u choice=%u stage=%u screen=%u phase=%u\n",
                (unsigned long long)frame,psp_read8(0x08E75910u+114),psp_read8(0x08E75910u+193),psp_read16(0x092E1228u),psp_read8(0x08E75910u+2),psp_read16(0x08E75910u+4));
            if(getenv("MAX_TRACE_SELECTION"))fprintf(stderr,"MAX_CAMERA_ROUTE frame=%llu x=%d left=%d right=%d\n",
                (unsigned long long)frame,(int16_t)psp_read16(0x092E88A0u+34),(int16_t)psp_read16(0x092E88A0u+68),(int16_t)psp_read16(0x092E88A0u+70));
            char path[1024];int n=snprintf(path,sizeof path,"%s.%06"PRIu64".ppm",capture?capture:"build/MAX_Frame",frame);
            if(n>0 && n<(int)sizeof path)fprintf(stderr,"MAX periodic capture frame=%"PRIu64" path=%s result=%d\n",frame,path,capture_video(path));
            last_periodic_capture=frame;
        }
    }
    if(nid==0x289D82FEu && getenv("MAX_TRACE_SAVE_STATE")){
        static uint64_t previous;uint64_t frame=psp_display_vblanks();
        if(frame/100!=previous){previous=frame/100;fprintf(stderr,"MAX_SAVE_STATE frame=%llu event=%u busy=%u result=%u task=%u message=%u callbacks=%llu\n",(unsigned long long)frame,psp_read32(0x08AD7CD4u),psp_read8(0x08AD7CCDu),psp_read8(0x09525880u),psp_read8(0x09523C62u),psp_read8(0x09523C64u),(unsigned long long)psp_threadman_callback_deliveries());}
    }
    if(nid==0x289D82FEu&&getenv("MAX_TRACE_SCENES")){
        const uint32_t g=0x08E75910u;static uint64_t previous=~(uint64_t)0;
        const uint32_t main=psp_read16(g),sub=psp_read8(g+2),part=psp_read16(g+4),noBars=psp_read8(g+189);
        const uint32_t task=psp_read32(0x08AD8FECu);
        const uint64_t key=main|((uint64_t)sub<<16)|((uint64_t)part<<24)|((uint64_t)noBars<<40);
        static uint32_t previous_task;
        if(key!=previous||task!=previous_task){previous=key;previous_task=task;fprintf(stderr,"MAX_SCENE frame=%llu main=%u sub=%u part=%u no_bars=%u task=%08X\n",(unsigned long long)psp_display_vblanks(),main,sub,part,noBars,task);}
    }
#ifdef ALPHA_MAX_NATIVE_LAYOUT
    if(nid==0x289D82FEu && getenv("MAX_TRACE_OPENING")){
        const uint32_t opening=0x08E75910u;
        const uint32_t director=0x08B0274Cu;
        if(psp_read16(opening)==2&&psp_read8(opening+2)==2){
            fprintf(stderr,"MAX_OPENING frame=%llu step=%u part=%u timeline=%u cue=%04X mode=%u countdown=%u fade=%u/%u director=%u,%u,%u,%u wide=%u\n",
                (unsigned long long)psp_display_vblanks(),psp_read8(opening+2),psp_read16(opening+4),
                psp_read16(opening+14),psp_read16(opening+16),psp_read16(opening+10),psp_read16(opening+12),
                psp_read16(opening+18),psp_read16(opening+20),psp_read8(director+8),
                psp_read8(director+9),psp_read16(director+2),psp_read8(director+16),alpha_max_native_layout_wide());
        }
    }
#endif
    /* Stop after the original game submits a completed display buffer. A
     * function-count stop can otherwise capture the middle of a cleared frame. */
    if(nid==0x289D82FEu && capture_frame && psp_display_vblanks()>=capture_frame)
        finish(77,"completed_display_capture");
#ifdef ALPHA_MAX_NATIVE_LAYOUT
    /* Apply after capturing the completed frame: this is the same boundary
     * used by the Windows host, and affects the next frame's construction. */
    if(nid==0x289D82FEu)while(layout_cursor<layout_count&&layouts[layout_cursor].frame<=psp_display_vblanks()){
        alpha_max_native_layout_mode((int)layouts[layout_cursor].buttons);
        fprintf(stderr,"MAX_LAYOUT_CHANGE frame=%llu mode=%u\n",(unsigned long long)psp_display_vblanks(),layouts[layout_cursor].buttons);
        ++layout_cursor;
    }
#endif
}
static void miss(uint32_t addr) {
    fprintf(stderr,"untranslated target %08X\n",addr);
    finish(73,"untranslated_target");
}
static void memory_fault(uint32_t addr,int write,int width) {
    fprintf(stderr,"memory fault %s%d at %08X\n",write?"write":"read",width*8,addr);
    finish(74,"unmapped_memory");
}

int main(int argc,char **argv) {
    if(argc<3) {fprintf(stderr,"usage: max_boot image.bin io_root [function_budget] [capture.ppm] [input_script]\n");return 2;}
    check_startup=getenv("MAX_CHECK_STARTUP")!=NULL;
    if(argc>3) max_entries=strtoull(argv[3],NULL,0);
    if(getenv("MAX_CAPTURE_EVERY"))capture_every=strtoull(getenv("MAX_CAPTURE_EVERY"),NULL,0);
#ifdef ALPHA_MAX_NATIVE_LAYOUT
    capture_camera_midpoint=getenv("MAX_CAPTURE_CAMERA_MIDPOINT")!=NULL;
#endif
    if(getenv("MAX_CAPTURE_FROM"))capture_from=strtoull(getenv("MAX_CAPTURE_FROM"),NULL,0);
    live_input_path=getenv("MAX_LIVE_INPUT");
    if(argc>4) capture=argv[4];
    const char *capture_at=getenv("MAX_CAPTURE_FRAME");
    if(capture_at)capture_frame=strtoull(capture_at,NULL,0);
    if(argc>5){
        FILE *script=fopen(argv[5],"r");if(!script){perror(argv[5]);return 2;}
        while(input_count<1024&&fscanf(script,"%"SCNu64" %"SCNx32,&inputs[input_count].frame,&inputs[input_count].buttons)==2){
            if(input_count&&inputs[input_count].frame<inputs[input_count-1].frame){fclose(script);return 2;}++input_count;
        }
        fclose(script);
    }
    FILE *f=fopen(argv[1],"rb");
    if(!f) {perror(argv[1]);return 2;}
    fseek(f,0,SEEK_END); long size=ftell(f); rewind(f);
    if(size!=2969492) {fprintf(stderr,"wrong MAX image size\n");fclose(f);return 2;}
    unsigned char *image=malloc((size_t)size);
    if(!image || fread(image,1,(size_t)size,f)!=(size_t)size) return 2;
    fclose(f);
    if(psp_mem_init()) return 2;
    psp_cpu_reset();
    psp_mem_set_fault_handler(memory_fault);
    if(psp_mem_write_block(0x08804000,image,(uint32_t)size)) return 2;
    if(alpha_max_video_patch_labels())return 2;
#ifdef ALPHA_MAX_NATIVE_LAYOUT
    const char *mode=getenv("MAX_NATIVE_LAYOUT_MODE");alpha_max_native_layout_mode(mode?atoi(mode):0);
    const char *layout_script=getenv("MAX_LAYOUT_SCRIPT");
    if(layout_script){
        FILE *script=fopen(layout_script,"r");if(!script){perror(layout_script);return 2;}
        while(layout_count<128&&fscanf(script,"%"SCNu64" %"SCNu32,&layouts[layout_count].frame,&layouts[layout_count].buttons)==2){
            if(layouts[layout_count].buttons>1||(layout_count&&layouts[layout_count].frame<layouts[layout_count-1].frame)){fclose(script);return 2;}
            ++layout_count;
        }
        fclose(script);
    }
#endif
    free(image);
    if(psp_threadman_set_frame_rate(ALPHA_MAX_RATE_NUMERATOR,ALPHA_MAX_RATE_DENOMINATOR))return 2;
    if(getenv("MAX_NATIVE_WIDE_REFERENCE")&&alpha_max_wide_reference_install())return 2;
    psp_hle_init();
    psp_render_force_nearest(1); /* User policy: no internal bilinear. */
    psp_io_set_root(argv[2]);
    if(alpha_max_firmware_mount(argv[2])) {fprintf(stderr,"MAX disc files unavailable\n");return 2;}
    alpha_max_firmware_register();
    const char *save_root=getenv("MAX_SAVE_ROOT");if(!save_root)save_root=argv[2];
    if(alpha_max_savedata_mount(save_root)) {fprintf(stderr,"MAX save file directory unavailable\n");return 2;}
    alpha_max_savedata_register();
    alpha_max_atrac_register();
    alpha_max_sas_register();
#ifdef ALPHA_MAX_AUDIO_REFERENCE
    if(alpha_max_audio_reference_install())return 2;
#endif
    if(alpha_max_font_prepare(argv[2])){fprintf(stderr,"MAX original font assets unavailable\n");return 2;}
    uint32_t heap_lo=(0x08804000u+13771796u+255u)&~255u;
    if(psp_sysmem_set_range(heap_lo,0x0A000000u)) return 2;
    uint32_t stack=psp_sysmem_alloc(0x10000,1);
    if(!stack) return 2;
    const char args[]="disc0:/PSP_GAME/SYSDIR/EBOOT.BIN";
    psp_mem_write_block(0x08800200u,args,sizeof args);
    psp_write32(0x08800004u,0x08800100u);
    psp_cpu.r[PSP_REG_K0]=0x08800000u;
    psp_cpu.r[PSP_REG_SP]=stack+0x10000u-16u;
    psp_cpu.r[PSP_REG_A0]=sizeof args;
    psp_cpu.r[PSP_REG_A1]=0x08800200u;
    psp_recomp_register();
    psp_set_miss_handler(miss);
#ifndef _WIN32
    realtime_clock=getenv("MAX_REALTIME_CLOCK")!=NULL;
    if(realtime_clock){clock_started=monotonic_us(NULL);psp_threadman_set_clock(monotonic_us,NULL);}
#endif
    fprintf(stderr,"MAX original module entry=08804000 heap=%08X..0A000000 stack=%08X..%08X registrations=%u\n",
        heap_lo,stack,stack+0x10000u,psp_dispatch_count());
    psp_call_from_host(0x08804000u);
    fprintf(stderr,"MAX module_start returned %08X; scheduling original guest threads\n",psp_cpu.r[PSP_REG_V0]);
    /* With the display caller parked, the boot carrier can yield many times
     * per visible frame. Keep an explicit capture's budget independent of
     * that scheduling improvement. This remains a bounded developer probe. */
    for(unsigned tick=0;tick<(capture_frame?1000000u:100000u);++tick) psp_threadman_frame_wait();
    finish(76,"host_frame_budget");
}
