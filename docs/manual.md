# ABYSS manual

Everything in this document is implemented. If it is not written here, it does
not exist.

---

## 1. Model

ABYSS is a load-and-store machine with a flat byte address space.

* 16 general purpose 64-bit registers `r0`..`r15`.
* A program counter, a stack pointer, a frame pointer, a flags byte.
* Memory is one array. Code, data, heap and stack all live in it, and all of
  them are addressable. There is no protection between them: that is your job.
* Every instruction is 8 bytes, so every instruction boundary is also a valid
  address. You can build jump tables by hand, patch a call target at run time,
  or compute an address from a label and a stride.

There are no types. A byte is a byte; whether you treat it as `char`, `int32`
or the low half of a double is decided by which instruction you use on it.

## 2. Encoding

```
byte 0..1   opcode     u16 little endian
byte 2      a          register index for the first operand
byte 3      b          register index for the second operand
byte 4..7   imm        i32 little endian
```

Unused bytes are zero. `imm` is sign extended to 64 bits wherever it is used as
an integer. Where it is used as an address it is used as an unsigned 32-bit
value.

## 3. Registers and flags

| register | role |
|---|---|
| `r0..r3` | arguments on entry, `r0` holds the result |
| `r0..r5` | volatile: a called function may destroy these |
| `r6..r13` | callee saved: a function must leave them as it found them |
| `r14` | free scratch for the programmer |
| `r15` | reserved: the assembler parks it around indexed and absolute memory accesses |

Flags live in one byte: `Z` (zero), `S` (sign), `C` (carry), `O` (overflow).
`cmp`, `cmpq`, `fcmp` and `tst` write them; the conditional jumps read them.

```
cmp  r0, #10
jl   small          ; signed r0 < 10
jge  big            ; signed r0 >= 10
```

## 4. Memory map

```
0x00000000  unmapped, the first page always traps
0x00001000  code segment starts here
0x00100000  data segment starts here
   ...      heap: bump pointer, grows up from the end of the data segment
   ...      stack: starts at the top of the address space, grows down
```

The default address space is 64 MiB. `-m 256` gives you 256 MiB.

`alloc` returns zeroed memory; the 16 bytes in front of the block hold its size.
`realloc` copies forward. `free` is a no-op — the heap is a bump allocator, and
that is a documented property, not an oversight.

## 5. Source syntax

### Comments

```
; everything after a semicolon
// or after a double slash
```

### Labels

```
main:                       ; a label at the current code address
.func main                  ; declares a function (exported in the symbol table)
.end                        ; optional, purely cosmetic
```

A label may be defined before or after the instruction that refers to it; the
assembler is two-pass.

### Data directives

| directive | meaning |
|---|---|
| `.data name "text"` | NUL terminated string at `name` |
| `.ascii name "text"` | raw bytes, no terminator |
| `.data name` | define the label only, emit nothing |
| `.byte name v1, v2, ...` | 8-bit values (name optional) |
| `.word` / `.dw` | 16-bit values |
| `.dword` / `.dd` | 32-bit values |
| `.quad` / `.dq` | 64-bit values, e.g. `.quad f_half 0x3FE0000000000000` |
| `.space name N` | N zeroed bytes |
| `.align N` | pad the data segment to a multiple of N |
| `.const NAME value` | numeric constant, usable as `#NAME` |

A value list can continue on the next line: put the name on the first line and
write the remaining values with a bare `.byte 1, 2, 3`.

### Macros

```asm
.macro SAVE reg
    push %1
.endmacro

.macro LOOP_N n
    mov r7, %1
%%top:
    sub r7, #1
    cmp r7, #0
    jg  %%top
.endmacro
```

* `%1` .. `%8` are the arguments.
* `%%label` expands to a unique label per expansion, so a macro body can loop
  without colliding with a second use of the same macro.
* Macros are textual and expand before the first pass, in place, in order.
* Nesting is supported to depth 32.

## 6. Operands

| form | example | notes |
|---|---|---|
| register | `r7` | `r0`..`r15` |
| immediate | `#42`, `#-7`, `#0x1F`, `#'A'`, `#NAME` | 32-bit, sign extended |
| symbol / address | `$msg`, `$msg+8` | resolved to an absolute address |
| memory, base | `[r2]` | |
| memory, base+disp | `[r2+16]`, `[r2-8]` | disp is 32-bit |
| memory, base+index | `[r2+r4]` | lowered onto `r15` |
| memory, absolute | `[$msg]` | lowered onto `r15` |
| memory, symbol+index | `[$buf + r0]` | lowered onto `r15` |

Because `r15` is used to lower the last three forms, **never keep a live value
in `r15`**. The assembler saves and restores it around each such access, so the
instruction itself is safe; but if you wrote a value there before, it survives —
what you must not do is expect `r15` to hold something *during* the access.

