#define _GNU_SOURCE
/* vm.c — ABYSS execution engine */
#include "abyss.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>

const char *const abyss_opname[OP_COUNT] = {
#define X(n) #n,
    ABYSS_OPCODE_LIST
#undef X
};

const char abyss_opflags[OP_COUNT] = {
#define X(n) 0,
    ABYSS_OPCODE_LIST
#undef X
};

/* opcodes whose imm is a code address (marked at runtime by a second table) */
static const uint8_t g_target[OP_COUNT] = {
    [OP_CALL]=1,[OP_JMP]=1,[OP_JZ]=1,[OP_JNZ]=1,[OP_JL]=1,[OP_JLE]=1,
    [OP_JG]=1,[OP_JGE]=1,[OP_JE]=1,[OP_JNE]=1,[OP_JTAB]=1
};

const char *abyss_errstr(int c) {
    switch (c) {
    case ABYSS_OK:      return "ok";
    case ABYSS_EUSAGE:  return "usage error";
    case ABYSS_EIMG:    return "bad image";
    case ABYSS_EIO:     return "io error";
    case ABYSS_ESEGV:   return "segmentation fault (address out of range)";
    case ABYSS_EILL:    return "illegal opcode";
    case ABYSS_ESTACK:  return "stack fault";
    case ABYSS_EHEAP:   return "heap exhausted";
    case ABYSS_EDIV:    return "divide by zero";
    case ABYSS_EASSERT: return "assertion failed";
    case ABYSS_ESTEPS:  return "step budget exhausted";
    case ABYSS_ESYS:    return "syscall error";
    case ABYSS_EPROT:   return "protection fault (page permission)";
    case ABYSS_EMREG:   return "machine register is read only";
    case ABYSS_EINT:    return "unhandled interrupt";
    default:            return "unknown";
    }
}

int abyss_vm_init(AbyssVM *v, uint32_t memsz) {
    memset(v, 0, sizeof *v);
    if (!memsz) memsz = ABYSS_DEFAULT_MEM;
    v->mem = (uint8_t *)calloc(1, memsz);
    if (!v->mem) return -1;
    v->memsz    = memsz;
    v->sp       = memsz - 16;
    v->heap     = ABYSS_DATA_BASE + 0x1000;
    v->heap_end = memsz - (memsz / 8);
    v->rng      = 0x9E3779B97F4A7C15ull;
    v->pgprot   = NULL;                  /* allocated by the first PROT */
    v->npg      = memsz / ABYSS_PAGE;
    v->prot_fault = 0;
    v->irq_count  = 0;
    v->max_steps = 0;             /* 0 = unlimited */
    return 0;
}

void abyss_vm_free(AbyssVM *v) {
    if (!v) return;
    free(v->mem);
    free(v->pgprot);
    for (uint32_t i = 0; i < v->ntables; i++) free(v->tables[i]);
    free(v->tables);
    memset(v, 0, sizeof *v);
}

int abyss_vm_load(AbyssVM *v, const AbyssImage *img) {
    if ((uint64_t)ABYSS_CODE_BASE + img->code_len > v->memsz) return ABYSS_EIMG;
    if ((uint64_t)ABYSS_DATA_BASE + img->data_len > v->memsz) return ABYSS_EIMG;
    memcpy(v->mem + ABYSS_CODE_BASE, img->code, img->code_len);
    if (img->data_len) memcpy(v->mem + ABYSS_DATA_BASE, img->data, img->data_len);
    v->pc = img->entry;
    v->entry = img->entry;
    uint32_t hend = ABYSS_DATA_BASE + img->data_len;
    if (hend < ABYSS_CODE_BASE + img->code_len) hend = ABYSS_CODE_BASE + img->code_len;
    v->heap = (hend + 1023u) & ~1023u;
    if (v->heap < ABYSS_DATA_BASE + 0x1000) v->heap = ABYSS_DATA_BASE + 0x1000;
    return ABYSS_OK;
}

/* ------------------------------------------------------------------ utils */
#define RD(i)  (v->r[(i) & 0xF])
#define U64(x) ((uint64_t)(x))
#define I64(x) ((int64_t)(x))

static inline void setf(AbyssVM *v, uint8_t f) { v->flags = f; }

/* ---- page protection ---------------------------------------------------
 * The page table is allocated lazily: a program that never executes PROT
 * runs with zero protection overhead (pgprot == NULL short circuits). */
static uint8_t *pg_tab(AbyssVM *v) {
    if (!v->pgprot) {
        uint32_t n = v->memsz / ABYSS_PAGE;
        v->pgprot = (uint8_t *)malloc(n);
        if (!v->pgprot) return NULL;
        memset(v->pgprot, ABYSS_PROT_RWX, n);
        v->npg = n;
    }
    return v->pgprot;
}

static inline int pg_ok(AbyssVM *v, int64_t addr, int n, uint8_t need) {
    if (!v->pgprot) return 1;
    if (addr < 0 || (uint64_t)addr + (uint64_t)n > v->memsz) return 1;  /* range check later */
    uint32_t p0 = (uint32_t)((uint64_t)addr / ABYSS_PAGE);
    uint32_t p1 = (uint32_t)(((uint64_t)addr + (uint64_t)n - 1) / ABYSS_PAGE);
    for (uint32_t p = p0; p <= p1 && p < v->npg; p++)
        if ((v->pgprot[p] & need) != need) { v->prot_fault = 1; return 0; }
    return 1;
}

static inline int rd64(AbyssVM *v, int64_t addr, uint64_t *out) {
    if (addr < 0 || (uint64_t)addr + 8 > v->memsz) return 0;
    if (!pg_ok(v, addr, 8, ABYSS_PROT_R)) return 0;
    memcpy(out, v->mem + addr, 8);
    return 1;
}
static inline int wr64(AbyssVM *v, int64_t addr, uint64_t val) {
    if (addr < 0 || (uint64_t)addr + 8 > v->memsz) return 0;
    if (!pg_ok(v, addr, 8, ABYSS_PROT_W)) return 0;
    memcpy(v->mem + addr, &val, 8);
    return 1;
}
static inline int rdN(AbyssVM *v, int64_t addr, void *out, int n) {
    if (addr < 0 || (uint64_t)addr + (uint64_t)n > v->memsz) return 0;
    if (!pg_ok(v, addr, n, ABYSS_PROT_R)) return 0;
    memcpy(out, v->mem + addr, n);
    return 1;
}
static inline int wrN(AbyssVM *v, int64_t addr, const void *in, int n) {
    if (addr < 0 || (uint64_t)addr + (uint64_t)n > v->memsz) return 0;
    if (!pg_ok(v, addr, n, ABYSS_PROT_W)) return 0;
    memcpy(v->mem + addr, in, n);
    return 1;
}
static inline uint64_t immbits(int32_t i) {
    return (uint64_t)(int64_t)i;
}

static int push(AbyssVM *v, uint64_t val) {
    if (v->sp < 8) return 0;
    if (!pg_ok(v, (int64_t)v->sp - 8, 8, ABYSS_PROT_W)) return 0;
    v->sp -= 8;
    memcpy(v->mem + v->sp, &val, 8);
    return 1;
}
static int pop(AbyssVM *v, uint64_t *val) {
    if ((uint64_t)v->sp + 8 > v->memsz) return 0;
    if (!pg_ok(v, (int64_t)v->sp, 8, ABYSS_PROT_R)) return 0;
    memcpy(val, v->mem + v->sp, 8);
    v->sp += 8;
    return 1;
}

