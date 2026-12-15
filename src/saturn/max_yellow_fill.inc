// Alpha 3 MAX shades the live fill horizontally over its current length.
// The timer end is yellow on both sides. The outer end is green for P1
// and cyan for P2. The steps here are the displayed RGB555 colour bands.
ALPHA_METER_INLINE ALPHA_METER_UINT alpha_max_yellow_fill(
    ALPHA_METER_UINT column, ALPHA_METER_UINT width, ALPHA_METER_UINT right_side)
{
    const ALPHA_METER_UINT yellow = 29u | (28u << 5u);
    if (column + 1u >= width)
        return 0x8000u | yellow;
    if (column == 0u)
        return 0x8000u | (right_side ? (26u << 5u) | (29u << 10u) : 30u << 5u);

    const ALPHA_METER_UINT red = (30u * (column + 1u) - 1u) / width;
    const ALPHA_METER_UINT middle = (30u * column + 15u) / width;
    const ALPHA_METER_UINT green = right_side
        ? 26u + (middle >= 14u ? 1u : 0u) + (middle >= 29u ? 1u : 0u)
        : 30u - (middle >= 1u ? 1u : 0u) - (middle >= 16u ? 1u : 0u);
    const ALPHA_METER_UINT blue = right_side ? 29u - (30u * column) / width : 0u;
    return 0x8000u | red | (green << 5u) | (blue << 10u);
}
