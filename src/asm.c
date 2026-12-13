#define _GNU_SOURCE
/* asm.c — ABYSS assembler, macro processor and disassembler */
#include "abyss.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>

#define MAXLINE 1024
#define MAXOPS  4

typedef struct { char *name; int64_t val; int defined; int is_code; } Sym;

typedef struct {
    Sym     *syms;
    int      nsyms, capsyms;
    char   **lines;
    int      nlines, caplines;
    uint32_t code_base;
    uint32_t data_base;
    uint32_t code_off;      /* running offset while assembling */
    uint32_t data_off;
    uint32_t code_cap;
    uint32_t data_cap;
    uint8_t *code;
    uint8_t *data;
    const AbyssImage *lib;
    char    *err;
    size_t   errsz;
    int      failed;
    int      lineno;
    const char *curfile;
    int      macro_depth;
    int      dry;          /* pass 1: encode for size only, emit nothing */
    uint32_t uid;
} Asm;

static void fail(Asm *A, const char *fmt, ...) {
    if (A->failed) return;
    va_list ap; va_start(ap, fmt);
    char buf[512];
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    snprintf(A->err, A->errsz, "%s:%d: %s", A->curfile, A->lineno, buf);
    A->failed = 1;
}

/* ---------------------------------------------------------------- symbols */
static Sym *sym_find(Asm *A, const char *name) {
    for (int i = A->nsyms - 1; i >= 0; i--)
        if (!strcmp(A->syms[i].name, name)) return &A->syms[i];
    return NULL;
}

static Sym *sym_add(Asm *A, const char *name, int64_t val, int defined, int is_code) {
    if (A->nsyms == A->capsyms) {
        A->capsyms = A->capsyms ? A->capsyms * 2 : 256;
        A->syms = (Sym *)realloc(A->syms, (size_t)A->capsyms * sizeof(Sym));
    }
    Sym *s = &A->syms[A->nsyms++];
    s->name = strdup(name);
    s->val = val; s->defined = defined; s->is_code = is_code;
    return s;
}

static void sym_redefine(Asm *A, const char *name, int64_t val, int is_code) {
    Sym *s = sym_find(A, name);
    if (s) { s->val = val; s->defined = 1; s->is_code = is_code; }
    else sym_add(A, name, val, 1, is_code);
}

/* --------------------------------------------------------------- utility */
static char emptybuf[1] = {0};

static char *trim(char *s) {
    while (*s && (unsigned char)*s <= ' ') s++;
    char *e = s + strlen(s);
    while (e > s && (unsigned char)e[-1] <= ' ') *--e = 0;
    return s;
}

static void lower(char *s) { for (; *s; s++) *s = (char)tolower((unsigned char)*s); }

static int split_ops(Asm *A, char *s, char *ops[], int max) {
    (void)A;
    int n = 0, depth = 0, instr = 0;
    char *p = s;
    char *start = s;
    for (;; p++) {
        char c = *p;
        if (c == '"') instr ^= 1;
        if (!instr) {
            if (c == '[') depth++;
            else if (c == ']') depth--;
            else if ((c == ',' && depth == 0) || c == 0) {
                char save = c; *p = 0;
                char *t = trim(start);
                if (n < max && *t) ops[n++] = t;
                if (!save) break;
                start = p + 1;
            }
        }
        if (!c) break;
    }
    return n;
}

/* ------------------------------------------------------------ line buffer */
static void push_line(Asm *A, const char *s) {
    if (A->nlines == A->caplines) {
        A->caplines = A->caplines ? A->caplines * 2 : 1024;
        A->lines = (char **)realloc(A->lines, (size_t)A->caplines * sizeof(char *));
    }
    A->lines[A->nlines++] = strdup(s);
}

/* ---------------------------------------------------------- macro expand */
typedef struct { char *name; char *params[8]; int nparams; char **body; int nbody; } Macro;

static Macro *macros; static int nmacros;

static Macro *macro_find(const char *n) {
    for (int i = nmacros - 1; i >= 0; i--) if (!strcmp(macros[i].name, n)) return &macros[i];
    return NULL;
}

/* substitute %1..%8 and %%uid inside one macro line */
static void subst(char *out, size_t cap, const char *in, char **params, int np, unsigned uid) {
    size_t o = 0;
    for (size_t i = 0; in[i] && o + 1 < cap; ) {
        if (in[i] == '%' && in[i + 1] == '%' ) {
            o += (size_t)snprintf(out + o, cap - o, "__m%u", uid);
            i += 2;
        } else if (in[i] == '%' && in[i + 1] >= '0' && in[i + 1] <= '9') {
            int k = in[i + 1] - '0';
            const char *rep = (k == 0) ? "" : (k <= np ? params[k - 1] : "");
            o += (size_t)snprintf(out + o, cap - o, "%s", rep);
            i += 2;
        } else out[o++] = in[i++];
    }
    out[o] = 0;
}

/* ------------------------------------------------------------- expressions
 * immediates: 123 | -5 | 0x1f | 'c' | label | label+8 | label-4 | . | $label */
static int64_t parse_imm(Asm *A, const char *s, int pass);

static int64_t resolve_label(Asm *A, const char *name, int pass) {
    char buf[256];
    snprintf(buf, sizeof buf, "%s", name);
    char *p = buf;
    /* strip leading $ */
    if (*p == '$') p++;
    /* allow label+off / label-off */
    char *cut = NULL;
    for (char *q = p + 1; *q; q++) if (*q == '+' || *q == '-') { cut = q; break; }
    int64_t add = 0;
    if (cut) {
        char save = *cut; *cut = 0;
        add = parse_imm(A, cut + 1, pass);
        if (save == '-') add = -add;
    }
    Sym *s = sym_find(A, p);
    if (!s) {
        if (pass == 2) fail(A, "undefined symbol '%s'", p);
        return 0;
    }
    if (!s->defined && pass == 2) { fail(A, "undefined symbol '%s'", p); return 0; }
    return s->val + add;
}

