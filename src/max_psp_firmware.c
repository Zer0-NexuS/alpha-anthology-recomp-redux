#include "max_psp_firmware.h"
#include <psprecomp/hle.h>
#include <psprecomp/recomp_rt.h>
#include <stdio.h>
#include <stdatomic.h>
#include <string.h>

/* UMD bits and ABI: pspsdk/src/umd/pspumd.h. This backend mounts verified
 * extracted files, so no physical drive spin-up is required. */
static int medium_present,medium_active;
typedef struct {const char *name;uint32_t size,crc;} firmware_image;
static const firmware_image firmware_images[]={
    {"audiocodec.prx",3312,0x9d1f5cbe},{"libatrac3plus.prx",10128,0xa76411e6},
    {"libfont.prx",23296,0xe0fc860b},{"sc_sascore.prx",6832,0x4c36f65e},
    {"videocodec.prx",3504,0x1ce1f1da},{"mpeg.prx",23088,0x8f5e036c},
    {"mpegbase.prx",5392,0xe86dd258}
};
typedef struct {int used,started;unsigned kind;} native_module;
static native_module modules[16];
static uint32_t memory_callbacks[32];
static unsigned memory_callback_count;
static uint32_t crc32(const unsigned char *data,uint32_t length){
    uint32_t crc=0xffffffffu;
    for(uint32_t i=0;i<length;++i){crc^=data[i];for(unsigned n=0;n<8;++n)crc=(crc>>1)^(0xedb88320u&-(crc&1u));}
    return ~crc;
}
int alpha_max_firmware_mount(const char *root){
    char path[1024];snprintf(path,sizeof path,"%s/disc/PSP_GAME/SYSDIR/BOOT.BIN",root);
    FILE *file=fopen(path,"rb");unsigned char magic[4];
    medium_present=file && fread(magic,1,4,file)==4 && !memcmp(magic,"\177ELF",4);
    if(file)fclose(file);
    medium_active=0;
    memset(modules,0,sizeof modules);
    memory_callback_count=0;
    return medium_present?0:-1;
}
static uint32_t drive_state(void){return medium_present?(0x02u|0x10u|(medium_active?0x20u:0)):1u;}
static void check_medium(void){psp_ret(medium_present?1:0);}
static void activate(void){
    char drive[16];psp_str(psp_arg(1),drive,sizeof drive);
    if(psp_arg(0)<1||psp_arg(0)>2||strcmp(drive,"disc0:")){psp_ret(0x80010016u);return;}
    if(!medium_present){psp_ret(0x80010013u);return;}
    medium_active=1;psp_ret(0);
}
static void get_drive_state(void){psp_ret(drive_state());}
static void display_hcount(void){
    /* PSP scanout: 60000/1001 Hz, 286 horizontal intervals per frame.
     * Use integer phase arithmetic on the scheduler's virtual clock. The
     * scheduler/frame-pacing acceptance remains separate from this ABI. */
    uint64_t phase=((psp_threadman_vtime_us()%1001000u)*60u)%1001000u;
    psp_ret((uint32_t)(phase*286u/1001000u));
}
static void display_vcount(void){
    /* The current bring-up SDK advances one display boundary per wait.
     * Share its frame counter: summed per-thread delay time is not scanout
     * time and would falsely trigger MAX's late-frame rendering rejection.
     * Independent hardware scanout/presentation pacing remains unverified. */
    psp_ret((uint32_t)psp_display_vblanks());
}
static void initial_savedata_status(void){
    /* No savedata operation has begun. InitStart stays unregistered/strict
     * until the file service is implemented, so no operation can falsely
     * complete through this initial-state query. */
    psp_ret(0);
}
static void coherent_cache_range(void){
    uint32_t address=psp_arg(0),length=psp_arg(1);
    if(length&&!psp_mem_ptr(address,length)){psp_ret(SCE_KERNEL_ERROR_ILLEGAL_ADDR);return;}
    /* Cached/uncached guest aliases share coherent native storage. Publish
     * writes before a native GE/file/audio consumer observes the range. */
    atomic_thread_fence(memory_order_seq_cst);psp_ret(0);
}
static void wait_drive_state(void){
    uint32_t wanted=psp_arg(0);
    if(!(wanted&0x3bu)){psp_ret(0x80010016u);return;}
    if(wanted&drive_state()){psp_ret(0);return;}
    /* The probe cannot pretend a missing medium appeared or a blocked wait
     * succeeded. A future live media backend must wake this wait on change. */
    psp_unimplemented(psp_cpu.r[PSP_REG_RA],"UMD wait requires unavailable media transition");
}
/* The main module is AOT C. These bundled firmware PRXs select native service
 * implementations, identified by exact source bytes, rather than execute an
 * OS in the game. Loading records an object; Start/Stop/Unload preserve its
 * lifetime. Individual service calls remain strict and stop if absent. */
