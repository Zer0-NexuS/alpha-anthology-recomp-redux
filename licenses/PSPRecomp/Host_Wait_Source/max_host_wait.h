#pragma once
#include <psprecomp/host_policy.h>
#include <exception>
#include <type_traits>
namespace alpha::max {
// Keep C++ exceptions inside the callback until the scheduler has restored its
// register file and CPU ownership. Called only at a completed frame boundary.
template<class F> void waitForHost(F&& wait) {
    struct Call {std::remove_reference_t<F>* function;std::exception_ptr error;};
    Call call{&wait,{}};
    psp_threadman_host_wait([](void* p){
        auto& c=*static_cast<Call*>(p);
        try{(*c.function)();}catch(...){c.error=std::current_exception();}
    },&call);
    if(call.error)std::rethrow_exception(call.error);
}
}