static int64_t parse_imm(Asm *A, const char *s, int pass) {
    char buf[256];
    snprintf(buf, sizeof buf, "%s", s);
    char *p = trim(buf);
    if (*p == '#') p = trim(p + 1);
    if (*p == 0) { fail(A, "empty immediate"); return 0; }
    if (*p == '\'') {
        if (p[1] && p[2] == '\'') {
            char c = p[1];
            if (c == '\\' && p[2] != '\'') {
                switch (p[1]) {
                case 'n': return '\n';
                case 't': return '\t';
                case 'r': return '\r';
                case '0': return 0;
                case '\\': return '\\';
                default: break;
                }
            }
            return (unsigned char)c;
        }
    }
    if (isdigit((unsigned char)*p) || ((*p == '-' || *p == '+') && isdigit((unsigned char)p[1]))) {
        if ((p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) ||
            ((p[0] == '+' || p[0] == '-') && 0))
            return (int64_t)strtoull(p, NULL, 0);   /* full 64-bit hex literals */
        return (int64_t)strtoll(p, NULL, 0);
    }
    return resolve_label(A, p, pass);
}

/* --------------------------------------------------------------- operands */
static int is_reg(const char *s) {
    if ((s[0] == 'r' || s[0] == 'R') && isdigit((unsigned char)s[1])) {
        int n = atoi(s + 1);
        return n >= 0 && n < ABYSS_NREG;
    }
    return 0;
}
static int regno(const char *s) { return atoi(s + 1); }

/* parse "[rB + imm]" / "[rB]" / "[rB - imm]" -> returns base reg, sets *off */
static int parse_mem(Asm *A, const char *s, int pass, int *off) {
    char buf[256];
    snprintf(buf, sizeof buf, "%s", s);
    char *p = trim(buf);
    if (*p != '[') { fail(A, "expected memory operand, got '%s'", s); return -1; }
    p++;
    char *close = strchr(p, ']');
    if (close) *close = 0;
    char *t = trim(p);
    char *sep = NULL;
    for (char *q = t + 1; *q; q++) if (*q == '+' || *q == '-') { sep = q; break; }
    if (sep) {
        char save = *sep; *sep = 0;
        char *base = trim(t);
        if (!is_reg(base)) { fail(A, "bad memory base '%s'", base); return -1; }
        int64_t v = parse_imm(A, sep + 1, pass);
        *off = (int)(save == '-' ? -v : v);
        return regno(base);
    }
    if (!is_reg(t)) { fail(A, "bad memory base '%s'", t); return -1; }
    *off = 0;
    return regno(t);
}

/* ------------------------------------------------------------- emit insn */
static void emit(Asm *A, uint16_t op, uint8_t a, uint8_t b, int32_t imm) {
    if (A->dry) { A->code_off += ABYSS_INSN_SIZE; return; }
    if (A->code_off + ABYSS_INSN_SIZE > A->code_cap) {
        uint32_t nc = A->code_cap ? A->code_cap * 2 : 8192;
        while (nc < A->code_off + ABYSS_INSN_SIZE) nc *= 2;
        A->code = (uint8_t *)realloc(A->code, nc);
        memset(A->code + A->code_cap, 0, nc - A->code_cap);
        A->code_cap = nc;
    }
    uint8_t *p = A->code + A->code_off;
    memcpy(p, &op, 2); p[2] = a; p[3] = b; memcpy(p + 4, &imm, 4);
    A->code_off += ABYSS_INSN_SIZE;
}

/* mnemonic -> opcode (sugar names resolved before this is consulted) */
static int opcode_by_name(const char *m) {
    for (int i = 0; i < OP_COUNT; i++) {
        const char *n = abyss_opname[i];
        size_t k = 0;
        while (n[k] && tolower((unsigned char)n[k]) == m[k]) k++;
        if (!n[k] && !m[k]) return i;
    }
    return -1;
}

static int has_imm_variant(int op) {
    switch (op) {
    case OP_ADD: return OP_ADDQ;
    case OP_SUB: return OP_SUBQ;
    case OP_MUL: return OP_MULQ;
    case OP_AND: return OP_ANDQ;
    case OP_OR:  return OP_ORQ;
    case OP_XOR: return OP_XORQ;
    case OP_SHL: return OP_SHLQ;
    case OP_SHR: return OP_SHRQ;
    case OP_SAR: return OP_SARQ;
    case OP_ROL: return OP_ROLQ;
    case OP_ROR: return OP_RORQ;
    case OP_CMP: return OP_CMPQ;
    case OP_MIN: return OP_MINQ;
    case OP_MAX: return OP_MAXQ;
    default: return -1;
    }
}

/* implicit-register opcodes (operate on r0/r1/r2 directly) */
static int implicit_op(int op) {
    switch (op) {
    case OP_MEMCPY: case OP_MEMSET: case OP_MEMMOVE: case OP_MEMCMP:
    case OP_MEMSWAP: case OP_MEMREV: case OP_STRLEN: case OP_STRCMP:
    case OP_STRCMPN: case OP_STRCPY: case OP_STRCPYN: case OP_STRCAT:
    case OP_STRCHR: case OP_STRRCHR: case OP_STRSTR: case OP_STRLWR:
    case OP_STRUPR: case OP_ATOI: case OP_ITOA: case OP_HEAPINFO:
        return 1;
    default: return 0;
    }
}

static int implicit_has_result(int op) {
    switch (op) {
    case OP_STRLEN: case OP_STRCMP: case OP_STRCMPN: case OP_STRCPY:
    case OP_STRCPYN: case OP_STRCAT: case OP_STRCHR: case OP_STRRCHR:
    case OP_STRSTR: case OP_ATOI: case OP_ITOA: case OP_MEMCMP:
        return 1;
    default: return 0;
    }
}


