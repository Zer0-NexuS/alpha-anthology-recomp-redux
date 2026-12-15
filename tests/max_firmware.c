/* Native service contracts with the verified user disc files; no guest CPU. */
#include "../src/max_psp_firmware.h"
#include <psprecomp/hle.h>
#include <psprecomp/recomp_rt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define REQUIRE(c) do{if(!(c)){fprintf(stderr,"MAX firmware line %d: %s\n",__LINE__,#c);exit(1);}++checks;}while(0)
static unsigned checks;
static uint32_t call(uint32_t nid,uint32_t a,uint32_t b,uint32_t c,uint32_t d){
    psp_cpu.r[PSP_REG_A0]=a;psp_cpu.r[PSP_REG_A1]=b;psp_cpu.r[PSP_REG_A2]=c;psp_cpu.r[PSP_REG_A3]=d;
    psp_hle_call(nid);return psp_cpu.r[PSP_REG_V0];
}
static void string_at(uint32_t addr,const char *str){REQUIRE(!psp_mem_write_block(addr,str,(uint32_t)strlen(str)+1));}
int main(int argc,char **argv){
    if(argc!=3)return 2;
    REQUIRE(!psp_mem_init());psp_cpu_reset();psp_hle_init();
    REQUIRE(!alpha_max_firmware_mount(argv[1]));alpha_max_firmware_register();psp_io_set_root(argv[1]);
    uint32_t initial_vcount=call(0x9C6EAAD7u,0,0,0,0);
    REQUIRE(initial_vcount==(uint32_t)psp_display_vblanks());
    REQUIRE(call(0x9C6EAAD7u,0,0,0,0)==initial_vcount);
    string_at(0x08801000u,"disc0:");string_at(0x08801010u,"bad:");
    REQUIRE(call(0x46EBB729u,0,0,0,0)==1);
    REQUIRE(call(0x6B4A146Cu,0,0,0,0)==0x12u);
    REQUIRE(call(0xC6183D47u,0,0x08801000u,0,0)==0x80010016u);
    REQUIRE(call(0xC6183D47u,1,0x08801010u,0,0)==0x80010016u);
    REQUIRE(call(0xC6183D47u,1,0x08801000u,0,0)==0);
    REQUIRE(call(0x6B4A146Cu,0,0,0,0)==0x32u);
    REQUIRE(call(0x8EF08FCEu,0x20,0,0,0)==0);
    REQUIRE(call(0x8EF08FCEu,0,0,0,0)==0x80010016u);
    REQUIRE(call(0xB7F46618u,2,0,0,0)==0x80010009u);
    const char *names[]={"audiocodec.prx","libatrac3plus.prx","libfont.prx","sc_sascore.prx","videocodec.prx","mpeg.prx","mpegbase.prx"};
    for(unsigned i=0;i<7;++i){
        char path[256];snprintf(path,sizeof path,"disc0:/PSP_GAME/USRDIR/usa/module/%s",names[i]);
        string_at(0x08801100u,path);
        uint32_t fd=call(0x109F50BCu,0x08801100u,1,0,0);REQUIRE(fd>=3 && fd<67);
        REQUIRE(!strcmp(psp_io_file_name(fd),path));
        psp_cpu.r[PSP_REG_T0]=0;
        REQUIRE(call(0x27EB27B8u,fd,0,7,0)==7); /* sceIoLseek, aligned 64-bit argument */
        uint32_t uid=call(0xB7F46618u,fd,0,0,0);REQUIRE(uid>=0x70000 && uid<0x70010);
        psp_cpu.r[PSP_REG_T0]=1;
        REQUIRE(call(0x27EB27B8u,fd,0,0,0)==7); /* loader did not consume stream */
        psp_write32(0x08802000u,0xDEADBEEFu);
        REQUIRE(call(0x50F0C1ECu,uid,0,0,0x08802000u)==uid);
        REQUIRE(psp_read32(0x08802000u)==0);
        REQUIRE(call(0x2E0911AAu,uid,0,0,0)!=0); /* active module cannot disappear */
        REQUIRE(call(0xD1FF982Au,uid,0,0,0x08802000u)==0);
        REQUIRE(call(0x2E0911AAu,uid,0,0,0)==uid);
        REQUIRE(call(0x50F0C1ECu,uid,0,0,0)==0x8002012eu);
        REQUIRE(call(0x810C4BC3u,fd,0,0,0)==0); /* sceIoClose */
        REQUIRE(psp_io_file_name(fd)==NULL);
    }
    psp_io_set_root(argv[2]);
    string_at(0x08801100u,"disc0:/PSP_GAME/USRDIR/usa/module/audiocodec.prx");
    uint32_t fd=call(0x109F50BCu,0x08801100u,1,0,0);REQUIRE(fd>=3 && fd<67);
    REQUIRE(call(0xB7F46618u,fd,0,0,0)==0x80020148u);
    REQUIRE(call(0x810C4BC3u,fd,0,0,0)==0);
    psp_io_set_root(argv[1]);
    string_at(0x08801100u,"disc0:/PSP_GAME/USRDIR/usa/data/select_u.pac");
    fd=call(0x109F50BCu,0x08801100u,1,0,0);REQUIRE(fd>=3 && fd<67);
    REQUIRE(call(0xA0B5A7C2u,fd,0x08810000u,256,0)==0);
    REQUIRE(call(0xA0B5A7C2u,fd,0x08811000u,256,0)==0x80020329u);
    REQUIRE(call(0x3251EA56u,fd,0,0,0)==SCE_KERNEL_ERROR_ILLEGAL_ADDR);
    REQUIRE(call(0x3251EA56u,fd,0x08803000u,0,0)==0);
    REQUIRE(psp_read32(0x08803000u)==256 && psp_read32(0x08803004u)==0);
    char path[1024];snprintf(path,sizeof path,"%s/disc/PSP_GAME/USRDIR/usa/data/select_u.pac",argv[1]);
    FILE *reference=fopen(path,"rb");unsigned char bytes[256];REQUIRE(reference);
    REQUIRE(fread(bytes,1,sizeof bytes,reference)==sizeof bytes);fclose(reference);
    REQUIRE(!memcmp(bytes,psp_mem_ptr(0x08810000u,sizeof bytes),sizeof bytes));
    REQUIRE(call(0x3251EA56u,fd,0x08803000u,0,0)==0x8002032au);
    REQUIRE(call(0xA0B5A7C2u,fd,0x08810000u,0,0)==0);
    REQUIRE(call(0x3251EA56u,fd,0x08803000u,0,0)==0 && psp_read32(0x08803000u)==0);
    REQUIRE(call(0x810C4BC3u,fd,0,0,0)==0);
    REQUIRE(call(0x3251EA56u,fd,0x08803000u,0,0)==0x80020323u);
    REQUIRE(psp_mem_bad_access==0 && psp_hle_unimplemented_calls()==0 && psp_unimplemented_total()==0);
    printf("MAX native firmware: %u contract checks; 7 verified module lifecycles, guest offsets preserved, corrupt module rejected; async payload/completion/busy/consumption verified; no unmapped accesses or unsupported calls.\n",checks);
    return 0;
}
