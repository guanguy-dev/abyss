# ABYSS instruction set

194 opcodes. Every instruction is exactly 8 bytes:

```
u16 op | u8 a | u8 b | i32 imm      (little endian)
```

`rA` is the register encoded in byte `a`, `rB` the register in byte `b`.
`imm` travels in the trailing 32-bit field and is sign extended.

## Control flow

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 0 | `nop` | — | do nothing |
| 1 | `halt` | rA | stop the machine, exit code = rA |
| 2 | `ret` | — | return to the address on top of the stack |
| 3 | `call` | addr | push pc, jump to an absolute code address |
| 4 | `callr` | rA | push pc, jump to the address in rA |
| 5 | `enter` | rA, imm | push fp, fp = sp, reserve imm zeroed bytes, rA = frame base |
| 6 | `leave` | rA | sp = fp, pop fp |
| 7 | `jmp` | addr | unconditional jump |
| 8 | `jz` | addr | jump if zero flag |
| 9 | `jnz` | addr | jump if zero flag clear |
| 10 | `jl` | addr | jump if sign flag (signed less) |
| 11 | `jle` | addr | jump if sign or zero (signed <= |
| 12 | `jg` | addr | jump if neither sign nor zero (signed >) |
| 13 | `jge` | addr | jump if sign clear (signed >=) |
| 14 | `je` | addr | jump if equal |
| 15 | `jne` | addr | jump if not equal |
| 16 | `jmpr` | rA | jump to the address in rA |
| 17 | `jtab` | rA, table | jump through a table of 64-bit addresses at `table + rA*8` |
| 18 | `brkpt` | — | debugger breakpoint (prints with -v) |
| 19 | `assert` | rA, imm | trap unless rA == imm |
| 20 | `abort` | — | abort the process with 134 |
| 21 | `trace` | — | dump the first eight registers |
| 22 | `debug` | rA | print rA to stderr |

## Data movement

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 23 | `mov` | rA, rB | rA = rB |
| 24 | `movi` | rA, imm | rA = sign-extended 32-bit immediate |
| 25 | `movq` | rA, rB | rA = rB (64-bit move, explicit width) |
| 26 | `swap` | rA, rB | exchange two registers |
| 27 | `xchg` | rA, rB | exchange two registers (alias of SWAP) |
| 28 | `lea` | rA, imm | rA = address constant |
| 29 | `cmovz` | rA, rB | rA = rB if zero flag |
| 30 | `cmovnz` | rA, rB | rA = rB if zero flag clear |
| 31 | `cmovl` | rA, rB | rA = rB if sign flag |
| 32 | `cmovg` | rA, rB | rA = rB if greater (signed) |
| 33 | `cmovge` | rA, rB | rA = rB if greater or equal |
| 34 | `cmovle` | rA, rB | rA = rB if less or equal |

## Memory

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 35 | `load` | rA, [rB+imm] | rA = 64-bit word at rB+imm |
| 36 | `load8` | rA, [rB+imm] | rA = zero-extended byte |
| 37 | `load16` | rA, [rB+imm] | rA = zero-extended halfword |
| 38 | `load32` | rA, [rB+imm] | rA = zero-extended word |
| 39 | `load64` | rA, [rB+imm] | rA = 64-bit word |
| 40 | `loads8` | rA, [rB+imm] | rA = sign-extended byte |
| 41 | `loads16` | rA, [rB+imm] | rA = sign-extended halfword |
| 42 | `loads32` | rA, [rB+imm] | rA = sign-extended word |
| 43 | `store` | rA, [rB+imm] | 64-bit store of rA |
| 44 | `store8` | rA, [rB+imm] | store the low byte of rA |
| 45 | `store16` | rA, [rB+imm] | store the low halfword of rA |
| 46 | `store32` | rA, [rB+imm] | store the low word of rA |
| 47 | `store64` | rA, [rB+imm] | 64-bit store |

## Integer arithmetic

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 48 | `add` | rA, rB | rA += rB |
| 49 | `addq` | rA, imm | rA += immediate |
| 50 | `sub` | rA, rB | rA -= rB |
| 51 | `subq` | rA, imm | rA -= immediate |
| 52 | `mul` | rA, rB | rA *= rB (wrapping) |
| 53 | `mulq` | rA, imm | rA *= immediate |
| 54 | `div` | rA, rB | signed division, traps on zero divisor |
| 55 | `divu` | rA, rB | unsigned division |
| 56 | `mod` | rA, rB | signed remainder |
| 57 | `modu` | rA, rB | unsigned remainder |
| 58 | `addu` | rA, rB | unsigned wraparound add |
| 59 | `subu` | rA, rB | unsigned wraparound subtract |
| 60 | `mulu` | rA, rB | unsigned multiply |
| 61 | `neg` | rA | two's complement negate |
| 62 | `abs` | rA | absolute value |
| 63 | `min` | rA, rB | rA = signed minimum |
| 64 | `minq` | rA, imm | rA = min(rA, imm) |
| 65 | `max` | rA, rB | rA = signed maximum |
| 66 | `maxq` | rA, imm | rA = max(rA, imm) |
| 67 | `adc` | rA, rB | add with carry-in, sets carry flag |
| 68 | `sbb` | rA, rB | subtract with borrow |
| 69 | `inc` | rA | rA += 1 |
| 70 | `dec` | rA | rA -= 1 |

## Bit manipulation

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 71 | `and` | rA, rB | bitwise and |
| 72 | `andq` | rA, imm | bitwise and with a 32-bit mask |
| 73 | `or` | rA, rB | bitwise or |
| 74 | `orq` | rA, imm | bitwise or with immediate |
| 75 | `xor` | rA, rB | bitwise exclusive or |
| 76 | `xorq` | rA, imm | bitwise xor with immediate |
| 77 | `not` | rA | one's complement |
| 78 | `shl` | rA, rB | logical shift left by rB & 63 |
| 79 | `shlq` | rA, imm | logical shift left by immediate |
| 80 | `shr` | rA, rB | logical shift right |
| 81 | `shrq` | rA, imm | logical shift right by immediate |
| 82 | `sar` | rA, rB | arithmetic shift right |
| 83 | `sarq` | rA, imm | arithmetic shift right by immediate |
| 84 | `rol` | rA, rB | rotate left |
| 85 | `ror` | rA, rB | rotate right |
| 86 | `rolq` | rA, imm | rotate left by immediate |
| 87 | `rorq` | rA, imm | rotate right by immediate |
| 88 | `bswap` | rA | reverse the byte order of rA |
| 89 | `clz` | rA | count leading zeros (64 when zero) |
| 90 | `ctz` | rA | count trailing zeros (64 when zero) |
| 91 | `popcnt` | rA | population count |
| 92 | `bt` | rA, rB | rA = bit (rB & 63) of rA |
| 93 | `bts` | rA, rB | set bit, result in rA |
| 94 | `btr` | rA, rB | clear bit, result in rA |
| 95 | `bsf` | rA | index of lowest set bit |
| 96 | `bsr` | rA | index of highest set bit |

## Comparison

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 97 | `cmp` | rA, rB | set flags from rA - rB |
| 98 | `cmpq` | rA, imm | set flags from rA - imm |
| 99 | `tst` | rA, rB | set zero flag if (rA & rB) == 0 |
| 100 | `setz` | rA | rA = 1 if zero flag |
| 101 | `setnz` | rA | rA = 1 if not equal |
| 102 | `setl` | rA | rA = 1 if signed less |
| 103 | `setg` | rA | rA = 1 if signed greater |
| 104 | `setle` | rA | rA = 1 if signed less or equal |
| 105 | `setge` | rA | rA = 1 if signed greater or equal |

## Stack

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 106 | `push` | rA | push a 64-bit value on the machine stack |
| 107 | `pop` | rA | pop into rA |
| 108 | `pushf` | — | push the flags byte |
| 109 | `popf` | — | pop the flags byte |
| 110 | `pushall` | — | push r0..r15 |
| 111 | `popall` | — | pop r15..r0 |
| 112 | `dup` | — | duplicate the top stack word |
| 113 | `over` | — | copy the second stack word to the top |
| 114 | `rot` | — | rotate the top three stack words |
| 115 | `drop` | — | discard the top stack word |
| 116 | `pick` | rA, imm | rA = stack word at sp + imm*8 |

## Heap

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 117 | `alloc` | rA | rA = fresh zeroed heap block of rA bytes |
| 118 | `free` | rA | release a block (bump allocator: no-op, documented) |
| 119 | `realloc` | rA, rB | rA = resized copy of the block at rA with size rB |
| 120 | `heapinfo` | — | r0 = heap ptr, r1 = limit, r2 = free bytes |

## Block memory

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 121 | `memcpy` | r0=dst r1=src r2=len | copy bytes, no overlap handling |
| 122 | `memset` | r0=dst r1=byte r2=len | fill |
| 123 | `memmove` | r0=dst r1=src r2=len | copy bytes, overlap safe |
| 124 | `memcmp` | r0=a r1=b r2=len | r0 = first difference (0 when equal) |
| 125 | `memswap` | r0=a r1=b r2=len | exchange two buffers |
| 126 | `memrev` | r0=ptr r1=len | reverse a buffer in place |

## Strings

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 127 | `strlen` | r0=str | r0 = length, excludes the NUL |
| 128 | `strcmp` | r0=a r1=b | r0 = difference at the first mismatch |
| 129 | `strcmpn` | r0=a r1=b r2=n | bounded string compare |
| 130 | `strcpy` | r0=dst r1=src | copy including the NUL |
| 131 | `strcpyn` | r0=dst r1=src r2=n | bounded copy |
| 132 | `strcat` | r0=dst r1=src | append at the end of dst |
| 133 | `strchr` | r0=str r1=ch | r0 = first occurrence or 0 |
| 134 | `strrchr` | r0=str r1=ch | r0 = last occurrence or 0 |
| 135 | `strstr` | r0=hay r1=needle | r0 = substring address or 0 |
| 136 | `strlwr` | r0=str | ASCII lowercase in place |
| 137 | `strupr` | r0=str | ASCII uppercase in place |
| 138 | `atoi` | r0=str | r0 = parsed signed integer |
| 139 | `itoa` | r0=val r1=buf r2=base | r0 = digits written, NUL terminated |

## Floating point

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 140 | `fadd` | rA, rB | IEEE-754 double add |
| 141 | `fsub` | rA, rB | double subtract |
| 142 | `fmul` | rA, rB | double multiply |
| 143 | `fdiv` | rA, rB | double divide |
| 144 | `fneg` | rA | flip the sign bit |
| 145 | `fabs` | rA | absolute value |
| 146 | `fmin` | rA, rB | floating minimum |
| 147 | `fmax` | rA, rB | floating maximum |
| 148 | `fsqrt` | rA | square root |
| 149 | `ffloor` | rA | round toward -inf |
| 150 | `fceil` | rA | round toward +inf |
| 151 | `fround` | rA | round half away from zero |
| 152 | `ftrunc` | rA | round toward zero |
| 153 | `fcmp` | rA, rB | set flags from a floating comparison |
| 154 | `ftoi` | rA, rB | rA = (int64) double in rB |
| 155 | `itof` | rA, rB | rA = (double) int64 in rB |
| 156 | `ftof` | rA, rB | narrow to single precision and widen back |

## Atomics

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 157 | `cas` | r0=addr r1=old r2=new | compare and swap, r0 = previous value |
| 158 | `xadd` | r0=addr r1=delta | atomic add, r0 = previous value |
| 159 | `xchga` | r0=addr r1=value | atomic exchange, r1 = previous value |
| 160 | `fence` | — | memory fence (sequential consistency is default) |
| 161 | `atomload` | rA, [rB] | atomic 64-bit load |
| 162 | `atomstore` | rA, [rB] | atomic 64-bit store |
| 163 | `spin` | — | yield hint for spin loops |

## Tables

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 164 | `newt` | rA | rA = handle of a new growable table |
| 165 | `gett` | rA, rB, imm | rA = table[rB][imm] |
| 166 | `sett` | rA, rB, imm | table[rB][imm] = rA |
| 167 | `lent` | rA, rB | rA = table length |
| 168 | `delt` | rB, imm | remove element imm from the table |
| 169 | `tabsz` | rA, rB | rA = table capacity |

## System

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 170 | `sys` | n | system call n with args in r1..r4, result in r0 |
| 171 | `rand` | rA, rB | rA = random in [0, rB) (xorshift64*) |
| 172 | `seed` | rA | reseed the generator |
| 173 | `time` | rA | rA = unix seconds |
| 174 | `clock` | rA | rA = monotonic microseconds |
| 175 | `sleep` | rA | sleep rA milliseconds |
| 176 | `yield` | — | scheduling hint |

## Width conversion

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 177 | `sext8` | rA | sign-extend the low byte |
| 178 | `sext16` | rA | sign-extend the low halfword |
| 179 | `sext32` | rA | sign-extend the low word |
| 180 | `trunc8` | rA | keep the low byte |
| 181 | `trunc16` | rA | keep the low halfword |
| 182 | `trunc32` | rA | keep the low word |

## Machine layer

| # | mnemonic | operands | effect |
|---:|---|---|---|
| 183 | `mrd` | rA, field | rA = machine register `field` (pc, sp, fp, flags, heap, heap_end, memsz, steps, rng, page, exitcode, code_base, data_base, nopcodes, nreg, irq_count) |
| 184 | `mwr` | rA, field | machine register `field` = rA (writable: pc, sp, fp, flags, heap, heap_end; anything else traps 13) |
| 185 | `svc` | — | raw system call: r0 = number, r1..r3 = arguments, result in r0 |
| 186 | `prot` | rA, rB, bits | set page permissions over [rA, rA+rB): 1 = read, 2 = write, 4 = execute |
| 187 | `isync` | — | fetch barrier: following stores to code are visible to the next instruction |
| 188 | `isr` | rA(vector), rB | install an interrupt handler for vector rA (0..15), 0 clears it |
| 189 | `int` | rA | raise interrupt vector rA: push flags, push pc, jump to the handler |
| 190 | `iret` | — | return from an interrupt: pop pc, pop flags |
| 191 | `cpuid` | rA, field | rA = machine description `field` (version, opcodes, registers, page size, memory, features, bases, instruction size, vendor) |
| 192 | `rdtsc` | rA | rA = deterministic cycle counter (executed instructions, never wall clock) |
| 193 | `brk` | rA | set the heap break to rA, returns the previous break in rA |

## Syscalls

| # | name | arguments | result |
|---:|---|---|---|
| 0 | `exit` | r1 = status | does not return |
| 1 | `write` | r1 = fd, r2 = buffer, r3 = length | r0 = bytes written |
| 2 | `read` | r1 = fd, r2 = buffer, r3 = length | r0 = bytes read |
| 3 | `open` | r1 = path, r2 = flags | r0 = fd |
| 4 | `close` | r1 = fd | r0 = 0 |
| 5 | `lseek` | r1 = fd, r2 = offset, r3 = whence | r0 = new offset |
| 6 | `time` | — | r0 = unix seconds |
| 7 | `clock` | — | r0 = monotonic microseconds |
| 8 | `sleep` | r1 = milliseconds | r0 = 0 |
| 9 | `writei` | r1 = integer | prints decimal to stdout |
| 10 | `writeh` | r1 = integer | prints hexadecimal |
| 11 | `argv` | — | r0 = argc, r1 = pointer to the argv strings |
| 12 | `unlink` | r1 = path | r0 = 0 on success |
| 13 | `getenv` | r1 = name, r2 = buffer, r3 = capacity | r0 = length |
| 14 | `abort` | — | exit code 134 |
| 15 | `writef` | r1 = double bits | prints a double |
| 16 | `brk` | r1 = new break (0 = query) | r0 = previous break |
| 17 | `mprotect` | r1 = addr, r2 = len, r3 = bits | r0 = 0, or -1 |
| 18 | `ticks` | — | r0 = executed instructions |
| 19 | `cpuid` | r1 = field | r0 = machine description field |

