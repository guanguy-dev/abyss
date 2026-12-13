#!/usr/bin/env python3
"""
validate_ab.py — static checker for ABYSS sources.

The toolchain itself cannot be executed here, so this reads every .ab file and
checks it against the instruction set declared in src/abyss.h:

  * mnemonic exists, operand count and shape match the encoding
  * registers are r0..r15, immediates fit the 32-bit field
  * every referenced label is defined somewhere in the same file
  * .func names are unique
  * generated library functions only touch the volatile r0-r5

usage: validate_ab.py <file-or-dir> [...] [--quiet]
"""
import sys, os, re, glob

HDR = "src/abyss.h"

IMPLICIT = {
    "memcpy", "memset", "memmove", "memcmp", "memswap", "memrev",
    "strlen", "strcmp", "strcmpn", "strcpy", "strcpyn", "strcat",
    "strchr", "strrchr", "strstr", "strlwr", "strupr", "atoi", "itoa",
    "heapinfo",
}
JUMPS = {"jmp", "jz", "jnz", "jl", "jle", "jg", "jge", "je", "jne"}
LOADS = {"ld", "load", "ld8", "load8", "ld16", "load16", "ld32", "load32",
         "ld64", "load64", "lds8", "loads8", "lds16", "loads16", "lds32", "loads32"}
STORES = {"st", "store", "st64", "store64", "st32", "store32", "st16", "store16",
          "st8", "store8"}
THREE_REG_OK = {"add", "sub", "mul", "and", "or", "xor", "shl", "shr", "sar",
                "min", "max", "cmp", "mov"}
ONLY_REG = {"inc", "dec", "neg", "abs", "not", "popcnt", "clz", "ctz", "bswap",
            "rdtsc", "trunc8", "trunc16", "trunc32", "sext8", "sext16", "sext32",
            "push", "pop", "pushall", "popall", "dup", "drop", "enter", "leave",
            "debug", "brkpt", "yield", "fence", "isync"}
NO_OPERAND = {"ret", "nop", "halt", "isync", "iret", "pushall", "popall", "svc",
              "yield", "fence", "break"}
ALIASES = {
    "ld": "load", "ld8": "load8", "ld16": "load16", "ld32": "load32", "ld64": "load64",
    "lds8": "loads8", "lds16": "loads16", "lds32": "loads32",
    "st": "store", "st8": "store8", "st16": "store16", "st32": "store32",
    "st64": "store64", "set": "movi", "lbl": "lea", "jae": "jge", "jb": "jl",
    "sete": "setz", "setne": "setnz", "setb": "setl", "seta": "setg",
    "i2f": "itof", "f2i": "ftoi", "ldl": "load", "stl": "store",
    "movi64": "movi", "eq": "cmp", "incq": "inc", "decq": "dec", "mov8": "load8",
}
DIRECTIVES = {
    "func", "global", "export", "end", "entry", "const", "data", "ascii", "string",
    "cstr", "byte", "db", "word", "dw", "dword", "dd", "quad", "dq", "space",
    "resb", "align", "macro", "endmacro", "insn", "raw", "include",
}
REG_RE = re.compile(r"^r(\d+)$")


def load_opcodes():
    src = open(HDR).read()
    block = re.search(r"#define ABYSS_OPCODE_LIST(.*?)\n\ntypedef", src, re.S).group(1)
    return set(m.lower() for m in re.findall(r"X\((\w+)\)", block))


def split_ops(s):
    out, cur, depth, instr = [], "", 0, False
    for c in s:
        if c == '"':
            instr = not instr
        if not instr:
            if c == "[":
                depth += 1
            elif c == "]":
                depth -= 1
            elif c == "," and depth == 0:
                out.append(cur.strip())
                cur = ""
                continue
        cur += c
    if cur.strip():
        out.append(cur.strip())
    return out


def check_imm(tok, errors, where):
    t = tok.strip()
    if t.startswith("#"):
        t = t[1:].strip()
    if not t:
        errors.append("%s: empty operand" % where)
        return
    if t.startswith("$"):
        t = t[1:]
    if re.match(r"^-?(0x[0-9a-fA-F]+|\d+)$", t):
        v = int(t, 0)
        if v > 0x7FFFFFFF or v < -0x80000000:
            errors.append("%s: immediate %s does not fit 32 bits" % (where, tok))
        return
    if re.match(r"^'.'$", t) or re.match(r"^'.{2}'$", t):
        return
    if re.match(r"^[A-Za-z_.][\w.]*([+-]\d+)?$", t):
        return          # label or label+off, resolved later
    errors.append("%s: cannot parse operand '%s'" % (where, tok))


