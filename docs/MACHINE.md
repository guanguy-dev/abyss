# The machine layer

ABYSS always claimed to sit one layer below C. Until now that claim stopped at
the instruction set: you named registers, but the machine itself — its program
counter, its page permissions, its trap vectors — was not addressable. This
document covers the eleven instructions that close that gap, and the four
syscalls behind them.

Everything here is optional. A program that never touches `prot`, `isr` or
`svc` runs exactly as it did before, with no extra cost: page permission checks
are bypassed entirely until the first `prot` allocates the page table.

---

## Machine registers — `mrd` / `mwr`

```
mrd  r0, 1          ; r0 = sp
mwr  r0, 1          ; sp = r0
```

| field | name | read | write |
|---:|---|---|---|
| 0 | `pc` | next instruction address | yes, must be inside the code segment |
| 1 | `sp` | stack pointer | yes |
| 2 | `fp` | frame pointer | yes |
| 3 | `flags` | Z/S/C/O bits | yes |
| 4 | `heap` | current bump pointer | yes, must be `>= data_base` and `<= heap_end` |
| 5 | `heap_end` | heap ceiling | yes, must be `>= heap` and leave 4 KiB below memory top |
| 6 | `memsz` | address space size | read only |
| 7 | `steps` | instructions executed | read only |
| 8 | `rng` | PRNG state | read only |
| 9 | `page` | page size (4096) | read only |
| 10 | `exitcode` | current exit code | read only |
| 11 | `code_base` | 0x1000 | read only |
| 12 | `data_base` | 0x100000 | read only |
| 13 | `nopcodes` | 194 | read only |
| 14 | `nreg` | 16 | read only |
| 15 | `irq_count` | interrupts taken | read only |

Writing a read-only field traps with code **13** (`machine register is read
only`) instead of silently doing nothing.

Because `pc` is writable, computed dispatch does not need `jmp rN` any more:

```
    mov  r0, #0x2040
    mwr  r0, 0            ; jump, exactly like mov pc, r0
```

`sp` is writable for hand-built frames — a coroutine switch is `mrd`/`mwr` of
`sp`, `fp` and `pc` and nothing else:

```
.func swap_context        ; r0 = save area, r1 = restore area
    mrd  r2, 1
    st   [r0 + 0], r2
    mrd  r2, 2
    st   [r0 + 8], r2
    mrd  r2, 0
    st   [r0 + 16], r2
    ld   r2, [r1 + 0]
    mwr  r2, 1
    ld   r2, [r1 + 8]
    mwr  r2, 2
    ld   r2, [r1 + 16]
    mwr  r2, 0            ; resumes the other context here
    ret
```

---

## Page permissions — `prot`

```
    mov  r0, #0x1000      ; address
    mov  r1, #0x2000      ; length in bytes (0 or negative = to the end)
    prot r0, r1, 7        ; 1 = read, 2 = write, 4 = execute
```

`prot` allocates the page table on first use (4 KiB granularity, one byte per
page, reset to `rwx` everywhere) and then sets the given bits over the range.

```asm
; make the code segment read + execute, so nothing can rewrite it
    mov  r0, #0x00001000
    mov  r1, #0
    prot r0, r1, 5

; make the stack non-executable
    mov  r0, #0x03F00000
    mov  r1, #0
    prot r0, r1, 3
```

Enforcement is on the paths that matter: instruction fetch (needs `x`), the
load family (needs `r`), the store family, `push` and `pop` (need `w`). A
violation traps with code **12**, printing the address, and never touches
memory. The bulk opcodes (`memcpy`, `memset`, `strcpy`, the float loads) are not
checked — they move data through paths that predate the page table, which is
documented rather than hidden.

The same thing from a syscall: `mprotect` (17), `r1 = addr`, `r2 = len`,
`r3 = bits`, result `0` or `-1`.

`prot` costs nothing until you use it: with no page table allocated every
access check short-circuits.

---

## Interrupts — `isr` / `int` / `iret`

Sixteen vectors, `0..15`. A vector holds a handler address, or 0 for "not
installed".

