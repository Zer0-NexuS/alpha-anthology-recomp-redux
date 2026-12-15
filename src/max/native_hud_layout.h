#pragma once
/* Preserve health percentage inside the active stage width. */
static inline int alpha_max_health_x(int x, int side, int wing) {
    const int width=144+wing;
    return side < 0 ? 176 - ((176 - x) * width + 72) / 144
                    : 208 + ((x - 208) * width + 72) / 144;
}
