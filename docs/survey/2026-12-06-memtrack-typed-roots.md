# valid-memtrack: typed roots, checked at every return (#853)

sv-benchmarks relabelled `memsafety/test-memleak_nexttime` false(valid-memtrack)
(commit 08f197dc). `foo` copies the only pointer to a `malloc` block into a
global `char a[sizeof(int *)]` and returns; `main` copies it back and frees it.
The definition (`properties/valid-memtrack.md`) tracks a block through a
program variable "of a pointer type or of a compound type containing a
pointer", or through a tracked block. A `char` array is neither, so the block
is lost when `foo` returns. Main answered TRUE for two reasons: `Memory::pointers`
counted pointer bytes in any object as an edge, and the walker checked memtrack
only when `main` returned or the program exited, after the block was freed.

## The change

- **Typed roots.** Globals, locals and by-value arguments record their declared
  type (the debug type where there is one, since SROA can rewrite the IR
  type). At a memtrack check, a program variable is a root only at the offsets
  where that type holds a pointer: a pointer, or a struct, union or array with
  one there. A union permits the pointer slots of every member. Heap blocks
  have no declared type and keep every stored pointer as an edge, as the
  definition's second rule says. Storage with no declared C variable (varargs,
  argv, the library models' globals) keeps the old rule. Typing the models'
  globals made every leak check reload their pointer slots:
  `lib_open_memstream_two_ok` went from 0.8 to 39 s.
- **A check at every return.** Under valid-memsafety each function's return is
  a memtrack checkpoint. The returning frame's locals are dropped; the
  suspended callers' locals and live registers stay roots, and so do the
  pointer fields of the returned value, ABI-coerced aggregates included.
  These checks are not merged into the deferred exit graph, whose guards
  assume disjoint exits. Per-frame roots are now kept for every memsafety
  run, not only for programs that call `exit`.
- **Byte copies keep provenance.** InstCombine turns a small `memcpy` into an
  integer load and store, which loses which bytes held a pointer. Under
  memtrack the transfer intrinsics are hidden from SROA and InstCombine and
  restored after them, so a pointer copied into a byte field of a heap block
  still gives an edge. Without this, `memtrack_typed_heap_safe` raises a false
  alarm at `save`'s return.
- **Aggregates in caller registers.** The root collector used to give up, and
  report no loss, on any register whose type merely contains a pointer. At
  64 bits that hid the loss in `memtrack_typed_aggregate_return_false`, where
  `main` holds the callee's `{ptr, ptr}` result. A value not bound yet (the
  result of a call still running) now holds nothing, and a bound struct
  contributes its pointer fields.

This agrees with the current rule that `main`'s locals stop being roots when
`main` returns. Making them roots there (#856's option A) lost 66 correct
answers on the same 701 tasks, 43 of them as wrong TRUEs, so it was not
adopted.

`memtrack_abort.c` and `memtrack_assert.c` change from TRUE to FALSE_MEMTRACK:
`f` loses its block at a normal return, before the abort, so the later
abnormal end cannot undo that. Valgrind agrees (4 bytes definitely lost at
-O0); LeakSanitizer never runs at abort or a failed assert, so it gives no
answer either way. At -O2 clang deletes the unused allocation.

## Measurements

Benchmark box, main 4abdd3d1 against this branch, valid-memsafety, 120 s, one
run, on 701 tasks: 653 expecting false(valid-memtrack) and #856's 48 LDV tasks.
Correct answers: 616 and 615.

| Change | Tasks |
|---|---:|
| wrong TRUE to correct FALSE_MEMTRACK (`test-memleak_nexttime`, both coreutils `seq_cmp_antisymmetry` tasks) | 3 |
| timeout to correct FALSE_MEMTRACK (ten ddv-machzwd tasks, `complex_data_creation_test02-2`) | 11 |
| correct FALSE_MEMTRACK to timeout (uthash BER, SAX, OAT `nondet_test2-1`, JEN, SFH `nondet_test4-2`; 70 to 115 s on main) | 5 |
| #856's tasks: wrong FALSE_MEMTRACK to timeout or out of memory | 10 |

On the 563 memtrack tasks both answer correctly, CPU goes from 198 to 241 s
(+21%) and total memory from 31.5 to 32.7 GB. Most of it is in a few tasks
(floppy.i.cil-3 0.18 to 11.2 s, lockfree-3.3 32.8 to 58.0 s). On #856's large
drivers the return checks cost far more (dvb-ttpci 3.3 to 117 s). The issue
task itself takes 0.15 s on both.

The own suite passes (2,446). Fourteen new `memtrack_typed_*` tests cover
character, integer and struct byte storage (`_false`), pointer, union and heap
roots, returned pointers and aggregates, and successive checkpoints, each at
`-m32` and `-m64`.

Follow-up issues: #1017
