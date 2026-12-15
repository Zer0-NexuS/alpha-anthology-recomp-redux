#pragma once
#include <cstdint>
namespace dream::sh4::native_control {
// Native-only opt-in. Explicit returns unwind C++ frames normally, including
// device/interrupt RAII. Genuine failures keep the ordinary exception path.
struct State {bool enabled=false,pending=false;std::uint32_t target=0;};
inline thread_local State state;
struct Scope {
 State previous=state;
 explicit Scope(bool enabled){state={enabled,false,0};}
 ~Scope(){state=previous;}
 Scope(const Scope&)=delete;
};
}
