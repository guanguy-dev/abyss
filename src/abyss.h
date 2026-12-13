/* ============================================================================
 *  ABYSS  —  Abyssal Bytecode & Yield System
 *  A register-level language that sits BELOW C.
 *
 *  ABYSS has no types, no implicit conversions, no hidden temporaries and no
 *  optimizer deciding what your code means. You get:
 *      - 16 general purpose 64-bit registers
 *      - a flat byte addressable address space
 *      - 183 explicitly encoded instructions, one file format
 *      - direct syscalls, atomics, bit level primitives
 *
 *  Encoding: every instruction is exactly 8 bytes.
 *      u16 op | u8 a | u8 b | i32 imm        (little endian)
 *  Fixed width means any address is also an instruction boundary, which is
 *  what makes hand-rolled jump tables, computed dispatch and self modifying
 *  trampolines possible without a disassembler.
 * ==========================================================================*/

#ifndef ABYSS_H
#define ABYSS_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

/* ---- image / memory layout --------------------------------------------- */
#define ABYSS_MAGIC        "ABI1"
#define ABYSS_VERSION      1u
#define ABYSS_CODE_BASE    0x00001000u          /* first instruction        */
#define ABYSS_DATA_BASE    0x00100000u          /* .data / .rodata          */
#define ABYSS_DEFAULT_MEM  (64u * 1024u * 1024u)
#define ABYSS_INSN_SIZE    8u
#define ABYSS_NREG         16

/* ---- flags -------------------------------------------------------------- */
#define ABYSS_FZ 0x01
#define ABYSS_FS 0x02
#define ABYSS_FC 0x04
#define ABYSS_FO 0x08

/* ---- trap / exit codes -------------------------------------------------- */
enum {
    ABYSS_OK        = 0,
    ABYSS_EUSAGE    = 1,
    ABYSS_EIMG      = 2,
    ABYSS_EIO       = 3,
    ABYSS_ESEGV     = 4,   /* address out of range     */
    ABYSS_EILL      = 5,   /* illegal opcode           */
    ABYSS_ESTACK    = 6,   /* stack overflow/underflow */
    ABYSS_EHEAP     = 7,   /* heap exhausted           */
    ABYSS_EDIV      = 8,   /* divide by zero           */
    ABYSS_EASSERT   = 9,
    ABYSS_ESTEPS    = 10,  /* step budget exhausted    */
    ABYSS_ESYS      = 11,
    ABYSS_EPROT     = 12,  /* page protection violation */
    ABYSS_EMREG     = 13,  /* machine register write denied / read only */
    ABYSS_EINT      = 14   /* unhandled interrupt vector  */
};

/* ---- page protection bits (PROT opcode, mprotect syscall) --------------- */
#define ABYSS_PROT_R 0x1
#define ABYSS_PROT_W 0x2
#define ABYSS_PROT_X 0x4
#define ABYSS_PROT_RWX 0x7
#define ABYSS_PAGE   4096u

/* ---- machine registers (MRD / MWR) ------------------------------------- */
enum {
    MREG_PC = 0, MREG_SP = 1, MREG_FP = 2, MREG_FLAGS = 3,
    MREG_HEAP = 4, MREG_HEAP_END = 5, MREG_MEMSZ = 6, MREG_STEPS = 7,
    MREG_RNG = 8, MREG_PAGE = 9, MREG_EXITCODE = 10,
    MREG_CODE_BASE = 11, MREG_DATA_BASE = 12, MREG_NOPCODES = 13,
    MREG_NREG = 14, MREG_IRQ_COUNT = 15
};

/* ---- cpuid fields ------------------------------------------------------- */
enum {
    CPUID_VERSION = 0, CPUID_NOPCODES = 1, CPUID_NREG = 2, CPUID_PAGE = 3,
    CPUID_MEMSZ = 4, CPUID_FEATURES = 5, CPUID_CODE_BASE = 6,
    CPUID_DATA_BASE = 7, CPUID_INSNSZ = 8, CPUID_VENDOR = 9
};

