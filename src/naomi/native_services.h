#pragma once
#include "dream/runtime/sh4/ctx.h"
#include "dream/runtime/memory.h"

namespace alpha::naomi {
// The game calls this ABI through its table at AC018000. The PC adapter
// installs native function bindings and settings data, never BIOS instructions.
void initialize_services(dream::sh4::Ctx&,dream::Memory&);
void validate_service_profile(dream::sh4::Ctx&,dream::Memory&);
}