/* encode a load/store whose memory operand may be
 *   [rB]  [rB+imm]  [rB-rX]  [imm]  [absolute+imm]
 * Index-register forms are lowered onto r15, which is parked on the stack. */
static int encode_mem(Asm *A, int op, uint8_t reg, const char *mstr, int pass, int is_store) {
    (void)is_store;
    char buf[256];
    snprintf(buf, sizeof buf, "%s", mstr);
    char *p = trim(buf);
    if (*p != '[') { fail(A, "expected memory operand, got '%s'", mstr); return -1; }
    char *inner = p + 1;
    char *close = strchr(inner, ']');
    if (close) *close = 0;
    char *t = trim(inner);

    char *sep = NULL;
    for (char *q = t + 1; *q; q++)
        if (*q == '+' || *q == '-') { sep = q; break; }

    char *left = t;
    char sign = '+';
    char *right = NULL;
    if (sep) {
        sign = *sep;
        *sep = 0;
        left = trim(t);
        right = trim(sep + 1);
    }

    int lreg = is_reg(left) ? regno(left) : -1;
    int rreg = (right && is_reg(right)) ? regno(right) : -1;

    if (rreg >= 0) {                       /* base +/- index */
        emit(A, OP_PUSH, 15, 0, 0);
        if (lreg >= 0) emit(A, OP_MOV, 15, (uint8_t)lreg, 0);
        else emit(A, OP_MOVI, 15, 0, (int32_t)parse_imm(A, left, pass));
        emit(A, (uint16_t)(sign == '-' ? OP_SUB : OP_ADD), 15, (uint8_t)rreg, 0);
        emit(A, (uint16_t)op, reg, 15, 0);
        emit(A, OP_POP, 15, 0, 0);
        return 0;
    }

    if (lreg >= 0) {                       /* base + immediate offset */
        int32_t off = right ? (int32_t)parse_imm(A, right, pass) : 0;
        if (right && sign == '-') off = -off;
        emit(A, (uint16_t)op, reg, (uint8_t)lreg, off);
        return 0;
    }

    /* absolute address */
    int64_t addr = parse_imm(A, left, pass);
    if (right) {
        int64_t off2 = parse_imm(A, right, pass);
        addr += (sign == '-') ? -off2 : off2;
    }
    emit(A, OP_PUSH, 15, 0, 0);
    emit(A, OP_MOVI, 15, 0, (int32_t)addr);
    emit(A, (uint16_t)op, reg, 15, 0);
    emit(A, OP_POP, 15, 0, 0);
    return 0;
}

