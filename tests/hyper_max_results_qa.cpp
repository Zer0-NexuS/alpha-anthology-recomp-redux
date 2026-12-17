#define main hyperResultsCounterMain
#include "hyper_max_results_counters.cpp"
#undef main
#define ALPHA_HYPER_RESULT_PROBE_LIBRARY
#include "hyper_max_result_probe.cpp"
int main(int argc,char **argv) {
    if(argc!=4&&argc!=6)return 2;
    char *counterArgs[]{argv[0],argv[1]};
    if(const int result=hyperResultsCounterMain(2,counterArgs))return result;
    return hyperResultProbe(argc,argv);
}
