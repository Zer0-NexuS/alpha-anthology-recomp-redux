// QA metadata from the same camera policy used by the current player.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include "native_stage_view.h"
int main(int argc,char **argv){if(argc!=4)return 2;int first,last;alpha_max_stage_camera_bounds(std::atoi(argv[1]),std::atoi(argv[2]),std::atoi(argv[3]),&first,&last);std::printf("%d,%d\n",first,last);}