```asm
    mov  r0, #3                 ; vector 3
    mov  r1, #handler           ; address
    isr  r0, r1

    mov  r0, #3
    int  r0                     ; raise vector 3
    ; execution continues here after iret

handler:
    ; flags and return address are on the stack, in that order
    mov  r0, #1
    sys  9                      ; writei: print "1"
    iret                        ; pops pc, pops flags
```

`int` pushes the flags, pushes the return address, clears the flags and jumps to
the handler. `iret` unwinds it. Registers are *not* saved for you: a handler
that uses `r0..r5` must push them itself, which is what any real trap entry
stub does.

Raising a vector with no handler traps with code **14**; so does a vector
outside `0..15`. `mrd rN, 15` counts the interrupts taken.

---

## Raw system calls — `svc`

`sys N` takes its number from the instruction stream and has sixteen allowed
values. `svc` takes the number from `r0` and passes everything else through:

```
    mov  r0, #1        ; write
    mov  r1, #1        ; fd = stdout
    mov  r2, #msg
    mov  r3, #6
    svc                ; r0 = bytes written
```

The whole syscall table is reachable this way, including the machine layer:

| # | name | arguments | result |
|---:|---|---|---|
| 16 | `brk` | r1 = new break (0 = query) | r0 = previous break |
| 17 | `mprotect` | r1 = addr, r2 = len, r3 = bits | r0 = 0, or -1 |
| 18 | `ticks` | — | r0 = instructions executed |
| 19 | `cpuid` | r1 = field | r0 = machine description field |

Numbers outside the table still fail the same way `sys` does (`syscall error`,
exit 11).

---

## Machine description — `cpuid`

```
    mov  r0, #1
    cpuid r0, 4          ; r0 = address space size
```

| field | value |
|---:|---|
| 0 | image version |
| 1 | opcode count (194) |
| 2 | registers (16) |
| 3 | page size (4096) |
| 4 | address space size |
| 5 | feature bits: `1` prot, `2` irq, `4` svc, `8` mreg, `16` brk, `32` tsc |
| 6 | code base (0x1000) |
| 7 | data base (0x100000) |
| 8 | instruction size (8) |
| 9 | vendor word |
| other | -1 |

Portable code should branch on field 5 instead of assuming this build has the
machine layer.

---

## Cycles — `rdtsc`

```
    rdtsc r0             ; r0 = instructions executed so far
    ...
    rdtsc r1
    sub   r1, r0         ; instructions spent in the block
```

Deliberately not the wall clock: the same program gives the same number every
run, which makes it usable inside a benchmark harness and inside tests.

---

## The heap break — `brk`

ABYSS allocates by bumping `heap` upward through the block headers; `free` is a
no-op. `brk` moves the ceiling instead:

```asm
    mrd  r0, 5           ; current ceiling
    mov  r1, r0
    sub  r1, #0x100000   ; give 1 MiB of it back to the stack
    mwr  r1, 5

    mrd  r2, 5           ; the ceiling, or use brk (syscall 16)
    mov  r3, #0
    brk  r3              ; same thing through the opcode: returns the old value
```

`brk` with a value below `heap` or within 4 KiB of the top of memory traps with
code **7** (heap exhausted).

---

## Emitting raw cells — `.insn`

The assembler has an escape hatch for encodings a mnemonic does not cover:

```asm
    .insn mrd, r0, 0, 1      ; mnemonic, a, b, imm
    .insn 47, 3, 0, 8        ; or the opcode number directly
```

One directive, one 8-byte cell. Useful for generating instructions at build
time, for patch tables, and for writing tests that assert the encoding itself.

---

## What this does *not* give you

* No memory protection against the bulk opcodes, no guard pages, no `mmap` of
  file-backed pages: the address space is still one flat 64 MiB array.
* No preemption. `int` is synchronous — a program raises it, nothing else can.
  The atomic opcodes are still single core.
* No user/kernel split. `prot` protects you from your own code, not from the
  program you are running.
* Page permissions live in the VM, so an image carries no permission metadata;
  a program that wants a protected layout sets it up at startup.
