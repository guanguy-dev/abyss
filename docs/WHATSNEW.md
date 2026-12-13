# What changed in 2.0

## The library: 113 356 → 220 765 functions

`tools/genlib2.py` adds eighteen families, 107 430 functions, every one with
its own body and its parameters baked into the instruction stream:

| family | count | what it is |
|---|---:|---|
| `mix2_*` | 16 384 | two stage shift/multiply avalanche |
| `affine_*` | 16 384 | `x*a + b`, both constants baked in |
| `poly2_*` | 16 384 | `a*x*x + b` |
| `wrap_*` | 16 384 | reduce into `[0, N)` with the modulus baked in |
| `rangefold_*` | 8 190 | fold a value into `[N, 3N]` |
| `satmul_*` | 8 192 | multiply then saturate, never wraps |
| `thresh_*` | 8 192 | branch free `x >= N` |
| `scaleq_*` | 7 808 | multiply by `n / 2^s` as a shift |
| `ema_*` | 4 096 | exponential moving average |
| `dot_*` | 1 024 | dot product over a fixed length |
| `bn_*` | 1 024 | limb wise big integer add/sub/or/xor |
| `geo_scale_*` | 1 024 | squared distance scaled by a constant |
| `paritymask_*` | 1 024 | parity of a masked value |
| `unit_conv_*` | 512 | linear conversion with a baked ratio |
| `fir_*` | 256 | multiply accumulate over N taps |
| `gray8_*` | 256 | binary to Gray code |
| `mask_*` | 248 | keep the low N bits |
| `revb_*` | 48 | byte reverse plus shift |

Every generated instruction is checked before assembly by
`tools/validate_ab.py`: mnemonic exists, operand shape matches the encoding,
registers are `r0..r15`, immediates fit 32 bits, every branch target resolves,
`.func` names are unique.

## The machine layer: 183 → 194 opcodes

| opcode | operands | effect |
|---|---|---|
| `mrd` | `rA, field` | read a machine register: `pc`, `sp`, `fp`, `flags`, `heap`, `heap_end`, `memsz`, `steps`, `rng`, `page`, `exitcode`, bases, counts |
| `mwr` | `rA, field` | write one (`pc`, `sp`, `fp`, `flags`, `heap`, `heap_end`); anything else traps 13 |
| `prot` | `rA, rB, bits` | page permissions over a range: 1 read, 2 write, 4 execute |
| `isr` | `rA, rB` | install trap handler for vector 0..15 |
| `int` | `rA` | raise vector: push flags, push pc, jump |
| `iret` | — | pop pc, pop flags |
| `svc` | — | raw syscall, number in `r0` |
| `cpuid` | `rA, field` | machine description, including feature bits |
| `rdtsc` | `rA` | instructions retired — deterministic, not wall clock |
| `brk` | `rA` | move the heap break, return the old one |
| `isync` | — | fetch barrier |

New traps: **12** protection fault, **13** read-only machine register, **14**
unhandled interrupt.

New syscalls: **16** `brk`, **17** `mprotect`, **18** `ticks`, **19** `cpuid`.

New assembler directive: `.insn <mnemonic|number>, a, b, imm` emits one raw
8-byte cell.

Page permission checks sit on instruction fetch, the load family, the store
family, `push` and `pop`; the bulk block opcodes predate the page table and are
not checked. A program that never calls `prot` allocates no page table and pays
nothing.

## Tests and examples

* `tests/machine.ab` — cpuid, `mrd`/`mwr`, `rdtsc`, `brk`, `prot` + `mprotect`,
  `isr`/`int`/`iret`, `svc`; expected output in `tests/machine.expected`.
* `examples/machine.ab` — the same primitives in one readable program.
* `docs/MACHINE.md` — the reference for all of it.
