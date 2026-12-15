#pragma once
#include <stdint.h>
/* Native host inputs are supplied on the simulation thread. */
int alpha_saturn_pad2_attach(const void *machine);
void alpha_saturn_pad2_detach(const void *machine);
int alpha_saturn_pad2_set(const void *machine,uint16_t buttons);
int alpha_saturn_pad2_get(const void *machine,uint8_t *lo,uint8_t *hi);
