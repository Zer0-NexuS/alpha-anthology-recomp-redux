#pragma once
#include "runtime.h"
#ifndef ALPHA_SATURN_DIAGNOSTICS
#error Internal diagnostics must be enabled explicitly
#endif
#include "viewport.h"
/* Development capture only. Never a player-facing emulator interface. */
const void *alpha_saturn_diagnostic_machine(const alpha_saturn_runtime *);
int alpha_saturn_diagnostic_loading(alpha_saturn_runtime *,int);
int alpha_saturn_diagnostic_hide_loading(alpha_saturn_runtime *,int);
int alpha_saturn_diagnostic_enable_canvas_mirror(alpha_saturn_runtime *);
int alpha_saturn_diagnostic_canvas_matches(alpha_saturn_runtime *);
int alpha_saturn_diagnostic_culling(alpha_saturn_runtime *,int);
int alpha_saturn_diagnostic_viewport_features(alpha_saturn_runtime *,unsigned);
void alpha_saturn_diagnostic_viewport(const alpha_saturn_runtime *,alpha_saturn_viewport_status *);
/* Forked Linux diagnostics only: reopen an independent CHD file description.
 * The caller must be a disposable child that ends with _exit(), never destroy.
 * The inherited reader is intentionally untouched to preserve the parent offset. */
int alpha_saturn_diagnostic_child_disc(alpha_saturn_runtime *,const char *);