/* returns 1 if the mnemonic was handled, 0 otherwise */
static int encode(Asm *A, const char *mnem, char *ops[], int nops, int pass) {
    char m[64];
    snprintf(m, sizeof m, "%s", mnem);
    lower(m);

    /* mnemonic aliases */
    static const struct { const char *alias, *real; } aliases[] = {
        {"sete", "setz"}, {"setne", "setnz"}, {"setb", "setl"}, {"seta", "setg"},
        {"i2f", "itof"}, {"f2i", "ftoi"}, {"ldl", "ld"}, {"stl", "st"},
        {"movi64", "movi"}, {"eq", "cmp"}, {"incq", "inc"}, {"decq", "dec"},
        {NULL, NULL}
    };
    for (int i = 0; aliases[i].alias; i++)
        if (!strcmp(m, aliases[i].alias)) { snprintf(m, sizeof m, "%s", aliases[i].real); break; }

    /* ---- memory ops ---- */
    struct { const char *n; int op; } loads[] = {
        {"ld", OP_LOAD}, {"load", OP_LOAD}, {"ld64", OP_LOAD64},
        {"ld32", OP_LOAD32}, {"ld16", OP_LOAD16}, {"ld8", OP_LOAD8},
        {"lds8", OP_LOADS8}, {"lds16", OP_LOADS16}, {"lds32", OP_LOADS32},
        {"mov8", OP_LOAD8}, {NULL, 0}
    };
    for (int i = 0; loads[i].n; i++) {
        if (!strcmp(m, loads[i].n)) {
            if (nops != 2) { fail(A, "%s needs 2 operands", m); return 1; }
            if (!is_reg(ops[0])) { fail(A, "%s: destination must be a register", m); return 1; }
            if (encode_mem(A, loads[i].op, (uint8_t)regno(ops[0]), ops[1], pass, 0) < 0) return 1;
            return 1;
        }
    }
    struct { const char *n; int op; } stores[] = {
        {"st", OP_STORE}, {"store", OP_STORE}, {"st64", OP_STORE64},
        {"st32", OP_STORE32}, {"st16", OP_STORE16}, {"st8", OP_STORE8},
        {NULL, 0}
    };
    for (int i = 0; stores[i].n; i++) {
        if (!strcmp(m, stores[i].n)) {
            if (nops != 2) { fail(A, "%s needs 2 operands", m); return 1; }
            if (!is_reg(ops[1])) { fail(A, "%s: source must be a register", m); return 1; }
            if (encode_mem(A, stores[i].op, (uint8_t)regno(ops[1]), ops[0], pass, 1) < 0) return 1;
            return 1;
        }
    }

    /* ---- mov family ---- */
    if (!strcmp(m, "mov") || !strcmp(m, "movq") || !strcmp(m, "movi") ||
        !strcmp(m, "set")) {
        if (nops != 2) { fail(A, "%s needs 2 operands", m); return 1; }
        if (!is_reg(ops[0])) { fail(A, "%s: destination must be a register", m); return 1; }
        uint8_t a = (uint8_t)regno(ops[0]);
        if (is_reg(ops[1])) {
            emit(A, (uint16_t)(!strcmp(m, "movq") ? OP_MOVQ : OP_MOV), a,
                 (uint8_t)regno(ops[1]), 0);
        } else if (ops[1][0] == '[') {
            if (encode_mem(A, OP_LOAD, a, ops[1], pass, 0) < 0) return 1;
        } else {
            int64_t v = parse_imm(A, ops[1], pass);
            if (!strcmp(m, "movq") && (v > INT32_MAX || v < INT32_MIN)) {
                fail(A, "movq immediate out of 32-bit range; use two movi or a .quad");
                return 1;
            }
            emit(A, OP_MOVI, a, 0, (int32_t)v);
        }
        return 1;
    }

    if (!strcmp(m, "lea") || !strcmp(m, "lbl")) {
        if (nops != 2) { fail(A, "lea needs 2 operands"); return 1; }
        int64_t v = parse_imm(A, ops[1], pass);
        emit(A, OP_MOVI, (uint8_t)regno(ops[0]), 0, (int32_t)v);
        return 1;
    }

    /* ---- jumps ---- */
    struct { const char *n; int op; } jumps[] = {
        {"jmp", OP_JMP}, {"jz", OP_JZ}, {"jnz", OP_JNZ}, {"jl", OP_JL},
        {"jle", OP_JLE}, {"jg", OP_JG}, {"jge", OP_JGE}, {"je", OP_JE},
        {"jne", OP_JNE}, {"jae", OP_JGE}, {"jb", OP_JL}, {NULL, 0}
    };
    for (int i = 0; jumps[i].n; i++) {
        if (!strcmp(m, jumps[i].n)) {
            uint8_t a = 0; int32_t target = 0;
            if (!strcmp(m, "jmp")) {
                if (nops == 1 && is_reg(ops[0])) {
                    emit(A, OP_JMPR, (uint8_t)regno(ops[0]), 0, 0); return 1;
                }
                if (nops != 1) { fail(A, "jmp needs a label"); return 1; }
                target = (int32_t)parse_imm(A, ops[0], pass);
            } else {
                if (nops == 2) {
                    if (!is_reg(ops[0])) { fail(A, "%s: first operand must be a register", m); return 1; }
                    a = (uint8_t)regno(ops[0]);
                    target = (int32_t)parse_imm(A, ops[1], pass);
                } else if (nops == 1) {
                    target = (int32_t)parse_imm(A, ops[0], pass);
                } else { fail(A, "%s needs (label) or (reg, label)", m); return 1; }
            }
            emit(A, (uint16_t)jumps[i].op, a, 0, target);
            return 1;
        }
    }

    if (!strcmp(m, "call")) {
        if (nops != 1) { fail(A, "call needs a target"); return 1; }
        if (is_reg(ops[0])) { emit(A, OP_CALLR, (uint8_t)regno(ops[0]), 0, 0); return 1; }
        emit(A, OP_CALL, 0, 0, (int32_t)parse_imm(A, ops[0], pass));
        return 1;
    }

    if (!strcmp(m, "sys")) {
        if (nops != 1) { fail(A, "sys needs a number"); return 1; }
        if (is_reg(ops[0])) emit(A, OP_SYS, (uint8_t)regno(ops[0]), 0, -1);
        else emit(A, OP_SYS, 0, 0, (int32_t)parse_imm(A, ops[0], pass));
        return 1;
    }

    /* ---- generic opcode lookup ---- */
    int op = opcode_by_name(m);
    if (op < 0) return 0;

    if (implicit_op(op)) {
        static const uint8_t map[3] = {0, 1, 2};
        int n = nops > 3 ? 3 : nops;
        int regs[3]; int nr = 0;
        for (int i = 0; i < n; i++) {
            if (is_reg(ops[i])) {
                if (regno(ops[i]) != map[i])
                    emit(A, OP_MOV, map[i], (uint8_t)regno(ops[i]), 0);
                regs[nr++] = regno(ops[i]);
            } else {
                int64_t v = parse_imm(A, ops[i], pass);
                emit(A, OP_MOVI, map[i], 0, (int32_t)v);
            }
        }
        emit(A, (uint16_t)op, 0, 0, 0);
        if (nr > 0 && implicit_has_result(op)) {
            if (regs[0] != 0) emit(A, OP_MOV, (uint8_t)regs[0], 0, 0);
        }
        return 1;
    }

    switch (nops) {
    case 0: emit(A, (uint16_t)op, 0, 0, 0); return 1;
    case 1: {
        if (is_reg(ops[0])) emit(A, (uint16_t)op, (uint8_t)regno(ops[0]), 0, 0);
        else emit(A, (uint16_t)op, 0, 0, (int32_t)parse_imm(A, ops[0], pass));
        return 1;
    }
    case 2: {
        if (!is_reg(ops[0])) { fail(A, "%s: first operand must be a register", m); return 1; }
        uint8_t a = (uint8_t)regno(ops[0]);
        if (is_reg(ops[1])) {
            emit(A, (uint16_t)op, a, (uint8_t)regno(ops[1]), 0);
        } else {
            int q = has_imm_variant(op);
            int64_t v = parse_imm(A, ops[1], pass);
            if (q >= 0) emit(A, (uint16_t)q, a, 0, (int32_t)v);
            else emit(A, (uint16_t)op, a, 0, (int32_t)v);
        }
        return 1;
    }
    case 3: {
        if (!is_reg(ops[0])) { fail(A, "%s: first operand must be a register", m); return 1; }
        uint8_t a = (uint8_t)regno(ops[0]);
        if (!is_reg(ops[1])) { fail(A, "%s: second operand must be a register", m); return 1; }
        uint8_t b = (uint8_t)regno(ops[1]);
        if (is_reg(ops[2])) {
            /* three-address form: dst, src1, src2  ->  mov dst,src1 ; op dst,src2 */
            switch (op) {
            case OP_ADD: case OP_SUB: case OP_MUL: case OP_AND: case OP_OR:
            case OP_XOR: case OP_SHL: case OP_SHR: case OP_SAR: case OP_MIN:
            case OP_MAX: case OP_CMP: case OP_MOV:
                break;
            default:
                fail(A, "%s does not take three registers", m);
                return 1;
            }
            uint8_t c = (uint8_t)regno(ops[2]);
            int commutative = (op == OP_ADD || op == OP_MUL || op == OP_AND ||
                               op == OP_OR  || op == OP_XOR || op == OP_MIN ||
                               op == OP_MAX || op == OP_CMP);
            if (a == c) {
                if (commutative) { emit(A, (uint16_t)op, a, b, 0); return 1; }
                emit(A, OP_PUSH, 15, 0, 0);      /* dst == src2, need a temp */
                emit(A, OP_MOV, 15, c, 0);
                emit(A, OP_MOV, a, b, 0);
                emit(A, (uint16_t)op, a, 15, 0);
                emit(A, OP_POP, 15, 0, 0);
                return 1;
            }
            if (a == b) { emit(A, (uint16_t)op, a, c, 0); return 1; }
            emit(A, OP_MOV, a, b, 0);
            emit(A, (uint16_t)op, a, c, 0);
            return 1;
        }
        int64_t v = parse_imm(A, ops[2], pass);
        emit(A, (uint16_t)op, a, b, (int32_t)v);
        return 1;
    }
    default:
        fail(A, "too many operands for %s", m);
        return 1;
    }
}

