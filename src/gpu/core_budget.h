#pragma once
#include <cstdio>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace alpha::gpu {
// Four application roles: window/GPU submission, ordered guest execution,
// source command preparation, and native-width command preparation.
inline void coreRole(unsigned role,const char *name){
#ifdef _WIN32
 static const auto masks=[] {
  std::vector<DWORD_PTR> selected;DWORD_PTR available=0,system=0;
  if(!GetProcessAffinityMask(GetCurrentProcess(),&available,&system))return selected;
  DWORD length=0;GetLogicalProcessorInformationEx(RelationProcessorCore,nullptr,&length);
  std::vector<unsigned char> bytes(length);
  if(length&&GetLogicalProcessorInformationEx(RelationProcessorCore,reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(bytes.data()),&length)){
   for(DWORD at=0;at<length;){auto *p=reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(bytes.data()+at);if(!p->Size||p->Size>length-at)break;
    if(p->Relationship==RelationProcessorCore&&p->Processor.GroupCount==1&&p->Processor.GroupMask[0].Group==0){
     DWORD_PTR bits=p->Processor.GroupMask[0].Mask&available;
     if(bits&&selected.size()<4)selected.push_back(bits&(~bits+1));
    }at+=p->Size;
   }
  }
  DWORD_PTR used=0;for(auto mask:selected)used|=mask;
  for(unsigned bit=0;bit<sizeof(DWORD_PTR)*8&&selected.size()<4;++bit){DWORD_PTR mask=DWORD_PTR(1)<<bit;if((available&mask)&&!(used&mask)){selected.push_back(mask);used|=mask;}}
  if(!selected.empty()&&!SetProcessAffinityMask(GetCurrentProcess(),used))selected.clear();
  std::fprintf(stderr,"ANTHOLOGY_CORE_BUDGET requested=4 selected=%zu process_affinity_applied=%d\n",selected.size(),int(!selected.empty()));return selected;
 }();
 DWORD_PTR mask=masks.empty()?0:masks[role%masks.size()];bool pinned=mask&&SetThreadAffinityMask(GetCurrentThread(),mask);
 std::fprintf(stderr,"ANTHOLOGY_CORE_ROLE role=%u name=%s thread=%lu affinity_mask=%llx applied=%d\n",role,name,(unsigned long)GetCurrentThreadId(),(unsigned long long)mask,int(pinned));
#else
 (void)role;(void)name;
#endif
}
}