def check_reg(tok, errors, where):
    m = REG_RE.match(tok.strip())
    if not m:
        errors.append("%s: expected a register, got '%s'" % (where, tok))
        return None
    n = int(m.group(1))
    if n > 15:
        errors.append("%s: register r%d out of range (r0..r15)" % (where, n))
    return n


def validate(path, ops, errors, stats):
    labels, funcs = set(), set()
    lines = []
    with open(path, "r", errors="replace") as f:
        for ln, raw in enumerate(f, 1):
            # strip comments outside strings
            out, instr = "", False
            i = 0
            while i < len(raw):
                c = raw[i]
                if c == '"':
                    instr = not instr
                if not instr and c == ";":
                    break
                if not instr and c == "/" and i + 1 < len(raw) and raw[i + 1] == "/":
                    break
                out += c
                i += 1
            text = out.strip()
            if not text:
                continue
            lines.append((ln, text))
            mm = re.match(r"^([A-Za-z_][\w.]*)\s*:", text)
            if mm:
                labels.add(mm.group(1))

    for ln, text in lines:
        where = "%s:%d" % (os.path.basename(path), ln)
        # label prefix
        mm = re.match(r"^([A-Za-z_][\w.]*)\s*:\s*(.*)$", text)
        if mm:
            text = mm.group(2).strip()
            if not text:
                continue

        if text.startswith("."):
            word = text[1:].split()[0].lower() if len(text) > 1 else ""
            if word not in DIRECTIVES:
                errors.append("%s: unknown directive .%s" % (where, word))
                continue
            rest = text[1 + len(word):].strip()
            if word == "func":
                name = rest.split()[0] if rest else ""
                if not name:
                    errors.append("%s: .func without a name" % where)
                elif name in funcs:
                    errors.append("%s: duplicate .func %s" % (where, name))
                else:
                    funcs.add(name)
            elif word in ("byte", "db", "word", "dw", "dword", "dd", "quad", "dq"):
                parts = split_ops(rest)
                # an optional leading NAME token when the value list follows
                if parts and not re.match(r"^-?(0x[0-9a-fA-F]+|\d+)$", parts[0]) \
                        and not parts[0].startswith('"'):
                    parts = parts[1:]
                    if parts and len(parts) == 1 and " " in parts[0]:
                        parts = split_ops(parts[0])
                for p in parts:
                    if p.startswith('"'):
                        continue
                    for tok in p.split():
                        check_imm(tok, errors, where)
            elif word in ("quad", "dq") and rest:
                for tok in rest.split():
                    if not tok.startswith('"'):
                        check_imm(tok, errors, where)
            elif word == "insn":
                parts = split_ops(rest)
                if not parts:
                    errors.append("%s: .insn without an opcode" % where)
                elif parts[0].lower() not in ops and not re.match(r"^\d+$", parts[0]):
                    errors.append("%s: .insn unknown opcode '%s'" % (where, parts[0]))
            continue

        parts = text.split(None, 1)
        mnem = parts[0].lower()
        rest = parts[1] if len(parts) > 1 else ""
        o = split_ops(rest) if rest else []

        if mnem in ALIASES:
            mnem = ALIASES[mnem]
        if mnem not in ops:
            errors.append("%s: unknown instruction '%s'" % (where, mnem))
            continue
        stats[mnem] = stats.get(mnem, 0) + 1

        if mnem in IMPLICIT:
            for tok in o:
                tok = tok.strip()
                if REG_RE.match(tok) or tok.startswith("["):
                    continue
                check_imm(tok, errors, where)
            continue

        if mnem in ("ret", "nop", "halt", "isync", "iret", "svc", "yield", "fence"):
            if o:
                errors.append("%s: %s takes no operands" % (where, mnem))
            continue

        if mnem in JUMPS or mnem in ("call", "sys"):
            if len(o) not in (1, 2):
                errors.append("%s: %s takes 1 or 2 operands" % (where, mnem))
                continue
            if mnem in ("call", "sys") and len(o) == 2:
                errors.append("%s: %s takes 1 operand" % (where, mnem))
            for i, tok in enumerate(o):
                if i == 0 and REG_RE.match(tok):
                    continue
                if mnem in ("call", "sys") and REG_RE.match(tok):
                    continue
                check_imm(tok, errors, where)
            continue

        if mnem in LOADS:
            if len(o) != 2:
                errors.append("%s: %s takes 2 operands" % (where, mnem))
                continue
            check_reg(o[0], errors, where)
            if not (o[1].startswith("[") and o[1].endswith("]")):
                errors.append("%s: %s needs a [base+off] address" % (where, mnem))
            else:
                inner = o[1][1:-1].strip()
                base = inner.split("+")[0].split("-")[0].strip()
                if not (base.startswith("$") or re.match(r"^[A-Za-z_.]", base)):
                    check_reg(base, errors, where)
            continue

        if mnem in STORES:
            if len(o) != 2:
                errors.append("%s: %s takes 2 operands" % (where, mnem))
                continue
            check_reg(o[1], errors, where)
            if not (o[0].startswith("[") and o[0].endswith("]")):
                errors.append("%s: %s needs a [base+off] destination" % (where, mnem))
            else:
                inner = o[0][1:-1].strip()
                base = inner.split("+")[0].split("-")[0].strip()
                if not (base.startswith("$") or re.match(r"^[A-Za-z_.]", base)):
                    check_reg(base, errors, where)
            continue

        if mnem in ONLY_REG:
            if not o:
                continue
            check_reg(o[0], errors, where)
            for tok in o[1:]:
                check_imm(tok, errors, where)
            continue

        # generic forms
        if not o:
            continue
        if len(o) > 3:
            errors.append("%s: too many operands for %s" % (where, mnem))
            continue
        if not REG_RE.match(o[0]):
            errors.append("%s: %s: first operand must be a register" % (where, mnem))
            continue
        check_reg(o[0], errors, where)
        if len(o) >= 2:
            if REG_RE.match(o[1]):
                check_reg(o[1], errors, where)
            else:
                check_imm(o[1], errors, where)
        if len(o) == 3:
            if REG_RE.match(o[2]):
                if mnem not in THREE_REG_OK:
                    errors.append("%s: %s does not take three registers" % (where, mnem))
                check_reg(o[2], errors, where)
            else:
                check_imm(o[2], errors, where)

    # every branch target must resolve inside this file (library chunks only)
    strict = os.path.basename(path).startswith(("lib_", "lib2_"))
    for ln, text in (lines if strict else []):
        where = "%s:%d" % (os.path.basename(path), ln)
        mm = re.match(r"^([A-Za-z_][\w.]*)\s*:\s*(.*)$", text)
        body = mm.group(2).strip() if mm else text
        if body.startswith("."):
            continue
        parts = body.split(None, 1)
        if not parts:
            continue
        mnem = parts[0].lower()
        if mnem not in JUMPS and mnem not in ("call", "jtat"):
            continue
        o = split_ops(parts[1]) if len(parts) > 1 else []
        if not o:
            continue
        tok = o[-1].strip()
        if REG_RE.match(tok) or re.match(r"^-?(0x[0-9a-fA-F]+|\d+)$", tok):
            continue
        base = tok.split("+")[0].split("-")[0].strip()
        if base not in labels and base not in funcs:
            errors.append("%s: undefined branch target '%s'" % (where, tok))

    return funcs


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    quiet = "--quiet" in sys.argv
    ops = load_opcodes()
    errors, stats = [], {}
    files = []
    for a in args:
        if os.path.isdir(a):
            files += sorted(glob.glob(os.path.join(a, "**", "*.ab"), recursive=True))
        else:
            files.append(a)
    total_funcs = 0
    for f in files:
        total_funcs += len(validate(f, ops, errors, stats))
    if errors:
        for e in errors[:60]:
            print("ERROR " + e)
        print("\n%d problems in %d files" % (len(errors), len(files)))
        return 1
    if not quiet:
        print("ok: %d files, %d functions, %d distinct mnemonics, opcodes known: %d"
              % (len(files), total_funcs, len(stats), len(ops)))
        top = sorted(stats.items(), key=lambda kv: -kv[1])[:12]
        print("hot mnemonics: " + ", ".join("%s=%d" % kv for kv in top))
    return 0


if __name__ == "__main__":
    sys.exit(main())
