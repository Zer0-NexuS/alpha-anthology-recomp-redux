/* Shade the original fill colour from a lit top edge to a darker base.
 * Keep the game's hue and flash phase. Both packed RGB orders use the same
 * arithmetic, with five bits per channel on Saturn and eight on CPS-2. */
ALPHA_METER_INLINE ALPHA_METER_UINT alpha_power_meter_shade(
    ALPHA_METER_UINT colour, ALPHA_METER_UINT bits,
    ALPHA_METER_UINT row, ALPHA_METER_UINT last_row)
{
    if (last_row == 0u) return colour;
    const ALPHA_METER_UINT mask = (1u << bits) - 1u;
    const ALPHA_METER_UINT highlight = 42u * (last_row - row) / last_row;
    const ALPHA_METER_UINT shade = 98u * row / last_row;
    ALPHA_METER_UINT result = 0u;
    for (ALPHA_METER_UINT shift = 0u; shift < 3u * bits; shift += bits) {
        const ALPHA_METER_UINT channel = (colour >> shift) & mask;
        const ALPHA_METER_UINT value =
            (channel * (255u - shade - highlight) + mask * highlight + 127u) / 255u;
        result |= value << shift;
    }
    return result;
}
