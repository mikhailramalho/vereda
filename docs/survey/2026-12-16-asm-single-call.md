# Single-call assembly and #1421 refusals (#1534)

## Baseline

I ran Vereda `cca6b3aed4e9a949370100dc59a4bd31cb07aaa7` against
sv-benchmarks `eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26`. The screen
selected `c/*/*.yml` files mentioning `unreach-call.prp` with a single
scalar input file containing a word `asm`, `__asm` or `__asm__` followed
by optional whitespace and a parenthesis, volatile qualifier, goto or
inline. This textual filter includes declarations and dead code. It does
not check included files or expand macros.

Each run used the YAML data model, `--unwind 1` and
`--property-file c/properties/unreach-call.prp` with ten workers on CPUs
0–9. The three-second wall limit included compilation. Of 6,248 runs, 199
returned success, 2,596 returned failure, 149 returned unknown, four
returned error and 3,300 timed out. A bound-one failure may be an unwinding
assertion. The timeouts and errors give no evidence about which assembly
the program reaches.

Three unknowns reported “inline asm that may call or jump into the program”.
All three still reached that refusal on the changed binary, in
`__arch_hweight32`. Each combines a call to `__sw_hweight32` with labels,
alternative sections and replacement bytes, outside the single-call case.

- `ldv-linux-3.0/usb_urb-drivers-mtd-sm_ftl.ko.cil.out.yml` at line 3473
- `ldv-linux-4.0-rc1-mav/linux-4.0-rc1---drivers--mtd--sm_ftl.ko.cil.yml` at line 3965
- `ldv-multiproperty/linux-4.0-rc1---drivers--mtd--sm_ftl.ko.cil.yml` at line 3986

Follow-up issues: #1961.

## Lowering

Before pruning, LLVM MC identifies a single direct or register call in
Linux x86-64 AT&T assembly. The input grammar excludes directives, labels
and sequences before invoking the parser. Fixed constraints determine the
order of up to six 32-bit integer, 64-bit integer or pointer arguments.
The result is void or in the accumulator. Memory, flags and unused
caller-saved integer registers must be clobbered.

Indirect calls use the existing dispatch after a guard checks membership
in the address-taken definitions matching the recovered signature and
calling convention. Without this guard an incompatible target could be
treated as an external function and its body skipped. Other shapes retain
the existing assembly handling.

All 211 tests selected by `ctest --test-dir build -R 'vereda/.*asm' -j10`
passed, including direct and indirect results, memory effects, mismatched
signatures, an incomplete clobber list, a jump and a second instruction.