## 7. Writing instructions

The assembler understands the 183 mnemonics directly, plus a small amount of
sugar that always expands to a fixed, predictable sequence.

### Moves

```asm
mov  r0, r1          ; register to register          -> MOV
mov  r0, #7          ; immediate                     -> MOVI
mov  r0, $msg        ; address                       -> MOVI
mov  r0, [r1+8]      ; load 64-bit                   -> LOAD
movq r0, r1          ; explicit 64-bit move
lea  r0, $msg        ; address (same as mov r0,$msg)
```

### Loads and stores

```asm
ld   r0, [r1]        ; 64-bit
ld32 r0, [r1]        ; zero extended 32-bit
ld16 r0, [r1]
ld8  r0, [r1]
lds8 r0, [r1]        ; sign extended
lds16, lds32
st   [r1], r0        ; 64-bit store
st32 [r1], r0
st16, st8
```

The explicit opcodes `load`, `load8` … `store64` are always available and take
the same `rA, [rB+imm]` shape.

### Arithmetic

```asm
add r0, r1      ; r0 += r1
add r0, #5      ; r0 += 5        (ADDQ)
sub, mul        ; same pattern
div r0, r1      ; signed, traps on zero
divu, mod, modu
neg r0          ; two's complement
abs r0
min r0, r1      ; signed
max r0, #9      ; MAXQ
inc r0
dec r0
```

Three-operand form compiles to a move plus a binary op:

```asm
add r3, r0, r3      ; r3 = r0 + r3
sub r4, r1, #16     ; r4 = r1 - 16
```

### Bits

```asm
and r0, r1      and r0, #0xFF
or, xor, not
shl r0, r1      shl r0, #3      ; SHLQ
shr, sar        ; logical and arithmetic right shift
rol, ror        ; also rolq / rorq with an immediate
bt  r0, r1      ; r0 = bit r1 of r0
bts r0, r1      ; set
btr r0, r1      ; clear
bsf, bsr, clz, ctz, popcnt, bswap
```

### Comparison and conditionals

```asm
cmp r0, #10
je  target          ; equal
jne target
jl, jle, jg, jge    ; signed
jz, jnz             ; explicit flag tests
setz r0             ; r0 = 1 if the last compare was equal
setnz, setl, setg, setle, setge
cmovz r0, r1        ; conditional move
```

### Stack

```asm
push r0
pop  r0
pushall             ; r0..r15
popall
dup drop over rot   ; stack shuffles
pick r2, 1          ; r2 = the second word from the top
enter r7, 32        ; frame with 32 zeroed local bytes, r7 = frame base
leave r7
```

`pick` counts from the stack pointer upward: `pick r0, 0` is the word that
`pop` would return, `pick r0, 1` the one after it.

### Calls

```asm
call func           ; absolute
call r3             ; indirect through a register
ret
```

`call` pushes the address of the next instruction and jumps. `ret` pops it. That
is the whole calling convention contract.

### Implicit-register helpers

These operate on fixed registers, because doing so is what makes them one
instruction:

```asm
strlen              ; r0 = length of the string at r0
strcmp              ; r0 = a - b at the first difference
strcpy              ; r0 = dst
strcat, strchr, strrchr, strstr, strlwr, strupr, atoi
itoa                ; r0 = value, r1 = buffer, r2 = base -> r0 = digit count
memcpy              ; r0 = dst, r1 = src, r2 = len
memset, memmove, memcmp, memswap
memrev              ; r0 = ptr, r1 = len
heapinfo            ; r0 = heap, r1 = limit, r2 = free
```

You may also write `strlen r5`, which the assembler turns into
`mov r0, r5 ; strlen ; mov r5, r0`.

### Floating point

Doubles live in the raw 64 bits of a register. There is no separate register
file and no implicit conversion:

```asm
itof r1, r0         ; r1 = (double) r0
fadd r1, r2
fsqrt r1
ftoi r3, r1         ; r3 = (int64) r1
fcmp r1, r2
jg   bigger
```

`fneg fabs fmin fmax fsqrt ffloor fceil fround ftrunc ftof` are all
single-instruction.

Loading a constant:

```asm
.quad  f_half 0x3FE0000000000000
       ld r1, [$f_half]
```

### Atomics, tables, system

```asm
cas   r0, r1, r2    ; r0 = address, r1 = expected, r2 = new -> r0 = old
xadd  r0, r1
xchga r0, r1
atomload r0, [r1]
atomstore r0, [r1]

newt  r0            ; r0 = table handle
sett  r0, r1, 4     ; table[r1][4] = r0
gett  r0, r1, 4
lent  r0, r1

sys   1             ; r1 = fd, r2 = buffer, r3 = length
svc                 ; same table, number in r0, arguments r1..r3

brk   r0            ; r0 = new heap break, returns the old one (0 = query)
mrd   r0, 1         ; r0 = machine register 1 (sp)
mwr   r0, 1         ; sp = r0
cpuid r0, 5         ; r0 = feature bits
rdtsc r0            ; r0 = instructions retired so far
rand  r0, r1        ; r0 = random in [0, r1)
seed  r0
time  r0
clock r0
sleep r0
```

