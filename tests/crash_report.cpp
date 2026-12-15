// Exercise the actual process-level crash paths; each case runs in a child.
#include "../src/crash_report.h"
#include <stdexcept>
#include <string_view>
int main(int argc,char **argv) {
    if(argc!=2||!alpha::crash::initialize(argv[0],"CrashReportCheck"))return 2;
    alpha::crash::select("hyper","entry-check");
    alpha::crash::step("character-select",921,0x123456,0x10,0x80);
    if(std::string_view(argv[1])=="signal"){
#ifdef _WIN32
        RaiseException(EXCEPTION_ACCESS_VIOLATION,0,0,nullptr);
#else
        std::raise(SIGSEGV);
#endif
        return 3;
    }
    if(std::string_view(argv[1])=="terminate")throw std::runtime_error("crash-report exception fixture");
    if(std::string_view(argv[1])=="native-exit"){
        std::fprintf(stderr,"STRICT_NATIVE_MISSING pc=123456\n");std::exit(86);
    }
    if(std::string_view(argv[1])=="error")alpha::crash::report("missing original HYPER music fixture");
    alpha::crash::finish();return 0;
}
