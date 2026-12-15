#pragma once
#include "d3d11_video.h"
#include <filesystem>
namespace alpha::saturn {
// Executed by the real hardware backend before the first native game field.
// A compile-only or headless test must never mark this check as passed.
void gpuSelfTest(D3D11Video&,const std::filesystem::path& report,bool force=false);
}