/* feature bits reported by cpuid #5 */
#define ABYSS_FEAT_PROT   0x01   /* page protection        */
#define ABYSS_FEAT_IRQ    0x02   /* interrupt vectors      */
#define ABYSS_FEAT_SVC    0x04   /* raw system call        */
#define ABYSS_FEAT_MREG   0x08   /* machine registers      */
#define ABYSS_FEAT_BRK    0x10   /* heap break control     */
#define ABYSS_FEAT_TSC    0x20   /* deterministic cycle counter */
#define ABYSS_FEAT_ALL    0x3F

/* ============================================================================
 *  THE INSTRUCTION SET
 *  X(name) builds the enum, the disassembler and the assembler mnemonic table
 *  from a single source of truth, so they can never drift apart.
 * ==========================================================================*/
#define ABYSS_OPCODE_LIST \
    X(NOP) X(HALT) X(RET) X(CALL) X(CALLR) X(ENTER) X(LEAVE)                  \
    X(JMP) X(JZ) X(JNZ) X(JL) X(JLE) X(JG) X(JGE) X(JE) X(JNE) X(JMPR) X(JTAB)\
    X(MOV) X(MOVI) X(MOVQ) X(SWAP) X(XCHG) X(LEA)                            \
    X(CMOVZ) X(CMOVNZ) X(CMOVL) X(CMOVG) X(CMOVGE) X(CMOVLE)                 \
    X(LOAD) X(LOAD8) X(LOAD16) X(LOAD32) X(LOAD64)                           \
    X(LOADS8) X(LOADS16) X(LOADS32)                                          \
    X(STORE) X(STORE8) X(STORE16) X(STORE32) X(STORE64)                      \
    X(ADD) X(ADDQ) X(SUB) X(SUBQ) X(MUL) X(MULQ) X(DIV) X(DIVU) X(MOD) X(MODU)\
    X(ADDU) X(SUBU) X(MULU) X(NEG) X(ABS) X(MIN) X(MINQ) X(MAX) X(MAXQ)      \
    X(ADC) X(SBB) X(INC) X(DEC)                                              \
    X(AND) X(ANDQ) X(OR) X(ORQ) X(XOR) X(XORQ) X(NOT)                        \
    X(SHL) X(SHLQ) X(SHR) X(SHRQ) X(SAR) X(SARQ)                             \
    X(ROL) X(ROR) X(ROLQ) X(RORQ) X(BSWAP) X(CLZ) X(CTZ) X(POPCNT)           \
    X(BT) X(BTS) X(BTR) X(BSF) X(BSR)                                        \
    X(CMP) X(CMPQ) X(TST) X(SETZ) X(SETNZ) X(SETL) X(SETG) X(SETLE) X(SETGE) \
    X(PUSH) X(POP) X(PUSHF) X(POPF) X(PUSHALL) X(POPALL)                     \
    X(DUP) X(OVER) X(ROT) X(DROP) X(PICK)                                    \
    X(ALLOC) X(FREE) X(REALLOC) X(HEAPINFO)                                  \
    X(MEMCPY) X(MEMSET) X(MEMMOVE) X(MEMCMP) X(MEMSWAP) X(MEMREV)            \
    X(STRLEN) X(STRCMP) X(STRCMPN) X(STRCPY) X(STRCPYN) X(STRCAT)            \
    X(STRCHR) X(STRRCHR) X(STRSTR) X(STRLWR) X(STRUPR) X(ATOI) X(ITOA)       \
    X(FADD) X(FSUB) X(FMUL) X(FDIV) X(FNEG) X(FABS) X(FMIN) X(FMAX)          \
    X(FSQRT) X(FFLOOR) X(FCEIL) X(FROUND) X(FTRUNC) X(FCMP) X(FTOI) X(ITOF)  \
    X(FTOF)                                                                  \
    X(CAS) X(XADD) X(XCHGA) X(FENCE) X(ATOMLOAD) X(ATOMSTORE) X(SPIN)        \
    X(NEWT) X(GETT) X(SETT) X(LENT) X(DELT) X(TABSZ)                         \
    X(SYS) X(RAND) X(SEED) X(TIME) X(CLOCK) X(SLEEP) X(YIELD)                \
    X(BRKPT) X(ASSERT) X(ABORT) X(TRACE) X(DEBUG)                            \
    X(SEXT8) X(SEXT16) X(SEXT32) X(TRUNC8) X(TRUNC16) X(TRUNC32)             \
    X(MRD) X(MWR) X(SVC) X(PROT) X(ISYNC) X(ISR) X(INT) X(IRET)              \
    X(CPUID) X(RDTSC) X(BRK)