/* ------------------------------------------------------------ .data bytes */
static void data_need(Asm *A, uint32_t n) {
    if (A->data_off + n > A->data_cap) {
        uint32_t nc = A->data_cap ? A->data_cap * 2 : 4096;
        while (nc < A->data_off + n) nc *= 2;
        A->data = (uint8_t *)realloc(A->data, nc);
        memset(A->data + A->data_cap, 0, nc - A->data_cap);
        A->data_cap = nc;
    }
}

static void data_bytes(Asm *A, const void *p, uint32_t n) {
    data_need(A, n);
    memcpy(A->data + A->data_off, p, n);
    A->data_off += n;
}

static void data_align(Asm *A, uint32_t n) {
    if (!n) return;
    uint32_t pad = (n - (A->data_off % n)) % n;
    if (pad) { data_need(A, pad); memset(A->data + A->data_off, 0, pad); A->data_off += pad; }
}

static int unescape_into(Asm *A, const char *s, uint8_t *out, size_t cap, size_t *outn) {
    size_t o = 0;
    if (*s != '"') { fail(A, "expected string literal"); return -1; }
    s++;
    while (*s && *s != '"') {
        char c = *s++;
        if (c == '\\' && *s) {
            char e = *s++;
            switch (e) {
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            case 'r': c = '\r'; break;
            case '0': c = 0; break;
            case '\\': c = '\\'; break;
            case '"': c = '"'; break;
            case 'x': {
                int v = 0;
                for (int i = 0; i < 2 && isxdigit((unsigned char)*s); i++) {
                    v = v * 16 + (isdigit((unsigned char)*s) ? *s - '0' :
                                  (tolower((unsigned char)*s) - 'a' + 10));
                    s++;
                }
                c = (char)v; break;
            }
            default: c = e; break;
            }
        }
        if (o + 1 < cap) out[o++] = (uint8_t)c;
    }
    out[o] = 0;
    *outn = o;
    return 0;
}

