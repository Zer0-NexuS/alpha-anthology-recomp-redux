#pragma once
#include "saturn.h"
/* Sprite pixels already use output coordinates. Backgrounds sample the
 * original scene at output minus origin, including scrolling/rotation. */
void alpha_saturn_canvas_composite(saturn *,uint32_t *,int,int,int,int,int,uint64_t);