### The machine layer

Eleven instructions address the machine rather than the data:
`mrd`, `mwr` (machine registers — `pc`, `sp`, `fp`, `flags`, `heap`,
`heap_end`, and read-only counters), `prot` (page permissions, 1 = read,
2 = write, 4 = execute), `isr` / `int` / `iret` (sixteen trap vectors),
`svc` (raw system call), `cpuid`, `rdtsc`, `brk`, `isync`.

```asm
    mov  r0, #0x2000        ; a page of the data segment
    mov  r1, #4096
    prot r0, r1, 1          ; read only: any store now traps 12

    mov  r0, #3             ; install vector 3
    mov  r1, #trap3
    isr  r0, r1
    mov  r0, #3
    int  r0                 ; push flags, push pc, jump
```

Full reference, including which fields are writable and which paths enforce
page permissions: [`MACHINE.md`](MACHINE.md).

The assembler also takes a raw cell when a mnemonic is not enough:

```asm
    .insn mrd, r0, 0, 1     ; exactly these 8 bytes
    .insn 47, 3, 0, 8       ; or the opcode number
```

## 8. Calling convention

```
arguments        r0, r1, r2, r3
result           r0
volatile         r0 .. r5
callee saved     r6 .. r13
reserved         r15  (assembler scratch, restored around each use)
stack            grows downward, 8-byte slots, `push`/`pop` only
```

A function that needs more than four arguments pushes the rest, or passes a
pointer to a struct-like block of memory — the machine does not care.

A complete example, integer square root by the bit-by-bit restoring method:

```asm
.func isqrt                    ; r0 = n -> r0 = floor(sqrt(n))
    mov  r1, #0                ; result
    mov  r2, #1
    shl  r2, #30               ; bit = 1 << 30
loop:
    cmp  r2, #0
    je   done
    mov  r3, r1
    add  r3, r2
    cmp  r0, r3
    jl   skip
    sub  r0, r3
    shr  r1, #1
    add  r1, r2
    jmp  next
skip:
    shr  r1, #1
next:
    shr  r2, #2
    jmp  loop
done:
    mov  r0, r1
    ret
```

## 9. Syscalls

`sys n` with the call number as its operand. Arguments in `r1..r4`, result in
`r0`. The full table is at the end of `docs/ISA.md`.

```asm
    mov r1, #1          ; stdout
    mov r2, $msg
    mov r3, #13
    sys 1               ; write
```

## 10. Toolchain

```
abyss run   <src.ab> [-l lib.abi] [-o obj.abi] [--steps N] [-m MB] [-v] [-- args]
abyss build <src.ab> [-l lib.abi] -o <out.abi>
abyss lib   <src.ab> <out.abi>          build a library image
abyss dis   <file.abi> [from] [len]     disassemble, resolving symbols
abyss info  <file.abi>
abyss sym   <file.abi> [substring]
abyss ops                               print the instruction set
```

`-l` links a library image: its code lands at `0x1000`, its data at `0x100000`,
and the program is assembled *after* it with the library symbols already in the
table. Program code therefore starts higher in memory, which is why an
`abyss info` on a linked image shows a large `entry`.

## 11. Traps

| code | meaning |
|---:|---|
| 0 | clean exit |
| 2 | bad image |
| 4 | address out of range |
| 5 | illegal opcode |
| 6 | stack fault |
| 7 | heap exhausted |
| 8 | divide by zero |
| 9 | assertion failed |
| 10 | step budget exhausted |
| 12 | protection fault (page permission) |
| 13 | machine register is read only |
| 14 | unhandled interrupt vector |

The VM prints the faulting `pc` and address and returns the code, so a program
can be run inside a test harness without killing the harness.

## 12. Gotchas worth knowing before you debug

* **32-bit immediates.** `mov r0, #0xDEADBEEF` sign-extends to
  `0xFFFFFFFFDEADBEEF`. For a full 64-bit pattern use `.quad` plus a load.
* **`r15` is the assembler's.** Indexed and absolute memory operands survive it
  around each access, but nothing else does.
* **`alloc` never frees.** Loops that allocate need to reuse a buffer.
* **`ld` is 64-bit.** Reading a 4-byte `int` with `ld` pulls in the next four
  bytes; use `ld32`.
* **Labels are global.** Two functions cannot both define `loop:`. Use the
  function name as a prefix, or `%%label` inside a macro.
* **`cmp` sets flags, `tst` sets only Z.** `tst r0, r1` followed by `jl` is
  meaningless.
