#include "vmu_files.h"
#include <iostream>
int main(int n,char**a)try{if(n!=3)return 2;auto s=alpha::naomi::vmu::save_file(a[1]);alpha::naomi::vmu::write(a[2],alpha::naomi::vmu::prepare_naomi_card(alpha::naomi::vmu::import_save(a[1],alpha::naomi::vmu::blank())));std::cout<<std::string(reinterpret_cast<char*>(s.entry.data()+4),12)<<" blocks="<<s.data.size()/512<<'\n';}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