static uint64_t rnd64(AbyssVM *v) {
    uint64_t x = v->rng;
    x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
    v->rng = x;
    return x * 0x2545F4914F6CDD1Dull;
}

/* byte oriented helpers reused by mem/string opcodes */
static int64_t mem_find_byte(AbyssVM *v, int64_t addr) {
    int64_t p = addr;
    while (p >= 0 && (uint64_t)p < v->memsz) {
        if (!v->mem[p]) return p;
        p++;
    }
    return -1;
}

/* ============================== MAIN LOOP =============================== */
int abyss_vm_run(AbyssVM *v) {
    for (;;) {
        if (v->halted) return v->exitcode;

        if (v->steps++ > v->max_steps && v->max_steps) {
            fprintf(stderr, "abyss: %s at pc=0x%08x\n", abyss_errstr(ABYSS_ESTEPS), v->pc);
            return ABYSS_ESTEPS;
        }
        if ((uint64_t)v->pc + ABYSS_INSN_SIZE > v->memsz) {
            fprintf(stderr, "abyss: pc out of range 0x%08x\n", v->pc);
            return ABYSS_ESEGV;
        }
        if (v->pgprot && !pg_ok(v, (int64_t)v->pc, ABYSS_INSN_SIZE, ABYSS_PROT_X)) {
            fprintf(stderr, "abyss: %s at pc=0x%08x (execute denied)\n",
                    abyss_errstr(ABYSS_EPROT), v->pc);
            return ABYSS_EPROT;
        }

        uint16_t op;
        uint8_t  a, b;
        int32_t  imm;
        const uint8_t *ip = v->mem + v->pc;
        memcpy(&op,  ip,     2);
        a   = ip[2];
        b   = ip[3];
        memcpy(&imm, ip + 4, 4);
        uint32_t next = v->pc + ABYSS_INSN_SIZE;
        v->trap_addr = v->pc;
        v->pc = next;

        if (op >= OP_COUNT) {
            fprintf(stderr, "abyss: illegal opcode %u at 0x%08x\n", op, v->trap_addr);
            return ABYSS_EILL;
        }

        uint64_t t64; uint32_t u32v;

        switch (op) {
        case OP_NOP: break;

        case OP_HALT:
            v->halted = 1;
            v->exitcode = (int)RD(a);
            return v->exitcode;

        case OP_RET:
            if (!pop(v, &t64)) goto stack_fault;
            v->pc = (uint32_t)t64;
            if (!v->pc) { v->halted = 1; return v->exitcode; }
            break;

        case OP_CALL:
            if (!push(v, v->pc)) goto stack_fault;
            v->pc = (uint32_t)imm;
            break;

        case OP_CALLR:
            if (!push(v, v->pc)) goto stack_fault;
            v->pc = (uint32_t)RD(a);
            break;

        case OP_ENTER: {
            if (!push(v, v->fp)) goto stack_fault;
            v->fp = v->sp;
            uint32_t n = (uint32_t)imm;
            if (v->sp < n) goto stack_fault;
            v->sp -= n;
            memset(v->mem + v->sp, 0, n);
            break;
        }

        case OP_LEAVE:
            v->sp = v->fp;
            if (!pop(v, &t64)) goto stack_fault;
            v->fp = (uint32_t)t64;
            break;

        case OP_JMP: v->pc = (uint32_t)imm; break;
        case OP_JMPR: v->pc = (uint32_t)RD(a); break;
        case OP_JZ:  if (v->flags & ABYSS_FZ) v->pc = (uint32_t)imm; break;
        case OP_JNZ: if (!(v->flags & ABYSS_FZ)) v->pc = (uint32_t)imm; break;
        case OP_JL:  if (v->flags & ABYSS_FS) v->pc = (uint32_t)imm; break;
        case OP_JLE: if ((v->flags & ABYSS_FS) || (v->flags & ABYSS_FZ)) v->pc = (uint32_t)imm; break;
        case OP_JG:  if (!(v->flags & ABYSS_FS) && !(v->flags & ABYSS_FZ)) v->pc = (uint32_t)imm; break;
        case OP_JGE: if (!(v->flags & ABYSS_FS)) v->pc = (uint32_t)imm; break;
        case OP_JE:  if (v->flags & ABYSS_FZ) v->pc = (uint32_t)imm; break;
        case OP_JNE: if (!(v->flags & ABYSS_FZ)) v->pc = (uint32_t)imm; break;

        case OP_JTAB: {                     /* r[a] selects, imm = table base */
            int64_t idx = RD(a);
            int64_t slot = (int64_t)imm + idx * 8;
            if (!rd64(v, slot, &t64)) goto segv;
            v->pc = (uint32_t)t64;
            break;
        }

        /* ---------------- moves ---------------- */
        case OP_MOV:  RD(a) = RD(b); break;
        case OP_MOVI: RD(a) = (int64_t)imm; break;
        case OP_MOVQ: RD(a) = RD(b); break;
        case OP_SWAP: { int64_t t = RD(a); RD(a) = RD(b); RD(b) = t; break; }
        case OP_XCHG: { int64_t t = RD(a); RD(a) = RD(b); RD(b) = t; break; }
        case OP_LEA:  RD(a) = (int64_t)((uint32_t)imm); break;

        case OP_CMOVZ:  if (v->flags & ABYSS_FZ) RD(a) = RD(b); break;
        case OP_CMOVNZ: if (!(v->flags & ABYSS_FZ)) RD(a) = RD(b); break;
        case OP_CMOVL:  if (v->flags & ABYSS_FS) RD(a) = RD(b); break;
        case OP_CMOVG:  if (!(v->flags & ABYSS_FS) && !(v->flags & ABYSS_FZ)) RD(a) = RD(b); break;
        case OP_CMOVGE: if (!(v->flags & ABYSS_FS)) RD(a) = RD(b); break;
        case OP_CMOVLE: if ((v->flags & ABYSS_FS) || (v->flags & ABYSS_FZ)) RD(a) = RD(b); break;

        /* ---------------- memory ---------------- */
        case OP_LOAD: case OP_LOAD64:
            if (!rd64(v, RD(b) + imm, &t64)) goto segv;
            RD(a) = (int64_t)t64; break;
        case OP_LOAD32:
            if (!rdN(v, RD(b) + imm, &u32v, 4)) goto segv;
            RD(a) = (int64_t)u32v; break;
        case OP_LOAD16: {
            uint16_t h;
            if (!rdN(v, RD(b) + imm, &h, 2)) goto segv;
            RD(a) = h; break;
        }
        case OP_LOAD8: {
            uint8_t c;
            if (!rdN(v, RD(b) + imm, &c, 1)) goto segv;
            RD(a) = c; break;
        }
        case OP_LOADS8: {
            int8_t c;
            if (!rdN(v, RD(b) + imm, &c, 1)) goto segv;
            RD(a) = c; break;
        }
        case OP_LOADS16: {
            int16_t h;
            if (!rdN(v, RD(b) + imm, &h, 2)) goto segv;
            RD(a) = h; break;
        }
        case OP_LOADS32: {
            int32_t w;
            if (!rdN(v, RD(b) + imm, &w, 4)) goto segv;
            RD(a) = w; break;
        }
        case OP_STORE: case OP_STORE64:
            if (!wr64(v, RD(b) + imm, (uint64_t)RD(a))) goto segv; break;
        case OP_STORE32:
            u32v = (uint32_t)RD(a);
            if (!wrN(v, RD(b) + imm, &u32v, 4)) goto segv; break;
        case OP_STORE16: {
            uint16_t h = (uint16_t)RD(a);
            if (!wrN(v, RD(b) + imm, &h, 2)) goto segv; break;
        }
        case OP_STORE8: {
            uint8_t c = (uint8_t)RD(a);
            if (!wrN(v, RD(b) + imm, &c, 1)) goto segv; break;
        }

        /* ---------------- integer arithmetic ---------------- */
        case OP_ADD: RD(a) += RD(b); break;
        case OP_ADDQ: RD(a) += (int64_t)imm; break;
        case OP_SUB: RD(a) -= RD(b); break;
        case OP_SUBQ: RD(a) -= (int64_t)imm; break;
        case OP_MUL: RD(a) *= RD(b); break;
        case OP_MULQ: RD(a) *= (int64_t)imm; break;

        case OP_DIV:
            if (RD(b) == 0) goto div0;
            if (RD(a) == INT64_MIN && RD(b) == -1) RD(a) = INT64_MIN;
            else RD(a) /= RD(b);
            break;
        case OP_DIVU:
            if (RD(b) == 0) goto div0;
            RD(a) = (int64_t)(U64(RD(a)) / U64(RD(b))); break;
        case OP_MOD:
            if (RD(b) == 0) goto div0;
            if (RD(a) == INT64_MIN && RD(b) == -1) RD(a) = 0;
            else RD(a) %= RD(b);
            break;
        case OP_MODU:
            if (RD(b) == 0) goto div0;
            RD(a) = (int64_t)(U64(RD(a)) % U64(RD(b))); break;

        case OP_ADDU: RD(a) = (int64_t)(U64(RD(a)) + U64(RD(b))); break;
        case OP_SUBU: RD(a) = (int64_t)(U64(RD(a)) - U64(RD(b))); break;
        case OP_MULU: RD(a) = (int64_t)(U64(RD(a)) * U64(RD(b))); break;

        case OP_NEG:  RD(a) = (int64_t)(0 - U64(RD(a))); break;
        case OP_ABS:  RD(a) = RD(a) < 0 ? (int64_t)(0 - U64(RD(a))) : RD(a); break;
        case OP_MIN:  if (RD(b) < RD(a)) RD(a) = RD(b); break;
        case OP_MINQ: if ((int64_t)imm < RD(a)) RD(a) = (int64_t)imm; break;
        case OP_MAX:  if (RD(b) > RD(a)) RD(a) = RD(b); break;
        case OP_MAXQ: if ((int64_t)imm > RD(a)) RD(a) = (int64_t)imm; break;
        case OP_INC:  RD(a)++; break;
        case OP_DEC:  RD(a)--; break;

        case OP_ADC: {
            uint64_t c = (v->flags & ABYSS_FC) ? 1 : 0;
            uint64_t r64 = U64(RD(a)) + U64(RD(b)) + c;
            int carry = (r64 < U64(RD(a))) || (r64 == U64(RD(a)) && c);
            RD(a) = (int64_t)r64;
            v->flags = (uint8_t)((v->flags & ~ABYSS_FC) | (carry ? ABYSS_FC : 0));
            break;
        }
        case OP_SBB: {
            uint64_t c = (v->flags & ABYSS_FC) ? 1 : 0;
            uint64_t borrow = U64(RD(a)) - U64(RD(b)) - c;
            int bw = U64(RD(a)) < U64(RD(b)) + c;
            RD(a) = (int64_t)borrow;
            v->flags = (uint8_t)((v->flags & ~ABYSS_FC) | (bw ? ABYSS_FC : 0));
            break;
        }

        /* ---------------- bitwise ---------------- */
        case OP_AND:  RD(a) &= RD(b); break;
        case OP_ANDQ: RD(a) &= (int64_t)imm; break;
        case OP_OR:   RD(a) |= RD(b); break;
        case OP_ORQ:  RD(a) |= (int64_t)imm; break;
        case OP_XOR:  RD(a) ^= RD(b); break;
        case OP_XORQ: RD(a) ^= (int64_t)imm; break;
        case OP_NOT:  RD(a) = ~RD(a); break;

        case OP_SHL:  RD(a) = (int64_t)(U64(RD(a)) << (U64(RD(b)) & 63)); break;
        case OP_SHLQ: RD(a) = (int64_t)(U64(RD(a)) << ((uint64_t)imm & 63)); break;
        case OP_SHR:  RD(a) = (int64_t)(U64(RD(a)) >> (U64(RD(b)) & 63)); break;
        case OP_SHRQ: RD(a) = (int64_t)(U64(RD(a)) >> ((uint64_t)imm & 63)); break;
        case OP_SAR:  RD(a) = RD(a) >> (RD(b) & 63); break;
        case OP_SARQ: RD(a) = RD(a) >> ((int64_t)imm & 63); break;

        case OP_ROL: {
            unsigned n = (unsigned)(U64(RD(b)) & 63);
            RD(a) = (int64_t)(n ? ((U64(RD(a)) << n) | (U64(RD(a)) >> (64 - n))) : U64(RD(a)));
            break;
        }
        case OP_ROR: {
            unsigned n = (unsigned)(U64(RD(b)) & 63);
            RD(a) = (int64_t)(n ? ((U64(RD(a)) >> n) | (U64(RD(a)) << (64 - n))) : U64(RD(a)));
            break;
        }
        case OP_ROLQ: {
            unsigned n = (unsigned)((uint32_t)imm & 63);
            RD(a) = (int64_t)(n ? ((U64(RD(a)) << n) | (U64(RD(a)) >> (64 - n))) : U64(RD(a)));
            break;
        }
        case OP_RORQ: {
            unsigned n = (unsigned)((uint32_t)imm & 63);
            RD(a) = (int64_t)(n ? ((U64(RD(a)) >> n) | (U64(RD(a)) << (64 - n))) : U64(RD(a)));
            break;
        }
        case OP_BSWAP: {
            uint64_t x = U64(RD(a)), o = 0;
            for (int i = 0; i < 8; i++) { o = (o << 8) | (x & 0xFF); x >>= 8; }
            RD(a) = (int64_t)o; break;
        }
        case OP_CLZ: {
            uint64_t x = U64(RD(a)); int n = 0;
            if (!x) n = 64; else { while (!(x & 0x8000000000000000ull)) { x <<= 1; n++; } }
            RD(a) = n; break;
        }
        case OP_CTZ: {
            uint64_t x = U64(RD(a)); int n = 0;
            if (!x) n = 64; else { while (!(x & 1)) { x >>= 1; n++; } }
            RD(a) = n; break;
        }
        case OP_POPCNT: {
            uint64_t x = U64(RD(a)); int n = 0;
            while (x) { n += (int)(x & 1); x >>= 1; }
            RD(a) = n; break;
        }
        case OP_BT:
            RD(a) = (int64_t)((U64(RD(a)) >> (U64(RD(b)) & 63)) & 1); break;
        case OP_BTS:
            RD(a) = (int64_t)(U64(RD(a)) | (1ull << (U64(RD(b)) & 63))); break;
        case OP_BTR:
            RD(a) = (int64_t)(U64(RD(a)) & ~(1ull << (U64(RD(b)) & 63))); break;
        case OP_BSF: {
            uint64_t x = U64(RD(a));
            RD(a) = x ? __builtin_ctzll(x) : 64; break;
        }
        case OP_BSR: {
            uint64_t x = U64(RD(a));
            RD(a) = x ? 63 - __builtin_clzll(x) : 64; break;
        }

        /* ---------------- compare & set ---------------- */
        case OP_CMP: {
            int64_t x = RD(a), y = RD(b);
            v->flags = 0;
            if (x == y) v->flags |= ABYSS_FZ;
            if (x < y)  v->flags |= ABYSS_FS;
            if (U64(x) < U64(y)) v->flags |= ABYSS_FC;
            break;
        }
        case OP_CMPQ: {
            int64_t x = RD(a), y = (int64_t)imm;
            v->flags = 0;
            if (x == y) v->flags |= ABYSS_FZ;
            if (x < y)  v->flags |= ABYSS_FS;
            break;
        }
        case OP_TST: {
            v->flags = 0;
            if ((U64(RD(a)) & U64(RD(b))) == 0) v->flags |= ABYSS_FZ;
            if (U64(RD(a)) & U64(RD(b))) { /* nothing */ }
            break;
        }
        case OP_SETZ:  RD(a) = (v->flags & ABYSS_FZ) ? 1 : 0; break;
        case OP_SETNZ: RD(a) = (v->flags & ABYSS_FZ) ? 0 : 1; break;
        case OP_SETL:  RD(a) = (v->flags & ABYSS_FS) ? 1 : 0; break;
        case OP_SETG:  RD(a) = (!(v->flags & ABYSS_FS) && !(v->flags & ABYSS_FZ)) ? 1 : 0; break;
        case OP_SETLE: RD(a) = ((v->flags & ABYSS_FS) || (v->flags & ABYSS_FZ)) ? 1 : 0; break;
        case OP_SETGE: RD(a) = (!(v->flags & ABYSS_FS)) ? 1 : 0; break;

        /* ---------------- stack ---------------- */
        case OP_PUSH: if (!push(v, U64(RD(a)))) goto stack_fault; break;
        case OP_POP:  if (!pop(v, &t64)) goto stack_fault; RD(a) = (int64_t)t64; break;
        case OP_PUSHF: if (!push(v, v->flags)) goto stack_fault; break;
        case OP_POPF: if (!pop(v, &t64)) goto stack_fault; v->flags = (uint8_t)t64; break;
        case OP_PUSHALL:
            for (int i = 0; i < ABYSS_NREG; i++) if (!push(v, U64(v->r[i]))) goto stack_fault;
            break;
        case OP_POPALL:
            for (int i = ABYSS_NREG - 1; i >= 0; i--) {
                if (!pop(v, &t64)) goto stack_fault;
                v->r[i] = (int64_t)t64;
            }
            break;
        case OP_DUP:  if (!pop(v, &t64)) goto stack_fault;
                      if (!push(v, t64) || !push(v, t64)) goto stack_fault; break;
        case OP_OVER: {
            uint64_t x, y;
            if (!pop(v, &x) || !pop(v, &y)) goto stack_fault;
            if (!push(v, y) || !push(v, x) || !push(v, y)) goto stack_fault;
            break;
        }
        case OP_ROT: {
            uint64_t x, y, z;
            if (!pop(v, &x) || !pop(v, &y) || !pop(v, &z)) goto stack_fault;
            if (!push(v, x) || !push(v, z) || !push(v, y)) goto stack_fault;
            break;
        }
        case OP_DROP: if (!pop(v, &t64)) goto stack_fault; break;
        case OP_PICK:
            if ((int64_t)v->sp + (int64_t)imm * 8 + 8 > (int64_t)v->memsz) goto stack_fault;
            if (!rd64(v, (int64_t)v->sp + (int64_t)imm * 8, &t64)) goto stack_fault;
            RD(a) = (int64_t)t64; break;

        /* ---------------- heap ---------------- */
        case OP_ALLOC: {
            int64_t n = RD(a);
            if (n <= 0) n = 8;
            n = (n + 15) & ~(int64_t)15;
            if ((uint64_t)v->heap + (uint64_t)n + 16 > v->heap_end) goto heap_fault;
            uint32_t p = v->heap;
            memset(v->mem + p, 0, n);
            *(uint32_t *)(v->mem + p) = (uint32_t)n;      /* size tag */
            v->heap += (uint32_t)n + 16;
            RD(a) = (int64_t)(p + 16);
            break;
        }
        case OP_FREE: break;                                /* arena: no-op */
        case OP_REALLOC: {
            int64_t p = RD(a), n = RD(b);
            if (p <= 0) { RD(a) = 0; break; }
            uint32_t old = *(uint32_t *)(v->mem + p - 16);
            int64_t need = (n + 15) & ~(int64_t)15;
            if ((uint64_t)v->heap + (uint64_t)need + 16 > v->heap_end) goto heap_fault;
            uint32_t np = v->heap;
            memset(v->mem + np, 0, need);
            memcpy(v->mem + np + 16, v->mem + p, (size_t)(old < need ? old : need));
            *(uint32_t *)(v->mem + np) = (uint32_t)need;
            v->heap += (uint32_t)need + 16;
            RD(a) = (int64_t)(np + 16);
            break;
        }
        case OP_HEAPINFO:
            RD(0) = v->heap; RD(1) = v->heap_end; RD(2) = (int64_t)(v->heap_end - v->heap);
            break;

        case OP_MEMCPY:
            if (!wrN(v, RD(0), v->mem + RD(1), (int)RD(2))) {
                if (RD(2) > 0) goto segv;
            }
            break;
        case OP_MEMSET:
            if (RD(2) > 0) {
                if (RD(0) < 0 || (uint64_t)RD(0) + (uint64_t)RD(2) > v->memsz) goto segv;
                memset(v->mem + RD(0), (int)(RD(1) & 0xFF), (size_t)RD(2));
            }
            break;
        case OP_MEMMOVE:
            if (RD(2) > 0) {
                if (RD(0) < 0 || RD(1) < 0 ||
                    (uint64_t)RD(0) + (uint64_t)RD(2) > v->memsz ||
                    (uint64_t)RD(1) + (uint64_t)RD(2) > v->memsz) goto segv;
                memmove(v->mem + RD(0), v->mem + RD(1), (size_t)RD(2));
            }
            break;
        case OP_MEMCMP: {
            int64_t n = RD(2), res = 0;
            if (RD(0) < 0 || RD(1) < 0) goto segv;
            for (int64_t i = 0; i < n; i++) {
                uint8_t x = v->mem[RD(0) + i], y = v->mem[RD(1) + i];
                if (x != y) { res = (int64_t)x - (int64_t)y; break; }
            }
            RD(0) = res;
            break;
        }
        case OP_MEMSWAP: {
            int64_t n = RD(2);
            if (RD(0) < 0 || RD(1) < 0 ||
                (uint64_t)RD(0) + (uint64_t)n > v->memsz ||
                (uint64_t)RD(1) + (uint64_t)n > v->memsz) goto segv;
            for (int64_t i = 0; i < n; i++) {
                uint8_t t = v->mem[RD(0) + i];
                v->mem[RD(0) + i] = v->mem[RD(1) + i];
                v->mem[RD(1) + i] = t;
            }
            break;
        }
        case OP_MEMREV: {
            int64_t n = RD(1);
            if (RD(0) < 0 || (uint64_t)RD(0) + (uint64_t)n > v->memsz) goto segv;
            for (int64_t i = 0, j = n - 1; i < j; i++, j--) {
                uint8_t t = v->mem[RD(0) + i];
                v->mem[RD(0) + i] = v->mem[RD(0) + j];
                v->mem[RD(0) + j] = t;
            }
            break;
        }

        /* ---------------- strings ---------------- */
        case OP_STRLEN: {
            int64_t p = RD(0), n = 0;
            if (p < 0 || (uint64_t)p >= v->memsz) goto segv;
            while ((uint64_t)(p + n) < v->memsz && v->mem[p + n]) n++;
            RD(0) = n; break;
        }
        case OP_STRCMP: {
            int64_t p = RD(0), q = RD(1), res = 0;
            if (p < 0 || q < 0) goto segv;
            for (;;) {
                uint8_t x = v->mem[p], y = v->mem[q];
                if (x != y) { res = (int64_t)x - (int64_t)y; break; }
                if (!x) break;
                p++; q++;
            }
            RD(0) = res; break;
        }
        case OP_STRCMPN: {
            int64_t p = RD(0), q = RD(1), n = RD(2), res = 0;
            for (int64_t i = 0; i < n; i++) {
                uint8_t x = v->mem[p + i], y = v->mem[q + i];
                if (x != y) { res = (int64_t)x - (int64_t)y; break; }
                if (!x) break;
            }
            RD(0) = res; break;
        }
        case OP_STRCPY: {
            int64_t d = RD(0), s = RD(1);
            int64_t x = mem_find_byte(v, s);
            if (x < 0) goto segv;
            int64_t n = x - s + 1;
            if (d < 0 || (uint64_t)d + (uint64_t)n > v->memsz) goto segv;
            memmove(v->mem + d, v->mem + s, (size_t)n);
            RD(0) = d; break;
        }
        case OP_STRCPYN: {
            int64_t d = RD(0), s = RD(1), n = RD(2);
            if (d < 0 || (uint64_t)d + (uint64_t)n > v->memsz) goto segv;
            for (int64_t i = 0; i < n; i++) {
                v->mem[d + i] = v->mem[s + i];
                if (!v->mem[s + i]) break;
            }
            RD(0) = d; break;
        }
        case OP_STRCAT: {
            int64_t d = RD(0), s = RD(1);
            int64_t e = mem_find_byte(v, d);
            if (e < 0) goto segv;
            int64_t se = mem_find_byte(v, s);
            if (se < 0) goto segv;
            int64_t n = se - s + 1;
            if (e < 0 || (uint64_t)e + (uint64_t)n > v->memsz) goto segv;
            memmove(v->mem + e, v->mem + s, (size_t)n);
            RD(0) = d; break;
        }
        case OP_STRCHR: {
            int64_t s = RD(0); int ch = (int)(RD(1) & 0xFF); int64_t res = 0;
            if (s < 0) goto segv;
            for (int64_t p = s; (uint64_t)p < v->memsz && v->mem[p]; p++)
                if (v->mem[p] == ch) { res = p; break; }
            RD(0) = res; break;
        }
        case OP_STRRCHR: {
            int64_t s = RD(0); int ch = (int)(RD(1) & 0xFF); int64_t res = 0;
            int64_t e = mem_find_byte(v, s);
            if (e < 0) goto segv;
            for (int64_t p = e; p >= s; p--) if (v->mem[p] == ch) { res = p; break; }
            RD(0) = res; break;
        }
        case OP_STRSTR: {
            int64_t h = RD(0), n = RD(1), res = 0;
            int64_t he = mem_find_byte(v, h), ne = mem_find_byte(v, n);
            if (he < 0 || ne < 0) goto segv;
            int64_t nl = ne - n;
            if (nl == 0) { res = h; break; }
            for (int64_t p = h; p + nl <= he; p++) {
                if (!memcmp(v->mem + p, v->mem + n, (size_t)nl)) { res = p; break; }
            }
            RD(0) = res; break;
        }
        case OP_STRLWR:
            for (int64_t p = RD(0); (uint64_t)p < v->memsz && v->mem[p]; p++)
                if (v->mem[p] >= 'A' && v->mem[p] <= 'Z') v->mem[p] += 32;
            break;
        case OP_STRUPR:
            for (int64_t p = RD(0); (uint64_t)p < v->memsz && v->mem[p]; p++)
                if (v->mem[p] >= 'a' && v->mem[p] <= 'z') v->mem[p] -= 32;
            break;
        case OP_ATOI: {
            int64_t p = RD(0), sign = 1; int64_t acc = 0;
            if (p < 0) goto segv;
            while (v->mem[p] == ' ' || v->mem[p] == '\t' || v->mem[p] == '\n') p++;
            if (v->mem[p] == '-') { sign = -1; p++; }
            else if (v->mem[p] == '+') p++;
            while (v->mem[p] >= '0' && v->mem[p] <= '9') { acc = acc * 10 + (v->mem[p] - '0'); p++; }
            RD(0) = acc * sign; break;
        }
        case OP_ITOA: {
            int64_t val = RD(0);
            int64_t buf = RD(1);
            int base = (int)(RD(2) ? RD(2) : 10);
            char tmp[72]; int n = 0, neg = 0;
            if (base < 2) base = 10;
            if (base > 36) base = 36;
            uint64_t u = (uint64_t)val;
            if (val < 0 && base == 10) { neg = 1; u = (uint64_t)(-val); }
            do {
                int d = (int)(u % (uint64_t)base);
                tmp[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10);
                u /= (uint64_t)base;
            } while (u && n < 70);
            if (neg) tmp[n++] = '-';
            if (buf < 0 || (uint64_t)buf + (uint64_t)n + 1 > v->memsz) goto segv;
            for (int i = 0; i < n; i++) v->mem[buf + i] = (uint8_t)tmp[n - 1 - i];
            v->mem[buf + n] = 0;
            RD(0) = n;
            break;
        }

        /* ---------------- floating point (IEEE-754 in the raw register) ---- */
        case OP_FADD: { double x, y; memcpy(&x, &RD(a), 8); memcpy(&y, &RD(b), 8);
                        x += y; RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FSUB: { double x, y; memcpy(&x, &RD(a), 8); memcpy(&y, &RD(b), 8);
                        x -= y; RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FMUL: { double x, y; memcpy(&x, &RD(a), 8); memcpy(&y, &RD(b), 8);
                        x *= y; RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FDIV: { double x, y; memcpy(&x, &RD(a), 8); memcpy(&y, &RD(b), 8);
                        x /= y; RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FNEG: { double x; memcpy(&x, &RD(a), 8); x = -x;
                        RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FABS: { double x; memcpy(&x, &RD(a), 8); x = fabs(x);
                        RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FMIN: { double x, y; memcpy(&x, &RD(a), 8); memcpy(&y, &RD(b), 8);
                        x = x < y ? x : y; RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FMAX: { double x, y; memcpy(&x, &RD(a), 8); memcpy(&y, &RD(b), 8);
                        x = x > y ? x : y; RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FSQRT: { double x; memcpy(&x, &RD(a), 8); x = sqrt(x);
                         RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FFLOOR: { double x; memcpy(&x, &RD(a), 8); x = floor(x);
                          RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FCEIL:  { double x; memcpy(&x, &RD(a), 8); x = ceil(x);
                          RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FROUND: { double x; memcpy(&x, &RD(a), 8); x = round(x);
                          RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FTRUNC: { double x; memcpy(&x, &RD(a), 8); x = trunc(x);
                          RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FCMP: {
            double x, y; memcpy(&x, &RD(a), 8); memcpy(&y, &RD(b), 8);
            v->flags = 0;
            if (x == y) v->flags |= ABYSS_FZ;
            if (x < y)  v->flags |= ABYSS_FS;
            break;
        }
        case OP_FTOI: { double x; memcpy(&x, &RD(b), 8); RD(a) = (int64_t)x; break; }
        case OP_ITOF: { double x = (double)RD(b); RD(a) = 0; memcpy(&RD(a), &x, 8); break; }
        case OP_FTOF: { double x; memcpy(&x, &RD(b), 8); float f = (float)x;
                        RD(a) = 0; x = (double)f; memcpy(&RD(a), &x, 8); break; }

        /* ---------------- atomics ---------------- */
        case OP_CAS: {
            uint64_t old;
            if (!rd64(v, RD(0), &old)) goto segv;
            if ((int64_t)old == RD(1)) if (!wr64(v, RD(0), (uint64_t)RD(2))) goto segv;
            RD(0) = (int64_t)old;
            break;
        }
        case OP_XADD: {
            uint64_t old;
            if (!rd64(v, RD(0), &old)) goto segv;
            if (!wr64(v, RD(0), old + (uint64_t)RD(1))) goto segv;
            RD(0) = (int64_t)old;
            break;
        }
        case OP_XCHGA: {
            uint64_t old;
            if (!rd64(v, RD(0), &old)) goto segv;
            if (!wr64(v, RD(0), (uint64_t)RD(1))) goto segv;
            RD(1) = (int64_t)old;
            break;
        }
        case OP_FENCE: break;      /* sequential consistency is the default */
        case OP_ATOMLOAD: { uint64_t x; if (!rd64(v, RD(b), &x)) goto segv; RD(a) = (int64_t)x; break; }
        case OP_ATOMSTORE: { if (!wr64(v, RD(b), (uint64_t)RD(a))) goto segv; break; }
        case OP_SPIN: break;

        /* ---------------- tables ---------------- */
        case OP_NEWT: {
            if (v->ntables == v->captables) {
                uint32_t nc = v->captables ? v->captables * 2 : 16;
                void **nt = (void **)realloc(v->tables, nc * sizeof(void *));
                if (!nt) goto heap_fault;
                memset(nt + v->captables, 0, (nc - v->captables) * sizeof(void *));
                v->tables = nt; v->captables = nc;
            }
            typedef struct { int64_t *v; uint32_t n, cap; } Tab;
            Tab *t = (Tab *)calloc(1, sizeof(Tab));
            if (!t) goto heap_fault;
            v->tables[v->ntables] = t;
            RD(a) = (int64_t)v->ntables++;
            break;
        }
        case OP_GETT: {
            if ((uint32_t)RD(b) >= v->ntables) goto segv;
            typedef struct { int64_t *v; uint32_t n, cap; } Tab;
            Tab *t = (Tab *)v->tables[RD(b)];
            int64_t idx = imm;
            RD(a) = (idx >= 0 && (uint32_t)idx < t->n) ? t->v[idx] : 0;
            break;
        }
        case OP_SETT: {
            if ((uint32_t)RD(b) >= v->ntables) goto segv;
            typedef struct { int64_t *v; uint32_t n, cap; } Tab;
            Tab *t = (Tab *)v->tables[RD(b)];
            int64_t idx = imm;
            if (idx < 0) break;
            if ((uint32_t)idx >= t->cap) {
                uint32_t nc = (uint32_t)idx + 16;
                int64_t *nv = (int64_t *)realloc(t->v, nc * sizeof(int64_t));
                if (!nv) goto heap_fault;
                memset(nv + t->cap, 0, (nc - t->cap) * sizeof(int64_t));
                t->v = nv; t->cap = nc;
            }
            t->v[idx] = RD(a);
            if ((uint32_t)idx >= t->n) t->n = (uint32_t)idx + 1;
            break;
        }
        case OP_LENT: {
            if ((uint32_t)RD(b) >= v->ntables) goto segv;
            typedef struct { int64_t *v; uint32_t n, cap; } Tab;
            Tab *t = (Tab *)v->tables[RD(b)];
            RD(a) = t->n; break;
        }
        case OP_DELT: {
            if ((uint32_t)RD(b) >= v->ntables) goto segv;
            typedef struct { int64_t *v; uint32_t n, cap; } Tab;
            Tab *t = (Tab *)v->tables[RD(b)];
            int64_t idx = imm;
            if (idx >= 0 && (uint32_t)idx < t->n) {
                memmove(t->v + idx, t->v + idx + 1, (t->n - idx - 1) * sizeof(int64_t));
                t->n--;
            }
            break;
        }
        case OP_TABSZ: {
            if ((uint32_t)RD(b) >= v->ntables) goto segv;
            typedef struct { int64_t *v; uint32_t n, cap; } Tab;
            Tab *t = (Tab *)v->tables[RD(b)];
            RD(a) = t->cap; break;
        }

        /* ---------------- system ---------------- */
        case OP_SVC:            /* raw: r0 = number, r1..r3 = arguments */
        case OP_SYS: {
            int nr = (op == OP_SVC) ? (int)RD(0) : ((imm < 0) ? (int)RD(a) : (int)imm);
            switch (nr) {
            case SYS_EXIT:
                v->halted = 1; v->exitcode = (int)RD(1); return v->exitcode;
            case SYS_WRITE: {
                int fd = (int)RD(1); int64_t buf = RD(2), len = RD(3);
                if (buf < 0 || (uint64_t)buf + (uint64_t)len > v->memsz) goto segv;
                ssize_t n = write(fd, v->mem + buf, (size_t)len);
                RD(0) = (n < 0) ? -1 : (int64_t)n;
                break;
            }
            case SYS_READ: {
                int fd = (int)RD(1); int64_t buf = RD(2), len = RD(3);
                if (buf < 0 || (uint64_t)buf + (uint64_t)len > v->memsz) goto segv;
                ssize_t n = read(fd, v->mem + buf, (size_t)len);
                RD(0) = (n < 0) ? -1 : (int64_t)n;
                break;
            }
            case SYS_OPEN: {
                int64_t p = RD(1);
                if (p < 0 || (uint64_t)p >= v->memsz) goto segv;
                int fd = open((char *)v->mem + p, (int)RD(2), 0644);
                RD(0) = fd;
                break;
            }
            case SYS_CLOSE: RD(0) = close((int)RD(1)); break;
            case SYS_LSEEK: RD(0) = (int64_t)lseek((int)RD(1), (off_t)RD(2), (int)RD(3)); break;
            case SYS_TIME:  RD(0) = (int64_t)time(NULL); break;
            case SYS_CLOCK: {
                struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
                RD(0) = (int64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
                break;
            }
            case SYS_SLEEP: {
                struct timespec ts; int64_t ms = RD(1);
                ts.tv_sec = ms / 1000; ts.tv_nsec = (ms % 1000) * 1000000;
                nanosleep(&ts, NULL);
                RD(0) = 0; break;
            }
            case SYS_WRITEI: {
                char b[32]; int n = snprintf(b, sizeof b, "%lld", (long long)RD(1));
                ssize_t w = write(1, b, (size_t)n); (void)w;
                RD(0) = n; break;
            }
            case SYS_WRITEH: {
                char b[32]; int n = snprintf(b, sizeof b, "0x%llx", (unsigned long long)RD(1));
                ssize_t w = write(1, b, (size_t)n); (void)w;
                RD(0) = n; break;
            }
            case SYS_WRITEF: {
                char b[64]; double d; memcpy(&d, &v->r[1], 8);
                int n = snprintf(b, sizeof b, "%g", d);
                ssize_t w = write(1, b, (size_t)n); (void)w;
                RD(0) = n; break;
            }
            case SYS_ARGV: {
                if (!v->argc) { RD(0) = 0; RD(1) = 0; break; }
                static int64_t base = 0;
                if (!base) base = (int64_t)(v->memsz - 4096);
                int64_t p = base;
                for (int i = 0; i < v->argc; i++) {
                    size_t l = strlen(v->argv[i]) + 1;
                    memcpy(v->mem + p, v->argv[i], l);
                    p += (int64_t)l;
                }
                RD(0) = v->argc; RD(1) = base;
                break;
            }
            case SYS_UNLINK: {
                int64_t p = RD(1);
                if (p < 0 || (uint64_t)p >= v->memsz) goto segv;
                RD(0) = unlink((char *)v->mem + p); break;
            }
            case SYS_GETENV: {
                int64_t np = RD(1), vp = RD(2), max = RD(3);
                if (np < 0 || vp < 0) goto segv;
                const char *val = getenv((char *)v->mem + np);
                if (!val) { if (max > 0) v->mem[vp] = 0; RD(0) = 0; break; }
                int64_t n = (int64_t)strlen(val);
                if (n >= max) n = max - 1;
                memcpy(v->mem + vp, val, (size_t)n);
                v->mem[vp + n] = 0;
                RD(0) = n; break;
            }
            case SYS_ABORT: v->halted = 1; v->exitcode = 134; return 134;
            case SYS_BRK: {              /* r1 = new break, r0 = old break */
                int64_t nb = RD(1);
                if (nb <= 0) { RD(0) = (int64_t)v->heap_end; break; }
                if (nb < (int64_t)v->heap || (uint64_t)nb + 4096 > v->memsz) { RD(0) = -1; break; }
                RD(0) = (int64_t)v->heap_end;
                v->heap_end = (uint32_t)nb;
                break;
            }
            case SYS_MPROTECT: {         /* r1=addr r2=len r3=bits */
                int64_t addr = RD(1), len = RD(2);
                uint8_t bits = (uint8_t)(RD(3) & ABYSS_PROT_RWX);
                if (len <= 0) len = (int64_t)v->memsz - addr;
                if (addr < 0 || (uint64_t)(addr + len) > v->memsz) { RD(0) = -1; break; }
                if (!pg_tab(v)) { RD(0) = -1; break; }
                uint32_t q0 = (uint32_t)((uint64_t)addr / ABYSS_PAGE);
                uint32_t q1 = (uint32_t)(((uint64_t)addr + (uint64_t)len - 1) / ABYSS_PAGE);
                for (uint32_t q = q0; q <= q1 && q < v->npg; q++) v->pgprot[q] = bits;
                RD(0) = 0;
                break;
            }
            case SYS_TICKS: RD(0) = (int64_t)v->steps; break;
            case SYS_CPUID: {
                switch (RD(1)) {
                case CPUID_VERSION:   RD(0) = (int64_t)ABYSS_VERSION; break;
                case CPUID_NOPCODES:  RD(0) = (int64_t)OP_COUNT; break;
                case CPUID_NREG:      RD(0) = (int64_t)ABYSS_NREG; break;
                case CPUID_PAGE:      RD(0) = (int64_t)ABYSS_PAGE; break;
                case CPUID_MEMSZ:     RD(0) = (int64_t)v->memsz; break;
                case CPUID_FEATURES:  RD(0) = (int64_t)ABYSS_FEAT_ALL; break;
                case CPUID_CODE_BASE: RD(0) = (int64_t)ABYSS_CODE_BASE; break;
                case CPUID_DATA_BASE: RD(0) = (int64_t)ABYSS_DATA_BASE; break;
                case CPUID_INSNSZ:    RD(0) = (int64_t)ABYSS_INSN_SIZE; break;
                case CPUID_VENDOR:    RD(0) = (int64_t)0x53424853; break;
                default:              RD(0) = -1; break;
                }
                break;
            }

            default:
                fprintf(stderr, "abyss: unknown syscall %d\n", nr);
                return ABYSS_ESYS;
            }
            break;
        }
        case OP_RAND: {
            uint64_t lim = (uint64_t)RD(b);
            uint64_t x = rnd64(v);
            RD(a) = (int64_t)(lim ? (x % lim) : x);
            break;
        }
        case OP_SEED: v->rng = (uint64_t)RD(a) | 1; break;
        case OP_TIME:  RD(a) = (int64_t)time(NULL); break;
        case OP_CLOCK: {
            struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
            RD(a) = (int64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000; break;
        }
        case OP_SLEEP: {
            struct timespec ts; int64_t ms = RD(a);
            if (ms > 0) {
                ts.tv_sec = ms / 1000; ts.tv_nsec = (ms % 1000) * 1000000;
                nanosleep(&ts, NULL);
            }
            break;
        }
        case OP_YIELD: break;
        case OP_BRKPT:
            if (v->verbose)
                fprintf(stderr, "[brk] pc=0x%08x r0=%lld r1=%lld\n",
                        v->trap_addr, (long long)v->r[0], (long long)v->r[1]);
            break;
        case OP_ASSERT:
            if (RD(a) != (int64_t)imm) {
                fprintf(stderr, "abyss: assert failed at 0x%08x (%lld != %d)\n",
                        v->trap_addr, (long long)RD(a), imm);
                return ABYSS_EASSERT;
            }
            break;
        case OP_ABORT:
            fprintf(stderr, "abyss: abort at 0x%08x\n", v->trap_addr);
            v->halted = 1; v->exitcode = 134; return 134;
        case OP_TRACE:
            fprintf(stderr, "[trace] pc=0x%08x", v->trap_addr);
            for (int i = 0; i < 8; i++) fprintf(stderr, " r%d=%lld", i, (long long)v->r[i]);
            fprintf(stderr, "\n");
            break;
        case OP_DEBUG:
            fprintf(stderr, "[debug] r%d = %lld (0x%llx)\n", a,
                    (long long)RD(a), (unsigned long long)RD(a));
            break;


        /* ---------------- machine layer ---------------- */
        case OP_MRD: {                  /* r[a] = machine register imm */
            int64_t val;
            switch (imm) {
            case MREG_PC:        val = (int64_t)v->pc; break;
            case MREG_SP:        val = (int64_t)v->sp; break;
            case MREG_FP:        val = (int64_t)v->fp; break;
            case MREG_FLAGS:     val = (int64_t)v->flags; break;
            case MREG_HEAP:      val = (int64_t)v->heap; break;
            case MREG_HEAP_END:  val = (int64_t)v->heap_end; break;
            case MREG_MEMSZ:     val = (int64_t)v->memsz; break;
            case MREG_STEPS:     val = (int64_t)v->steps; break;
            case MREG_RNG:       val = (int64_t)v->rng; break;
            case MREG_PAGE:      val = (int64_t)ABYSS_PAGE; break;
            case MREG_EXITCODE:  val = (int64_t)v->exitcode; break;
            case MREG_CODE_BASE: val = (int64_t)ABYSS_CODE_BASE; break;
            case MREG_DATA_BASE: val = (int64_t)ABYSS_DATA_BASE; break;
            case MREG_NOPCODES:  val = (int64_t)OP_COUNT; break;
            case MREG_NREG:      val = (int64_t)ABYSS_NREG; break;
            case MREG_IRQ_COUNT: val = (int64_t)v->irq_count; break;
            default:             goto mreg;
            }
            RD(a) = val;
            break;
        }
        case OP_MWR: {                  /* machine register imm = r[a] */
            int64_t val = RD(a);
            switch (imm) {
            case MREG_PC:
                if (val < (int64_t)ABYSS_CODE_BASE || (uint64_t)val + 8 > v->memsz) goto segv;
                v->pc = (uint32_t)val; break;
            case MREG_SP:
                if (val < 0 || (uint64_t)val > v->memsz) goto stack_fault;
                v->sp = (uint32_t)val; break;
            case MREG_FP:
                if (val < 0 || (uint64_t)val > v->memsz) goto stack_fault;
                v->fp = (uint32_t)val; break;
            case MREG_FLAGS:  v->flags = (uint8_t)val; break;
            case MREG_HEAP:
                if (val < (int64_t)ABYSS_DATA_BASE || (uint64_t)val > v->heap_end) goto heap_fault;
                v->heap = (uint32_t)val; break;
            case MREG_HEAP_END:
                if (val < (int64_t)v->heap || (uint64_t)val + 4096 > v->memsz) goto heap_fault;
                v->heap_end = (uint32_t)val; break;
            default: goto mreg;
            }
            break;
        }
        case OP_PROT: {                 /* r[a]=addr r[b]=len imm=bits */
            int64_t addr = RD(a), len = RD(b);
            if (len <= 0) len = (int64_t)v->memsz - addr;
            if (addr < 0 || (uint64_t)(addr + len) > v->memsz) goto segv;
            if (!pg_tab(v)) goto heap_fault;
            uint32_t p0 = (uint32_t)((uint64_t)addr / ABYSS_PAGE);
            uint32_t p1 = (uint32_t)(((uint64_t)addr + (uint64_t)len - 1) / ABYSS_PAGE);
            uint8_t bits = (uint8_t)(imm & ABYSS_PROT_RWX);
            for (uint32_t p = p0; p <= p1 && p < v->npg; p++) v->pgprot[p] = bits;
            break;
        }
        case OP_ISYNC: break;           /* fetching is per step: nothing buffered */
        case OP_ISR: {                  /* r[a]=vector r[b]=handler (0 clears) */
            int64_t vec = RD(a), h = RD(b);
            if (vec < 0 || vec >= 16) goto intbad;
            if (h && ((uint64_t)h < ABYSS_CODE_BASE || (uint64_t)h + 8 > v->memsz)) goto segv;
            v->irq[vec] = h;
            break;
        }
        case OP_INT: {                  /* raise interrupt r[a] */
            int64_t vec = RD(a);
            if (vec < 0 || vec >= 16) goto intbad;
            if (!v->irq[vec]) goto intbad;
            if (!push(v, (uint64_t)v->flags)) goto stack_fault;
            if (!push(v, (uint64_t)v->pc)) goto stack_fault;
            v->irq_count++;
            v->flags = 0;
            v->pc = (uint32_t)v->irq[vec];
            break;
        }
        case OP_IRET: {                 /* return from interrupt */
            if (!pop(v, &t64)) goto stack_fault;
            v->pc = (uint32_t)t64;
            if (!pop(v, &t64)) goto stack_fault;
            v->flags = (uint8_t)t64;
            break;
        }
        case OP_CPUID: {
            int64_t val;
            switch (imm) {
            case CPUID_VERSION:   val = (int64_t)ABYSS_VERSION; break;
            case CPUID_NOPCODES:  val = (int64_t)OP_COUNT; break;
            case CPUID_NREG:      val = (int64_t)ABYSS_NREG; break;
            case CPUID_PAGE:      val = (int64_t)ABYSS_PAGE; break;
            case CPUID_MEMSZ:     val = (int64_t)v->memsz; break;
            case CPUID_FEATURES:  val = (int64_t)ABYSS_FEAT_ALL; break;
            case CPUID_CODE_BASE: val = (int64_t)ABYSS_CODE_BASE; break;
            case CPUID_DATA_BASE: val = (int64_t)ABYSS_DATA_BASE; break;
            case CPUID_INSNSZ:    val = (int64_t)ABYSS_INSN_SIZE; break;
            case CPUID_VENDOR:    val = (int64_t)0x53424853; break;  /* "SHBS" */
            default:              val = -1; break;
            }
            RD(a) = val;
            break;
        }
        case OP_RDTSC: RD(a) = (int64_t)v->steps; break;
        case OP_BRK: {                  /* heap break: r[a] new (0 = query) */
            int64_t nb = RD(a);
            if (nb == 0) { RD(a) = (int64_t)v->heap_end; break; }
            if (nb < (int64_t)v->heap || (uint64_t)nb + 4096 > v->memsz) goto heap_fault;
            RD(a) = (int64_t)v->heap_end;
            v->heap_end = (uint32_t)nb;
            break;
        }

        /* ---------------- width conversion ---------------- */
        case OP_SEXT8:  RD(a) = (int64_t)(int8_t)RD(a); break;
        case OP_SEXT16: RD(a) = (int64_t)(int16_t)RD(a); break;
        case OP_SEXT32: RD(a) = (int64_t)(int32_t)RD(a); break;
        case OP_TRUNC8:  RD(a) = (int64_t)(uint8_t)RD(a); break;
        case OP_TRUNC16: RD(a) = (int64_t)(uint16_t)RD(a); break;
        case OP_TRUNC32: RD(a) = (int64_t)(uint32_t)RD(a); break;

        default:
            fprintf(stderr, "abyss: unimplemented opcode %s at 0x%08x\n",
                    abyss_opname[op], v->trap_addr);
            return ABYSS_EILL;
        }
        continue;

    segv:
        if (v->prot_fault) {
            v->prot_fault = 0;
            fprintf(stderr, "abyss: %s at pc=0x%08x (addr=%lld)\n",
                    abyss_errstr(ABYSS_EPROT), v->trap_addr, (long long)v->r[0]);
            return ABYSS_EPROT;
        }
        fprintf(stderr, "abyss: %s at pc=0x%08x (addr=%lld)\n",
                abyss_errstr(ABYSS_ESEGV), v->trap_addr, (long long)v->r[0]);
        return ABYSS_ESEGV;
    mreg:
        fprintf(stderr, "abyss: %s at pc=0x%08x (field %d)\n",
                abyss_errstr(ABYSS_EMREG), v->trap_addr, (int)imm);
        return ABYSS_EMREG;
    intbad:
        fprintf(stderr, "abyss: %s at pc=0x%08x (vector %lld)\n",
                abyss_errstr(ABYSS_EINT), v->trap_addr, (long long)RD(a));
        return ABYSS_EINT;
    stack_fault:
        fprintf(stderr, "abyss: %s at pc=0x%08x sp=0x%x\n",
                abyss_errstr(ABYSS_ESTACK), v->trap_addr, v->sp);
        return ABYSS_ESTACK;
    heap_fault:
        fprintf(stderr, "abyss: %s at pc=0x%08x\n", abyss_errstr(ABYSS_EHEAP), v->trap_addr);
        return ABYSS_EHEAP;
    div0:
        fprintf(stderr, "abyss: %s at pc=0x%08x\n", abyss_errstr(ABYSS_EDIV), v->trap_addr);
        return ABYSS_EDIV;
    }
    (void)setf;
}
