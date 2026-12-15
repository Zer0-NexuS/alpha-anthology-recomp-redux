/* Read-only X11 keyboard trace for the isolated validation display. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

int XQueryKeymap(void *display,char keys[32]){
    static int (*original)(void *,char *)=NULL;
    static unsigned logged=0;
    if(!original)original=dlsym(RTLD_NEXT,"XQueryKeymap");
    const int result=original(display,keys);
    unsigned nonzero=0;for(unsigned i=0;i<32;++i)nonzero|=(unsigned char)keys[i];
    if((nonzero||logged<2)&&logged<128){
        const char *path=getenv("ALPHA_X11_KEY_TRACE");FILE *f=path?fopen(path,"a"):NULL;
        if(f){fprintf(f,"query %u:",logged);for(unsigned i=0;i<32;++i)if(keys[i])fprintf(f," %u=%02x",i,(unsigned char)keys[i]);fprintf(f,"\n");fclose(f);}
        ++logged;
    }
    return result;
}
