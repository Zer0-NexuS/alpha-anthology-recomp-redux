// Private reference only: retain original pre-volume stereo samples while the
// entry observer explicitly steps the isolated AICA. Audio behavior is unchanged.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>
static bool alphaNaomiAudioActive=false;
static std::vector<s16> alphaNaomiAudioSamples;
void alphaNaomiAudioBegin()
{
    alphaNaomiAudioSamples.clear();
    alphaNaomiAudioActive=true;
}
static void alphaNaomiObserveSample(s16 right,s16 left)
{
    if(!alphaNaomiAudioActive)return;
    alphaNaomiAudioSamples.push_back(left);
    alphaNaomiAudioSamples.push_back(right);
}
void alphaNaomiAudioEnd(const std::string& path,unsigned expected)
{
    alphaNaomiAudioActive=false;
    if(alphaNaomiAudioSamples.size()!=expected*2u)std::_Exit(2);
    std::ofstream file(path,std::ios::binary);
    file.write(reinterpret_cast<const char*>(alphaNaomiAudioSamples.data()),alphaNaomiAudioSamples.size()*sizeof(s16));
    file.flush();if(!file)std::_Exit(2);
    std::fprintf(stderr,"ALPHA_ISOLATED_AUDIO samples=%u format=s16le_stereo_LR\n",expected);
}
