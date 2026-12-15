#pragma once
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
namespace alpha::saturn {
inline bool startupKeyValid(std::string_view key){if(key.size()!=64)return false;for(char c:key)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;return true;}
inline bool startupVerified(const std::filesystem::path& directory,std::string_view key){
 if(!startupKeyValid(key))return false;const std::string expected="SATURN-GPU-OK01\n"+std::string(key)+"\n";std::ifstream in(directory/(std::string(key)+".ok"),std::ios::binary|std::ios::ate);if(!in||in.tellg()!=std::streampos(expected.size()))return false;
 in.seekg(0);std::string data(expected.size(),'\0');in.read(data.data(),std::streamsize(data.size()));return in&&data==expected;
}
inline bool saveStartupVerified(const std::filesystem::path& directory,std::string_view key){
 if(!startupKeyValid(key))return false;std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 std::ofstream out(directory/(std::string(key)+".ok"),std::ios::binary|std::ios::trunc);out<<"SATURN-GPU-OK01\n"<<key<<'\n';out.flush();return bool(out);
}
}
