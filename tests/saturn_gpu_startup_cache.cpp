#include "gpu_startup_cache.h"
#include <cassert>
#include <chrono>
#include <cstdio>
int main(){
 namespace fs=std::filesystem;using namespace alpha::saturn;const auto dir=fs::temp_directory_path()/("saturn-startup-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));assert(fs::create_directory(dir));
 std::string a(64,'a'),b(64,'b');assert(!startupVerified(dir,a));assert(saveStartupVerified(dir,a));assert(startupVerified(dir,a));assert(!startupVerified(dir,b));assert(!startupVerified(dir,"../invalid"));
 {std::ofstream out(dir/(a+".ok"),std::ios::trunc);out<<"SATURN-GPU-OK01\n"<<a.substr(0,16);}assert(!startupVerified(dir,a));assert(saveStartupVerified(dir,a));assert(startupVerified(dir,a));
 {std::ofstream out(dir/(a+".ok"),std::ios::app);out<<'x';}assert(!startupVerified(dir,a));assert(saveStartupVerified(dir,a));assert(startupVerified(dir,a));assert(saveStartupVerified(dir,b));assert(startupVerified(dir,b));assert(startupVerified(dir,a));
 fs::remove_all(dir);std::puts("{\"passed\":true,\"cold_miss\":true,\"warm_hit\":true,\"changed_key_miss\":true,\"truncated_receipt_rejected\":true,\"oversized_receipt_rejected\":true,\"independent_versions_retained\":true}");
}