/* --------------------------------------------------------------- one line */
static void assemble_line(Asm *A, char *raw, int pass) {
    char copy[MAXLINE * 2];
    snprintf(copy, sizeof copy, "%s", raw);
    char *line = copy;
    /* strip comments */
    int instr = 0;
    for (char *p = line; *p; p++) {
        if (*p == '"') instr ^= 1;
        if (!instr && (*p == ';' || (*p == '/' && p[1] == '/'))) { *p = 0; break; }
    }
    line = trim(line);
    if (!*line) return;

    /* label: "name:" possibly followed by instruction */
    char *colon = strchr(line, ':');
    if (colon && (colon == line || isalnum((unsigned char)colon[-1]) || colon[-1] == '_')) {
        char *name = line;
        *colon = 0;
        name = trim(name);
        if (*name && !strchr(name, ' ')) {
            if (pass == 1) sym_add(A, name, (int64_t)(A->code_base + A->code_off), 1, 1);
            else if (!sym_find(A, name)) sym_add(A, name, (int64_t)(A->code_base + A->code_off), 1, 1);
            line = trim(colon + 1);
            if (!*line) return;
        } else *colon = ':';
    }

    if (*line == '.') {
        char dir[64]; int k = 0;
        char *p = line + 1;
        while (*p && (isalnum((unsigned char)*p) || *p == '_') && k < 63) dir[k++] = *p++;
        dir[k] = 0;
        char *rest = trim(p);
        lower(dir);

        if (!strcmp(dir, "func") || !strcmp(dir, "global") || !strcmp(dir, "export")) {
            char name[128]; sscanf(rest, "%127s", name);
            if (pass == 1) sym_redefine(A, name, (int64_t)(A->code_base + A->code_off), 1);
            return;
        }
        if (!strcmp(dir, "end")) return;

        if (!strcmp(dir, "entry")) {
            char name[128]; sscanf(rest, "%127s", name);
            return;   /* resolved by the driver after pass 2 */
        }

        if (!strcmp(dir, "insn") || !strcmp(dir, "raw")) {
            /* .insn MNEMONIC|number [, a] [, b] [, imm]
             * The escape hatch: one 8-byte cell, whatever it encodes. */
            char *o[4] = {0};
            int n = split_ops(A, rest, o, 4);
            if (n < 1) { fail(A, ".insn needs an opcode"); return; }
            int op;
            char tmp[64];
            snprintf(tmp, sizeof tmp, "%s", o[0]);
            lower(tmp);
            if (isdigit((unsigned char)tmp[0]) || tmp[0] == '-')
                op = (int)parse_imm(A, tmp, pass);
            else {
                op = opcode_by_name(tmp);
                if (op < 0) { fail(A, ".insn: unknown instruction '%s'", tmp); return; }
            }
            if (op < 0 || op >= OP_COUNT) { fail(A, ".insn: opcode %d out of range", op); return; }
            int av = 0, bv = 0; int32_t iv = 0;
            if (n > 1) av = is_reg(o[1]) ? regno(o[1]) : (int)parse_imm(A, o[1], pass);
            if (n > 2) bv = is_reg(o[2]) ? regno(o[2]) : (int)parse_imm(A, o[2], pass);
            if (n > 3) iv = (int32_t)parse_imm(A, o[3], pass);
            if (av < 0 || av > 15 || bv < 0 || bv > 15) { fail(A, ".insn: register out of range"); return; }
            emit(A, (uint16_t)op, (uint8_t)av, (uint8_t)bv, iv);
            return;
        }

        if (!strcmp(dir, "const")) {
            char name[128]; char *q = rest;
            sscanf(q, "%127s", name);
            q = strchr(q, ' ');
            if (q) {
                int64_t v = parse_imm(A, trim(q), pass ? 2 : 1);
                if (pass == 1) sym_redefine(A, name, v, 0);
            }
            return;
        }

        if (!strcmp(dir, "data") || !strcmp(dir, "ascii") || !strcmp(dir, "string") ||
            !strcmp(dir, "cstr") || !strcmp(dir, "byte") || !strcmp(dir, "db") ||
            !strcmp(dir, "word") || !strcmp(dir, "dw") || !strcmp(dir, "dword") ||
            !strcmp(dir, "dd") || !strcmp(dir, "quad") || !strcmp(dir, "dq") ||
            !strcmp(dir, "space") || !strcmp(dir, "resb")) {
            char name[128] = {0};
            char *q = rest;
            int strdir = (!strcmp(dir, "data") || !strcmp(dir, "string") ||
                          !strcmp(dir, "cstr") || !strcmp(dir, "ascii"));
            if (*q != '"') {
                if (strdir) {
                    sscanf(q, "%127s", name);
                    char *sp = strchr(q, ' ');
                    q = sp ? trim(sp) : emptybuf;
                } else {
                    char *sp = strchr(q, ' ');
                    if (sp) { sscanf(q, "%127s", name); q = trim(sp); }
                    else name[0] = 0;     /* anonymous data: .quad 0x1234 */
                }
            }
            if (!strcmp(dir, "data") || !strcmp(dir, "string") || !strcmp(dir, "cstr")) {
                uint8_t buf[MAXLINE]; size_t n = 0;
                int bare = (*q == 0);
                if (*q == '"') { if (unescape_into(A, q, buf, sizeof buf, &n) < 0) return; }
                else { buf[0] = 0; n = 0; }
                if (*name) {
                    if (pass == 1) sym_redefine(A, name, (int64_t)(A->data_base + A->data_off), 0);
                    else {
                        Sym *s = sym_find(A, name);
                        if (!s) sym_add(A, name, (int64_t)(A->data_base + A->data_off), 1, 0);
                    }
                }
                if (bare) return;            /* ".data name" = label only */
                if (pass == 2) data_bytes(A, buf, (uint32_t)n + 1);
                else A->data_off += (uint32_t)n + 1;
                return;
            }
            if (!strcmp(dir, "ascii")) {
                uint8_t buf[MAXLINE]; size_t n = 0;
                if (unescape_into(A, q, buf, sizeof buf, &n) < 0) return;
                if (*name) {
                    if (pass == 1) sym_redefine(A, name, (int64_t)(A->data_base + A->data_off), 0);
                    else if (!sym_find(A, name))
                        sym_add(A, name, (int64_t)(A->data_base + A->data_off), 1, 0);
                }
                if (pass == 2) data_bytes(A, buf, (uint32_t)n);
                else A->data_off += (uint32_t)n;
                return;
            }
            if (!strcmp(dir, "space") || !strcmp(dir, "resb")) {
                int64_t n = parse_imm(A, q, pass);
                if (*name) {
                    if (pass == 1) sym_redefine(A, name, (int64_t)(A->data_base + A->data_off), 0);
                    else if (!sym_find(A, name))
                        sym_add(A, name, (int64_t)(A->data_base + A->data_off), 1, 0);
                }
                if (pass == 2) { data_need(A, (uint32_t)n); memset(A->data + A->data_off, 0, (size_t)n); }
                A->data_off += (uint32_t)n;
                return;
            }
            /* numeric lists */
            int width = 1;
            if (!strcmp(dir, "word") || !strcmp(dir, "dw")) width = 2;
            else if (!strcmp(dir, "dword") || !strcmp(dir, "dd")) width = 4;
            else if (!strcmp(dir, "quad") || !strcmp(dir, "dq")) width = 8;
            if (*name) {
                if (pass == 1) sym_redefine(A, name, (int64_t)(A->data_base + A->data_off), 0);
                else if (!sym_find(A, name))
                    sym_add(A, name, (int64_t)(A->data_base + A->data_off), 1, 0);
            }
            if (!*q) return;
            char *ops[256]; int nob = split_ops(A, q, ops, 256);
            for (int i = 0; i < nob; i++) {
                int64_t v = parse_imm(A, ops[i], pass);
                uint8_t tmp[8];
                memcpy(tmp, &v, 8);
                if (pass == 2) data_bytes(A, tmp, (uint32_t)width);
                else A->data_off += (uint32_t)width;
            }
            return;
        }

        if (!strcmp(dir, "align")) {
            int64_t n = parse_imm(A, rest, pass);
            data_align(A, (uint32_t)n);
            return;
        }
        fail(A, "unknown directive .%s", dir);
        return;
    }

    /* instruction */
    char mnem[64]; int k = 0;
    char *p = line;
    while (*p && !isspace((unsigned char)*p) && *p != ',' && k < 63) mnem[k++] = *p++;
    mnem[k] = 0;
    char *ops[MAXOPS];
    int nops = split_ops(A, trim(p), ops, MAXOPS);

    if (!encode(A, mnem, ops, nops, pass)) fail(A, "unknown instruction '%s'", mnem);
}

