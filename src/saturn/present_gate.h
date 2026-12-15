#pragma once
namespace alpha::saturn {
// A synchronous VSync Present is an output boundary, not a worker poll wait.
// During play, only a newly submitted image should enter that boundary.
class PresentGate {
 bool initialized_=false;
public:
 bool needed(bool newImage,bool interactive,bool finished){
  if(newImage||interactive||finished||!initialized_){initialized_=true;return true;}
  return false;
 }
};
}
