#pragma once
#if defined(_WIN32) && defined(ALPHA_SATURN_GPU_DIAGNOSTIC)
#ifdef __cplusplus
#include <memory>
namespace alpha::saturn::startup {
class Watchdog {struct Impl;std::unique_ptr<Impl> impl_;public:Watchdog();~Watchdog();};
void mainStage(const char*);
}
extern "C" {
#endif
void alpha_saturn_startup_stage(const char *);
#ifdef __cplusplus
}
#endif
#else
static inline void alpha_saturn_startup_stage(const char *stage){(void)stage;}
#ifdef __cplusplus
namespace alpha::saturn::startup {class Watchdog {};inline void mainStage(const char*){}}
#endif
#endif