/* ---------------------------------------------------------- file loading  */
static int load_and_expand(Asm *A, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { snprintf(A->err, A->errsz, "cannot open %s", path); return -1; }
    A->curfile = path;

    char buf[MAXLINE];
    int lineno = 0;
    Macro *cur = NULL;

    while (fgets(buf, sizeof buf, f)) {
        lineno++;
        char *line = trim(buf);
        /* collect macro bodies first */
        if (cur) {
            char probe[MAXLINE];
            snprintf(probe, sizeof probe, "%s", line);
            char *q = probe;
            for (char *x = q; *x; x++) *x = (char)tolower((unsigned char)*x);
            if (!strncmp(q, ".endmacro", 9)) {
                macros = (Macro *)realloc(macros, (size_t)(nmacros + 1) * sizeof(Macro));
                cur = NULL;
                continue;
            }
            cur->body = (char **)realloc(cur->body, (size_t)(cur->nbody + 1) * sizeof(char *));
            cur->body[cur->nbody++] = strdup(line);
            continue;
        }
        if (!strncasecmp(line, ".macro", 6)) {
            char *p = trim(line + 6);
            char name[128]; sscanf(p, "%127s", name);
            p = strchr(p, ' ');
            macros = (Macro *)realloc(macros, (size_t)(nmacros + 1) * sizeof(Macro));
            Macro *m = &macros[nmacros++];
            memset(m, 0, sizeof *m);
            m->name = strdup(name);
            m->nparams = 0;
            if (p) {
                char *sv = NULL;
                for (char *t = strtok_r(trim(p), " ,", &sv); t && m->nparams < 8;
                     t = strtok_r(NULL, " ,", &sv))
                    m->params[m->nparams++] = strdup(t);
            }
            cur = m;
            continue;
        }
        push_line(A, line);
    }
    fclose(f);
    return 0;
}

/* output list used while expanding macros */
typedef struct { char **v; int n, cap; } OutList;

static void out_push(OutList *o, const char *s) {
    if (o->n == o->cap) {
        o->cap = o->cap ? o->cap * 2 : 1024;
        o->v = (char **)realloc(o->v, (size_t)o->cap * sizeof(char *));
    }
    o->v[o->n++] = strdup(s);
}

static void expand_into(Asm *A, Macro *m, char *line, OutList *o) {
    char *ops[MAXOPS];
    char *p = line;
    while (*p && !isspace((unsigned char)*p)) p++;
    int nops = split_ops(A, trim(p), ops, MAXOPS);
    unsigned uid = ++A->uid;
    for (int i = 0; i < m->nbody; i++) {
        char out[MAXLINE * 2];
        subst(out, sizeof out, m->body[i], ops, nops, uid);
        char *t = trim(out);
        if (!*t) continue;
        char nm[128]; int k = 0;
        char *q = t;
        while (*q && !isspace((unsigned char)*q) && k < 127) nm[k++] = *q++;
        nm[k] = 0;
        Macro *inner = (*nm && *nm != '.') ? macro_find(nm) : NULL;
        if (inner && A->macro_depth < 32) {
            A->macro_depth++;
            expand_into(A, inner, t, o);
            A->macro_depth--;
        } else {
            out_push(o, t);
        }
    }
}

