# Bitwise masks and boolean negation in no-trace polling loops

Follow-up to #2207 for #2237.

`noTraceReads` in `src/walker/walker.cpp` previously rejected every
`BinaryOperator` instruction inside a polling loop. As a result, polls on
`atomic_bool` (whose negation lowers to `trunc i8 ... to i1` followed by
`xor i1 ..., true`) and bitmask polls (such as `(atomic_load(&flags) & 1) == 0`,
which lowers to `and i32 ..., 1`) were not recognized as no-trace polls and
were unrolled on every iteration.

Integer `and`, `or`, and `xor` instructions are total, overflow-free, and
side-effect-free. Allowing integer `Instruction::And`, `Instruction::Or`, and
`Instruction::Xor` in `noTraceReads` preserves the existing syntactic
certificate: the header PHI check still rejects any loop-carried register
update (such as `flipped ^= 1`), and memory writes, CAS, synchronization, and
deadlock checks keep their existing rules.

## Verification

Five new regressions in `tests/vereda/` cover both `-m32` and `-m64` at
`--unwind 1`:

- `no_trace_atomic_bool_safe.c`: short-circuit `atomic_bool` poll proves
  `VERIFICATION SUCCESSFUL` at bound 1 (previously `UNKNOWN`).
- `no_trace_atomic_bool_false.c`: reachable failure after a short-circuit
  `atomic_bool` poll still reports `VERIFICATION FAILED`.
- `no_trace_atomic_bool_interleaved.c`: exit requiring an interleaving between
  two `atomic_bool` loads still reports `VERIFICATION FAILED`.
- `no_trace_atomic_mask_safe.c`: `(atomic_load(&flags) & 1) == 0` proves
  `VERIFICATION SUCCESSFUL` at bound 1 (previously `UNKNOWN`).
- `no_trace_atomic_mask_counter.c`: a loop-carried `flipped ^= 1` update in the
  body is still rejected and reports `VERIFICATION UNKNOWN` at bound 1.

All four runnable native regressions compiled and exited cleanly under Clang
ASan+UBSan (`0` for safe/counter, `42` for false). All 77 `no_trace_*` and
`sc_sync_atomic_*` tests in `vereda` and all 809 tests in `esbmc-unix` and
`esbmc-unix2` passed with zero regressions.

Follow-up issues: none
