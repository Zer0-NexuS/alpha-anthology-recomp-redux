/* Real-disc adapter boundary checks; not gameplay certification. */
#include "disc.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    disc d;
    if(disc_open(&d,argv[1])){fprintf(stderr,"%s\n",d.err);return 3;}
    if(d.ntracks!=2 || d.total_sectors!=266079 || d.tracks[1].start_lba!=264579) return 4;
    const uint32_t lbas[]={0,16,39,273,264428,264429,264579,266078};
    for(unsigned i=0;i<sizeof(lbas)/sizeof(*lbas);++i){
        unsigned char raw[2352],data[2048];track_mode mode;
        if(disc_read_raw(&d,lbas[i],raw))return 5;
        int rc=disc_read_sector(&d,lbas[i],data,&mode);
        if((i<5 && (rc!=0 || mode!=TRACK_MODE1)) || (i>=5 && (rc!=-2 || mode!=TRACK_AUDIO)))return 6;
        if(fwrite(raw,1,sizeof(raw),stdout)!=sizeof(raw))return 7;
    }
    unsigned char raw[2352];
    if(disc_read_raw(&d,266079,raw)==0 || disc_track_for_lba(&d,266079)!=NULL)return 8;
    disc_close(&d);
    return 0;
}