/* ============================== DRIVER ================================= */
int abyss_assemble(const char *path, const AbyssImage *lib, AbyssImage *out,
                   char *err, size_t errsz, int verbose) {
    Asm A;
    memset(&A, 0, sizeof A);
    A.err = err; A.errsz = errsz; A.lib = lib;
    A.code_base = ABYSS_CODE_BASE + (lib ? ((lib->code_len + 7u) & ~7u) : 0);
    A.data_base = ABYSS_DATA_BASE + (lib ? ((lib->data_len + 7u) & ~7u) : 0);

    if (load_and_expand(&A, path) < 0) return -1;

    /* pre-define library symbols */
    if (lib) {
        for (uint32_t i = 0; i < lib->nsyms; i++)
            sym_add(&A, lib->names + lib->syms[i].name_off,
                    (int64_t)lib->syms[i].addr, 1, 1);
    }

    /* macro calls -> real lines (in place, preserving order) */
    OutList L; memset(&L, 0, sizeof L);
    for (int i = 0; i < A.nlines; i++) {
        char nm[128]; int k = 0;
        char *q = A.lines[i];
        while (*q && !isspace((unsigned char)*q) && *q != ',' && k < 127) nm[k++] = *q++;
        nm[k] = 0;
        Macro *m = (*nm && *nm != '.') ? macro_find(nm) : NULL;
        if (m) expand_into(&A, m, A.lines[i], &L);
        else out_push(&L, A.lines[i]);
    }
    char **final = L.v;
    int nfinal = L.n;

    /* pass 1 — real encoding, output discarded, sizes and symbols only */
    A.code_off = 0; A.data_off = 0; A.dry = 1;
    for (int i = 0; i < nfinal; i++) {
        A.lineno = i + 1;
        assemble_line(&A, final[i], 1);
        if (A.failed) return -1;
    }
    uint32_t code_len = A.code_off, data_len = A.data_off;
    A.dry = 0;

    /* pass 2 */
    A.code = (uint8_t *)calloc(1, code_len ? code_len : 1);
    A.code_cap = code_len ? code_len : 1;
    A.data = (uint8_t *)calloc(1, data_len ? data_len : 1);
    A.data_cap = data_len ? data_len : 1;
    A.code_off = 0; A.data_off = 0;
    for (int i = 0; i < nfinal; i++) {
        A.lineno = i + 1;
        assemble_line(&A, final[i], 2);
        if (A.failed) return -1;
    }

    /* determine entry: main, else first code symbol, else code base */
    out->code = A.code;  out->code_len = A.code_off;
    out->data = A.data;  out->data_len = A.data_off;
    Sym *main_sym = sym_find(&A, "main");
    if (main_sym && main_sym->defined) out->entry = (uint32_t)main_sym->val;
    else {
        uint32_t best = A.code_base;
        int found = 0;
        for (int i = 0; i < A.nsyms; i++)
            if (A.syms[i].is_code && A.syms[i].defined &&
                (uint32_t)A.syms[i].val < best + 0x100000u) { }
        for (int i = 0; i < A.nsyms; i++) {
            if (A.syms[i].is_code && A.syms[i].defined) {
                uint32_t v = (uint32_t)A.syms[i].val;
                if (!found || v < best) { best = v; found = 1; }
            }
        }
        out->entry = found ? best : A.code_base;
    }
    /* explicit .entry directive already stored as a symbol lookup */
    {
        FILE *f = fopen(path, "r");
        if (f) {
            char b[MAXLINE];
            while (fgets(b, sizeof b, f)) {
                char *t = trim(b);
                if (!strncasecmp(t, ".entry", 6)) {
                    char nm[128]; sscanf(trim(t + 6), "%127s", nm);
                    Sym *s = sym_find(&A, nm);
                    if (s && s->defined) out->entry = (uint32_t)s->val;
                }
            }
            fclose(f);
        }
    }

    /* exports: every defined code symbol + data symbol goes in the table */
    out->nsyms = (uint32_t)A.nsyms;
    out->syms = (AbyssSymRec *)calloc((size_t)A.nsyms ? (size_t)A.nsyms : 1, sizeof(AbyssSymRec));
    size_t namesz = 0;
    for (int i = 0; i < A.nsyms; i++) namesz += strlen(A.syms[i].name) + 1;
    out->names = (char *)calloc(namesz + 1, 1);
    out->names_len = (uint32_t)namesz;
    uint32_t off = 0;
    for (int i = 0; i < A.nsyms; i++) {
        out->syms[i].addr = (uint32_t)A.syms[i].val;
        out->syms[i].name_off = off;
        size_t n = strlen(A.syms[i].name) + 1;
        memcpy(out->names + off, A.syms[i].name, n);
        off += (uint32_t)n;
    }

    if (verbose)
        fprintf(stderr, "abyss: assembled %s: %u bytes code, %u bytes data, %d symbols, entry 0x%08x\n",
                path, out->code_len, out->data_len, A.nsyms, out->entry);
    return 0;
}

/* ------------------------------------------------------------- disasm --- */
void abyss_disasm(const AbyssImage *img, FILE *out, uint32_t from, uint32_t to) {
    if (!to) to = img->code_len;
    for (uint32_t off = from; off + 8 <= to; off += 8) {
        uint16_t op; uint8_t a, b; int32_t imm;
        const uint8_t *p = img->code + off;
        memcpy(&op, p, 2); a = p[2]; b = p[3]; memcpy(&imm, p + 4, 4);
        uint32_t addr = ABYSS_CODE_BASE + off;
        const char *nm = (op < OP_COUNT) ? abyss_opname[op] : "???";
        fprintf(out, "%08x  %-10s", addr, nm);
        switch (op) {
        case OP_CALL: case OP_JMP: case OP_JZ: case OP_JNZ: case OP_JL:
        case OP_JLE: case OP_JG: case OP_JGE: case OP_JE: case OP_JNE: {
            int found = -1;
            for (uint32_t i = 0; i < img->nsyms; i++)
                if ((int64_t)img->syms[i].addr == (int64_t)(uint32_t)imm) { found = (int)i; break; }
            if (a) fprintf(out, "r%u, ", a);
            if (found >= 0) fprintf(out, "%s\n", img->names + img->syms[found].name_off);
            else fprintf(out, "0x%08x\n", (uint32_t)imm);
            break;
        }
        case OP_MOVI: case OP_LEA:
            if (imm >= 32 && imm < (int32_t)0x10000000) {
                int found = -1;
                for (uint32_t i = 0; i < img->nsyms; i++)
                    if ((int64_t)img->syms[i].addr == (int64_t)imm) { found = (int)i; break; }
                if (found >= 0) { fprintf(out, "r%u, %s\n", a, img->names + img->syms[found].name_off); break; }
            }
            fprintf(out, "r%u, %d\n", a, imm);
            break;
        case OP_MRD: case OP_MWR: case OP_CPUID:
            fprintf(out, "r%u, %d\n", a, imm);
            break;
        case OP_ISR:
            fprintf(out, "r%u, r%u\n", a, b);
            break;
        case OP_PROT:
            fprintf(out, "r%u, r%u, %d\n", a, b, imm);
            break;
        case OP_LOAD: case OP_LOAD8: case OP_LOAD16: case OP_LOAD32: case OP_LOAD64:
        case OP_LOADS8: case OP_LOADS16: case OP_LOADS32:
        case OP_STORE: case OP_STORE8: case OP_STORE16: case OP_STORE32: case OP_STORE64:
            if (imm) fprintf(out, "r%u, [r%u%+d]\n", a, b, imm);
            else fprintf(out, "r%u, [r%u]\n", a, b);
            break;
        default:
            if (a && b) fprintf(out, "r%u, r%u\n", a, b);
            else if (a) fprintf(out, "r%u\n", a);
            else if (imm) fprintf(out, "%d\n", imm);
            else fprintf(out, "\n");
            break;
        }
    }
}
