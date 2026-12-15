/* Validation-only SDL2 virtual controller. No keyboard or game-code injection. */
#define _GNU_SOURCE
#include <SDL.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static SDL_Joystick *pad;
static pthread_t thread;
static atomic_int running;
static const char *control_path;

static void *drive(void *unused){
    unsigned previous=~0u,old_hat=~0u;
    while(atomic_load(&running)){
        unsigned buttons=0,hat=0;FILE *f=fopen(control_path,"r");
        if(f){fscanf(f,"%x %x",&buttons,&hat);fclose(f);}
        SDL_LockJoysticks();
        for(unsigned i=0;i<15;++i)SDL_JoystickSetVirtualButton(pad,i,(buttons>>i)&1);
        SDL_JoystickSetVirtualHat(pad,0,hat);
        SDL_UnlockJoysticks();
        if(previous!=buttons||old_hat!=hat){
            char path[4096];snprintf(path,sizeof(path),"%s.log",control_path);f=fopen(path,"a");
            if(f){fprintf(f,"controller buttons=%04x hat=%02x\n",buttons,hat);fclose(f);}
            previous=buttons;old_hat=hat;
        }
        usleep(5000);
    }
    return NULL;
}
static void stop(void){if(atomic_exchange(&running,0))pthread_join(thread,NULL);}
__attribute__((constructor)) static void setup(void){
    control_path=getenv("ALPHA_RETROARCH_CONTROLLER_FILE");if(!control_path)return;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    if(SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER))return;
    SDL_VirtualJoystickDesc desc;memset(&desc,0,sizeof(desc));desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    desc.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER;desc.naxes=6;desc.nbuttons=15;desc.nhats=1;
    desc.vendor_id=0x045e;desc.product_id=0x02e0;desc.button_mask=0x7fff;desc.axis_mask=0x3f;
    desc.name="Alpha Collection QA Controller";
    const int device=SDL_JoystickAttachVirtualEx(&desc);
    if(device<0||!(pad=SDL_JoystickOpen(device)))return;
    atomic_store(&running,1);if(pthread_create(&thread,NULL,drive,NULL))atomic_store(&running,0);
}
void SDL_Quit(void){stop();void (*original)(void)=dlsym(RTLD_NEXT,"SDL_Quit");original();}
void SDL_QuitSubSystem(Uint32 flags){
    if(flags&(SDL_INIT_JOYSTICK|SDL_INIT_GAMECONTROLLER))stop();
    void (*original)(Uint32)=dlsym(RTLD_NEXT,"SDL_QuitSubSystem");original(flags);
}
__attribute__((destructor)) static void teardown(void){stop();}