typedef enum {
#define X(n) OP_##n,
    ABYSS_OPCODE_LIST
#undef X
    OP_COUNT
} AbyssOp;

extern const char *const abyss_opname[OP_COUNT];
extern const char abyss_opflags[OP_COUNT];   /* 1 = reads imm as code target */

/* ---- syscall numbers ---------------------------------------------------- */
enum {
    SYS_EXIT = 0, SYS_WRITE = 1, SYS_READ = 2, SYS_OPEN = 3, SYS_CLOSE = 4,
    SYS_LSEEK = 5, SYS_TIME = 6, SYS_CLOCK = 7, SYS_SLEEP = 8,
    SYS_WRITEI = 9, SYS_WRITEH = 10, SYS_ARGV = 11, SYS_UNLINK = 12,
    SYS_GETENV = 13, SYS_ABORT = 14, SYS_WRITEF = 15,
    /* the machine layer */
    SYS_BRK = 16, SYS_MPROTECT = 17, SYS_TICKS = 18, SYS_CPUID = 19
};

/* ---- on disk image ------------------------------------------------------ */
#pragma pack(push, 1)
typedef struct {
    uint32_t addr;
    uint32_t name_off;
} AbyssSymRec;

typedef struct {
    char     magic[4];
    uint32_t version;
    uint32_t code_off;
    uint32_t code_len;
    uint32_t data_off;
    uint32_t data_len;
    uint32_t entry;
    uint32_t nsyms;
    uint32_t names_len;
    uint32_t flags;
} AbyssImageHdr;
#pragma pack(pop)

typedef struct {
    uint8_t      *code;
    uint32_t      code_len;
    uint8_t      *data;
    uint32_t      data_len;
    uint32_t      entry;
    uint32_t      nsyms;
    AbyssSymRec  *syms;
    char         *names;
    uint32_t      names_len;
} AbyssImage;

/* ---- virtual machine ---------------------------------------------------- */
typedef struct {
    uint8_t  *mem;
    uint32_t  memsz;
    int64_t   r[ABYSS_NREG];
    uint32_t  pc;
    uint32_t  sp;
    uint32_t  fp;
    uint32_t  heap;
    uint32_t  heap_end;
    uint8_t   flags;
    uint8_t   halted;
    int       exitcode;
    uint64_t  steps;
    uint64_t  max_steps;
    uint32_t  entry;
    uint32_t  trap_addr;
    int       verbose;

    /* vm level dictionary: handles are small integers */
    void    **tables;
    uint32_t  ntables;
    uint32_t  captables;

    /* machine layer */
    uint8_t  *pgprot;        /* one byte per 4 KiB page, NULL = no protection */
    uint32_t  npg;
    int       prot_fault;    /* set by the helpers when a page denies access */
    int64_t   irq[16];       /* interrupt vectors, 0 = unhandled */
    uint64_t  irq_count;

    uint64_t  rng;
    int       argc;
    char    **argv;
} AbyssVM;

/* vm.c */
int  abyss_vm_init(AbyssVM *v, uint32_t memsz);
void abyss_vm_free(AbyssVM *v);
int  abyss_vm_load(AbyssVM *v, const AbyssImage *img);
int  abyss_vm_run(AbyssVM *v);
const char *abyss_errstr(int code);

/* image.c */
int  abyss_image_read(const char *path, AbyssImage *img, char *err, size_t errsz);
int  abyss_image_write(const char *path, const AbyssImage *img,
                       char *err, size_t errsz);
void abyss_image_free(AbyssImage *img);
int  abyss_image_find(const AbyssImage *img, const char *name);
int  abyss_image_merge(AbyssImage *out, const AbyssImage *lib, const AbyssImage *prog);

/* asm.c */
typedef struct {
    const char *in_path;
    const AbyssImage *lib;
    int   debug;
    int   warn;
} AbyssAsmOpts;

int abyss_assemble(const char *path, const AbyssImage *lib, AbyssImage *out,
                   char *err, size_t errsz, int verbose);

void abyss_disasm(const AbyssImage *img, FILE *out, uint32_t from, uint32_t to);

#endif /* ABYSS_H */
