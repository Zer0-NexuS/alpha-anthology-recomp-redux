// A single full-collection native producer for menu and gameplay regressions.
#define main mixServiceReplayMain
#include "mix_service_replay.cpp"
#undef main
#define main mixVsReplayMain
#include "mix_vs_transition_probe.cpp"
#undef main
#define main mixGameplayReplayMain
#include "mix_gameplay_regression.cpp"
#undef main
#define main mixAttractReplayMain
#include "mix_attract_replay.cpp"
#undef main
#define main mixStagesReplayMain
#include "mix_stages_qa.cpp"
#undef main
#define main mixCallbacksMain
#include "mix_state_callbacks.cpp"
#undef main

int main(int argc,char **argv){
    if(argc<2)return 2;
    const std::string_view mode=argv[1];
    if(mode=="service")return mixServiceReplayMain(argc-1,argv+1);
    if(mode=="versus")return mixVsReplayMain(argc-1,argv+1);
    if(mode=="gameplay")return mixGameplayReplayMain(argc-1,argv+1);
    if(mode=="attract")return mixAttractReplayMain(argc-1,argv+1);
    if(mode=="stages")return mixStagesReplayMain(argc-1,argv+1);
    if(mode=="callbacks")return mixCallbacksMain(argc-1,argv+1);
    return 2;
}
