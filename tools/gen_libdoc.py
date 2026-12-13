#!/usr/bin/env python3
"""gen_libdoc.py — build docs/LIBRARY.md from the generator index."""
import json, os, re, collections

import os as _os
idx = json.load(open("lib/index.json"))
funcs = idx["functions"]
if _os.path.exists("lib/index2.json"):
    idx2 = json.load(open("lib/index2.json"))
    funcs = funcs + idx2["functions"]
by_mod = collections.OrderedDict()
for name in funcs:
    m = re.match(r"([a-z]+?)(?:_|8|$)", name)
    fam = re.sub(r"_(u8|u16|u32|u64|i8|i16|i32|i64).*", "", name)
    fam = re.split(r"[0-9]", fam)[0]
    by_mod.setdefault(fam, []).append(name)

DESC = {
 "addk": "truncated add with a baked-in constant",
 "subk": "truncated subtract with a baked-in constant",
 "mulk": "truncated multiply with a baked-in constant",
 "clamp": "clamp a value into a compile-time range",
 "clampk": "symmetric clamp to [-n, n]",
 "gcd": "greatest common divisor, Euclid with a seeded offset",
 "isqrt": "integer square root, restoring bit method",
 "rotl": "rotate left by a fixed amount",
 "rotr": "rotate right by a fixed amount",
 "bfx": "extract a bitfield (offset, width)",
 "bfi": "insert a bitfield (offset, width)",
 "mix": "constant-tuned integer avalanche mixer",
 "fnv1a": "FNV-1a 32 over a NUL terminated string, custom basis",
 "djb2": "djb2 string hash, custom seed and multiplier",
 "sum": "byte stream sum with a seed",
 "xor": "byte stream xor accumulator with a seed",
 "fill": "fill a buffer with one of 256 byte values",
 "crc8": "table driven CRC-8, one table per generator polynomial",
 "itoa": "integer to string in a fixed base",
 "utoa": "integer to string, unsigned interpretation",
 "q": "fixed point multiply / divide in Q(int).(frac)",
 "vec": "element-wise buffer operation over a fixed window",
 "sat": "saturating add or subtract with a baked-in constant",
 "blend": "blend two integers with a constant and a rotation",
 "mix2": "two stage shift/multiply avalanche with baked constants",
 "affine": "affine transform x*a + b with both constants baked in",
 "poly2": "quadratic a*x*x + b, constants baked in",
 "scaleq": "scale by n / 2^s using a shift, exact",
 "wrap": "reduce into [0, N) with the modulus baked in",
 "satmul": "multiply then saturate, never wraps",
 "thresh": "threshold compare, branch free, result 0 or 1",
 "ema": "exponential moving average, alpha baked in",
 "paritymask": "parity of a masked value",
 "revb": "byte reverse plus shift, endian helper",
 "gray8": "binary to Gray code for a baked value",
 "dot": "dot product over a fixed buffer length",
 "fir": "multiply accumulate over N taps",
 "bn": "limb wise big integer primitives",
 "mask": "keep the low N bits, width safe",
 "unit": "linear unit conversion with a baked ratio",
 "geo": "squared distance helper scaled by a constant",
 "rangefold": "fold a value into [N, 3N]",
}

os.makedirs("docs", exist_ok=True)
with open("docs/LIBRARY.md", "w") as f:
    f.write("# ABYSS standard library\n\n")
    f.write("**%d functions**, built from `lib/core.ab` (hand written) and "
            "`lib/gen/*.ab` (generated families).\n\n" % len(funcs))
    f.write("Link it with `-l build/libabyss.abi`. Every symbol listed here can be "
            "called directly:\n\n")
    f.write("```asm\n    mov r0, #48\n    mov r1, #18\n    call gcd_u32_5\n```\n\n")
    f.write("ABI for every function: arguments in `r0..r3`, result in `r0`, "
            "`r0-r5` volatile, `r6-r13` preserved.\n\n")
    f.write("## Families\n\n| family | functions | what it does | example symbol |\n")
    f.write("|---|---:|---|---|\n")
    for fam, names in by_mod.items():
        key = next((k for k in sorted(DESC, key=len, reverse=True) if fam.startswith(k)), None)
        desc = DESC.get(key, "")
        f.write("| `%s*` | %d | %s | `%s` |\n" % (fam, len(names), desc, names[0]))
    f.write("\n## Naming\n\n")
    f.write("| token | meaning |\n|---|---|\n")
    f.write("| `u8 u16 u32 u64` | unsigned, result truncated to that width |\n")
    f.write("| `i8 i16 i32 i64` | signed, result sign-extended from that width |\n")
    f.write("| `_k<N>` | the family constant is N |\n")
    f.write("| `_<lo>_<hi>` | the family range is lo..hi |\n")
    f.write("| `_b<base>` | integer base (2..36) |\n")
    f.write("| `q<I>_<F>_mul` | Q(I).(F) fixed point multiply |\n")
    f.write("\n## Complete index\n\n")
    for fam, names in by_mod.items():
        f.write("### %s (%d)\n\n" % (fam, len(names)))
        f.write(", ".join("`%s`" % n for n in names[:40]))
        if len(names) > 40:
            f.write(" … *and %d more*" % (len(names) - 40))
        f.write("\n\n")
    f.write("---\n\nHand written core (`lib/core.ab`): `putc newline print println "
            "print_int print_hex min3 max3 clamp is_prime ipow zero mem_copy "
            "mem_equal swap64 sort_i64 array_sum strlen_local rand_seed rand_range "
            "exit`.\n")
print("wrote docs/LIBRARY.md")
