#!/usr/bin/env python3
"""Convert selected constants into explicit fixed-point representations.

The receiving game field must already have a proven width and scale. This
utility does not replace floating-point arithmetic or infer a CPS2-wide format.
"""
import argparse
from decimal import Decimal, InvalidOperation, localcontext
from fractions import Fraction
import json
from pathlib import Path
import struct


def round_fraction(value, mode):
    numerator, denominator = value.numerator, value.denominator
    if mode == "floor":
        return numerator // denominator
    if mode == "ceil":
        return -((-numerator) // denominator)
    sign = -1 if numerator < 0 else 1
    whole, rest = divmod(abs(numerator), denominator)
    if mode == "toward-zero":
        return sign * whole
    if mode != "nearest-even":
        raise ValueError("Unknown rounding mode")
    if rest * 2 > denominator or (rest * 2 == denominator and whole % 2):
        whole += 1
    return sign * whole


def exact_text(value):
    # Every accepted input denominator is a product of powers of 2 and 5.
    denominator = value.denominator
    powers = []
    for divisor in (2, 5):
        count = 0
        while denominator % divisor == 0:
            denominator //= divisor
            count += 1
        powers.append(count)
    if denominator != 1:
        return f"{value.numerator}/{value.denominator}"
    with localcontext() as context:
        context.prec = max(40, len(str(abs(value.numerator))) + sum(powers) + 4)
        return format(Decimal(value.numerator) / Decimal(value.denominator), "f")


def convert(value, width, fractional_bits, signed, rounding, overflow):
    if not value.is_finite():
        raise ValueError("NaN and infinity cannot be encoded as fixed-point constants")
    if width not in (8, 16, 32):
        raise ValueError("width must be 8, 16, or 32")
    if not 0 <= fractional_bits <= width - int(signed):
        raise ValueError("fractional_bits is outside the chosen field format")
    fraction = Fraction(value)
    raw = round_fraction(fraction * (1 << fractional_bits), rounding)
    minimum = -(1 << (width - 1)) if signed else 0
    maximum = (1 << (width - 1)) - 1 if signed else (1 << width) - 1
    saturated = False
    if not minimum <= raw <= maximum:
        if overflow != "saturate":
            raise ValueError(f"Rounded integer {raw} is outside [{minimum}, {maximum}]")
        raw = min(maximum, max(minimum, raw))
        saturated = True
    bits = raw & ((1 << width) - 1)
    represented = Fraction(raw, 1 << fractional_bits)
    return {
        "input": str(value), "width_bits": width, "fractional_bits": fractional_bits,
        "signed": signed, "rounding": rounding, "overflow_policy": overflow,
        "raw_integer": raw, "hex": f"0x{bits:0{width // 4}X}",
        "big_endian_hex": bits.to_bytes(width // 8, "big").hex().upper(),
        "represented_value": exact_text(represented),
        "error": exact_text(represented - fraction), "saturated": saturated
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("values", nargs="*", help="Decimal constants; for negative values use -- before the values")
    parser.add_argument("--input-f32", type=Path, help="Raw binary32 constants, four bytes each")
    parser.add_argument("--input-endian", choices=("little", "big"))
    parser.add_argument("--width", type=int, required=True, choices=(8, 16, 32))
    parser.add_argument("--frac-bits", type=int, required=True)
    parser.add_argument("--unsigned", action="store_true")
    parser.add_argument("--rounding", choices=("nearest-even", "toward-zero", "floor", "ceil"), default="nearest-even")
    parser.add_argument("--overflow", choices=("error", "saturate"), default="error")
    parser.add_argument("--format", choices=("json", "asm", "bin"), default="json")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    try:
        if bool(args.values) == bool(args.input_f32):
            raise ValueError("Provide decimal values OR --input-f32")
        if args.input_f32:
            if not args.input_endian:
                raise ValueError("--input-f32 requires --input-endian")
            source = args.input_f32.read_bytes()
            if len(source) % 4 or not source:
                raise ValueError("binary32 input must contain a positive multiple of four bytes")
            format_string = "<f" if args.input_endian == "little" else ">f"
            values = [Decimal.from_float(item[0]) for item in struct.iter_unpack(format_string, source)]
        else:
            if args.input_endian:
                raise ValueError("--input-endian only applies to --input-f32")
            values = [Decimal(text) for text in args.values]
        rows = [convert(value, args.width, args.frac_bits, not args.unsigned,
                        args.rounding, args.overflow) for value in values]
        if args.format == "bin":
            if not args.output:
                raise ValueError("Binary output requires --output")
            payload = b"".join(bytes.fromhex(row["big_endian_hex"]) for row in rows)
            args.output.write_bytes(payload)
        else:
            if args.format == "asm":
                directive = {8: ".byte", 16: ".word", 32: ".long"}[args.width]
                text = "\n".join(f"{directive} {row['hex']} /* {row['input']}; error {row['error']}; saturated={row['saturated']} */" for row in rows) + "\n"
            else:
                text = json.dumps({"scope": "CONSTANT_CONVERSION_ONLY", "values": rows}, indent=2) + "\n"
            if args.output:
                args.output.write_text(text, encoding="utf-8")
            else:
                print(text, end="")
    except (ValueError, OSError, InvalidOperation, OverflowError) as error:
        parser.exit(2, f"constant conversion failed: {error}\n")


if __name__ == "__main__":
    main()