static native_module *module_for(uint32_t uid){
    if(uid<0x70000u||uid>=0x70010u||!modules[uid-0x70000u].used)return NULL;
    return &modules[uid-0x70000u];
}
static void load_module_fd(void){
    uint32_t fd=psp_arg(0);const char *path=psp_io_file_name(fd);
    if(!path){psp_ret(0x80010009u);return;}
    const char *name=strrchr(path,'/');name=name?name+1:path;
    unsigned kind;
    for(kind=0;kind<sizeof firmware_images/sizeof *firmware_images;++kind)
        if(!strcmp(name,firmware_images[kind].name))break;
    if(kind==sizeof firmware_images/sizeof *firmware_images){
        fprintf(stderr,"MAX unsupported dynamic module: %s\n",path);
        psp_unimplemented(psp_cpu.r[PSP_REG_RA],"dynamic module has no native binding");return;
    }
    unsigned char data[24000];uint32_t size;
    if(psp_io_file_copy(fd,data,sizeof data,&size)||size!=firmware_images[kind].size||crc32(data,size)!=firmware_images[kind].crc){
        psp_ret(0x80020148u);return;
    }
    for(unsigned i=0;i<16;++i)if(!modules[i].used){
        modules[i]=(native_module){1,0,kind};
        fprintf(stderr,"MAX native module object %08X: %s (%u verified bytes)\n",0x70000u+i,name,size);
        psp_ret(0x70000u+i);return;
    }
    psp_ret(SCE_KERNEL_ERROR_NO_MEMORY);
}
static void start_module(void){
    native_module *m=module_for(psp_arg(0));
    if(!m){psp_ret(0x8002012eu);return;}
    if(m->started){psp_ret(0x80020133u);return;}
    uint32_t uid=psp_arg(0);m->started=1;if(psp_arg(3))psp_write32(psp_arg(3),0);psp_ret(uid);
}
static void stop_module(void){
    native_module *m=module_for(psp_arg(0));
    if(!m){psp_ret(0x8002012eu);return;}
    m->started=0;if(psp_arg(3))psp_write32(psp_arg(3),0);psp_ret(0);
}
static void unload_module(void){
    native_module *m=module_for(psp_arg(0));
    if(!m){psp_ret(0x8002012eu);return;}
    if(m->started){psp_ret(0x80020138u);return;}
    uint32_t uid=psp_arg(0);memset(m,0,sizeof *m);psp_ret(uid);
}
static void memory_device_control(void){
    char device[32];psp_str(psp_arg(0),device,sizeof device);
    uint32_t command=psp_arg(1),input=psp_arg(2),input_size=psp_arg(3),output=psp_arg(4),output_size=psp_arg(5);
    if(strcmp(device,"mscmhc0:")&&strcmp(device,"fatms0:")&&strcmp(device,"ms0:")){
        fprintf(stderr,"MAX unsupported device control: %s command %08X\n",device,command);
        psp_unimplemented(psp_cpu.r[PSP_REG_RA],"device has no native control binding");return;
    }
    if(command==0x02415821u){
        if(input_size<4||!psp_mem_ptr(input,4)||memory_callback_count>=32){psp_ret(0x80010016u);return;}
        uint32_t callback=psp_read32(input);
        if(!psp_callback_valid(callback)){psp_ret(0x80010016u);return;}
        memory_callbacks[memory_callback_count++]=callback;
        /* The writable host save directory is inserted and mounted. Registering
         * an insert/eject callback immediately queues its present notification. */
        psp_cpu_state saved=psp_cpu;
        psp_cpu.r[PSP_REG_A0]=callback;psp_cpu.r[PSP_REG_A1]=1;
        psp_hle_call(0xC11BA8C4u);psp_cpu=saved;psp_ret(0);return;
    }
    if(command==0x02415822u){
        if(input_size<4||!psp_mem_ptr(input,4)){psp_ret(0x80010016u);return;}
        uint32_t callback=psp_read32(input);
        for(unsigned i=0;i<memory_callback_count;++i)if(memory_callbacks[i]==callback){
            memmove(memory_callbacks+i,memory_callbacks+i+1,(memory_callback_count-i-1)*sizeof *memory_callbacks);
            --memory_callback_count;psp_ret(0);return;
        }
        psp_ret(0x80010016u);return;
    }
    if(command==0x02425823u||command==0x02425824u){
        if(!psp_mem_ptr(output,4)||(command==0x02425824u&&output_size!=4)){psp_ret(0x80010016u);return;}
        psp_write32(output,command==0x02425823u?1:0);psp_ret(0);return;
    }
    fprintf(stderr,"MAX unsupported Memory Stick command %08X\n",command);
    psp_unimplemented(psp_cpu.r[PSP_REG_RA],"Memory Stick command not implemented");
}
void alpha_max_firmware_register(void){
    alpha_max_network_register();
    psp_hle_register(0x46EBB729u,"sceUmdUser","sceUmdCheckMedium",check_medium);
    psp_hle_register(0xC6183D47u,"sceUmdUser","sceUmdActivate",activate);
    psp_hle_register(0x8EF08FCEu,"sceUmdUser","sceUmdWaitDriveStat",wait_drive_state);
    psp_hle_register(0x6B4A146Cu,"sceUmdUser","sceUmdGetDriveStat",get_drive_state);
    psp_hle_register(0xB7F46618u,"ModuleMgrForUser","sceKernelLoadModuleByID",load_module_fd);
    psp_hle_register(0x50F0C1ECu,"ModuleMgrForUser","sceKernelStartModule",start_module);
    psp_hle_register(0xD1FF982Au,"ModuleMgrForUser","sceKernelStopModule",stop_module);
    psp_hle_register(0x2E0911AAu,"ModuleMgrForUser","sceKernelUnloadModule",unload_module);
    psp_hle_register(0x54F5FB11u,"IoFileMgrForUser","sceIoDevctl",memory_device_control);
    psp_hle_register(0x773DD3A3u,"sceDisplay","sceDisplayGetCurrentHcount",display_hcount);
    psp_hle_register(0x9C6EAAD7u,"sceDisplay","sceDisplayGetVcount",display_vcount);
    psp_hle_register(0x8874DBE0u,"sceUtility","sceUtilitySavedataGetStatus",initial_savedata_status);
    psp_hle_register(0x3EE30821u,"UtilsForUser","sceKernelDcacheWritebackRange",coherent_cache_range);
}
