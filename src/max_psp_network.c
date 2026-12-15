/* MAX's offline network service initialization. Transport/session creation is
 * deliberately not registered until it has a real HostKit implementation. */
#include "max_psp_firmware.h"
#include <psprecomp/hle.h>
#include <psprecomp/recomp_rt.h>
#include <string.h>
static uint32_t loaded,pool,matching_pool,net_stack1,net_stack2;
static int adhoc_ready,control_ready;
static const uint8_t local_mac[6]={2,0x22,0x4d,0x41,0x58,1};
static void load_network_module(void){
    uint32_t module=psp_arg(0);
    if(module<1||module>7){psp_ret(0x80110801u);return;}
    if(module>2){psp_unimplemented(psp_cpu.r[PSP_REG_RA],"native infrastructure network module not implemented");return;}
    if(loaded&(1u<<module)){psp_ret(0x80110802u);return;}
    loaded|=1u<<module;psp_ret(0);
}
static void net_init(void){
    if(pool){psp_unimplemented(psp_cpu.r[PSP_REG_RA],"duplicate network initialization needs lifetime audit");return;}
    uint32_t size=psp_arg(0);
    if(!size){psp_ret(0x800201b7u);return;}
    if(psp_arg(1)<8||psp_arg(1)>0x77||psp_arg(3)<8||psp_arg(3)>0x77){psp_ret(0x80020193u);return;}
    net_stack1=psp_sysmem_alloc(4096,1);net_stack2=psp_sysmem_alloc(4096,1);
    if(net_stack1&&net_stack2)pool=psp_sysmem_alloc(size,0);
    if(!pool){if(net_stack1)psp_sysmem_release(net_stack1);if(net_stack2)psp_sysmem_release(net_stack2);net_stack1=net_stack2=0;}
    psp_ret(pool?0:SCE_KERNEL_ERROR_NO_MEMORY);
}
static void net_term(void){
    if(pool)psp_sysmem_release(pool);if(net_stack1)psp_sysmem_release(net_stack1);if(net_stack2)psp_sysmem_release(net_stack2);
    pool=net_stack1=net_stack2=0;adhoc_ready=control_ready=0;psp_ret(0);
}
static void get_mac(void){
    if(!psp_arg(0)||psp_mem_write_block(psp_arg(0),local_mac,6)){psp_ret(0x80010016u);return;}
    psp_ret(0);
}
static void adhoc_init(void){
    if(!pool){psp_ret(0x80410712u);return;}
    if(adhoc_ready){psp_ret(0x80410713u);return;}adhoc_ready=1;psp_ret(0);
}
static void adhoc_term(void){adhoc_ready=0;psp_ret(0);}
static void control_init(void){
    if(!adhoc_ready){psp_ret(0x80410b08u);return;}
    if(control_ready){psp_ret(0x80410b07u);return;}
    if(psp_arg(2)&&!psp_mem_ptr(psp_arg(2),13)){psp_ret(0x80410b04u);return;}
    control_ready=1;psp_ret(0);
}
static void control_term(void){control_ready=0;psp_ret(0);}
static void control_state(void){
    if(!control_ready){psp_ret(0x80410b08u);return;}
    psp_write32(psp_arg(0),0); /* no session has been opened */
    psp_ret(0);
}
static void matching_init(void){
    if(matching_pool){psp_ret(0x80410812u);return;}
    if(!psp_arg(0)){psp_ret(0x80410806u);return;}
    matching_pool=psp_sysmem_alloc(psp_arg(0),0);psp_ret(matching_pool?0:0x80410809u);
}
static void matching_term(void){if(matching_pool)psp_sysmem_release(matching_pool);matching_pool=0;psp_ret(0);}
static void nickname(void){
    static const char name[]="PLAYER";
    if(psp_arg(0)!=1){psp_ret(0x80110103u);return;}
    if(psp_arg(2)<sizeof name){psp_ret(0x80110102u);return;}
    if(!psp_mem_ptr(psp_arg(1),sizeof name)){psp_ret(0x80010016u);return;}
    psp_mem_write_block(psp_arg(1),name,sizeof name);psp_ret(0);
}
void alpha_max_network_register(void){
    loaded=pool=matching_pool=net_stack1=net_stack2=0;adhoc_ready=control_ready=0;
#define REG(nid,lib,name,fn) psp_hle_register(nid,lib,name,fn)
    REG(0x1579A159u,"sceUtility","sceUtilityLoadNetModule",load_network_module);
    REG(0x34B78343u,"sceUtility","sceUtilityGetSystemParamString",nickname);
    REG(0x39AF39A6u,"sceNet","sceNetInit",net_init);
    REG(0x281928A9u,"sceNet","sceNetTerm",net_term);
    REG(0x0BF0A3AEu,"sceNet","sceNetGetLocalEtherAddr",get_mac);
    REG(0xE1D621D7u,"sceNetAdhoc","sceNetAdhocInit",adhoc_init);
    REG(0xA62C6F57u,"sceNetAdhoc","sceNetAdhocTerm",adhoc_term);
    REG(0xE26F226Eu,"sceNetAdhocctl","sceNetAdhocctlInit",control_init);
    REG(0x9D689E13u,"sceNetAdhocctl","sceNetAdhocctlTerm",control_term);
    REG(0x75ECD386u,"sceNetAdhocctl","sceNetAdhocctlGetState",control_state);
    REG(0x2A2A1E07u,"sceNetAdhocMatching","sceNetAdhocMatchingInit",matching_init);
    REG(0x7945ECDAu,"sceNetAdhocMatching","sceNetAdhocMatchingTerm",matching_term);
#undef REG
}
