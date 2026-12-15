// Private integration helper: use the same generic importer as the DC player.
#include "../src/naomi/vmu_files.h"
#include <iostream>
int main(int n,char**a)try{
 if(n!=3)return 2;
 auto card=alpha::naomi::vmu::import_save(a[1],alpha::naomi::vmu::blank());
 alpha::naomi::vmu::write(a[2],card);
 std::cout<<"Imported "<<a[1]<<" without changing its original VMU filename\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
