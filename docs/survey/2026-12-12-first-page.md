# Reserving the first page for invalid dereferences

Recorded 2026-12-12. Issue #1662, with #629.

## The bug

The eight valid-memsafety tasks openssl/s3_clnt.blast.0{1,2,3,4}.i.cil-{1,2}
expect false(valid-deref). main stores `(SSL_COMP const *)8` in a calloc'd
struct ("Deliberately invalid") and, in state 4512, reads
`((s->s3)->tmp.new_compression)->id`, a load from address 8. Natively that
faults on address 0x8. Vereda answered TRUE: `(T *)8` is object 0 at offset
8, the memory outside the program, and no check could fail there (the null
check compares with offset 0, the invalid-pointer check covers only bytes
nothing wrote, and the bounds check skips object 0).

## The change

As #629 suggests, no object and no address the environment gives lies
below 4096, and an access through object 0 at an offset in 1 .. 4095 is an
invalid dereference ("dereference failure: invalid pointer", as ESBMC words
deref_constant_int_address).

- Layout: the first object's base is above 4095 instead of above 0
  (Memory's `end` and `reserved` start at the first page).
- The check: Memory::garbage, which the walker's invalid-pointer checks
  use, also holds where p is in object 0 at an offset in 1 .. 4095. The
  check sits on the base the ir pass hands it, so a loop advancing a
  pointer from outside is checked at its start. Memory::firstPage builds
  the condition through choices, and folds it to false for a pointer whose
  object is a choice of program objects only (argv[1] moved past a sign, in
  deref_garbage_sign), so no check is emitted there.
- Constant addresses: an address the program writes as a constant that
  names none of its objects is invalid wherever it lies, not only in the
  first page (natively, nothing is normally mapped at such an address).
  main took `(char *)0x1000` or `0x10000` for the memory outside the
  program, which is accessible (#137). Memory::fromAddress marks its
  result for a constant address as invalid where it is object 0 (where an
  exposed object lies at that address, it is that object); a stored
  pointer made from such an address gets byte provenance -4 where it is
  one, read as an integer's, and a pointer read back from those bytes is
  invalid. Only a store whose pointer may be such an address, past the
  first page, uses -4, so other stores keep -1 and its shortcuts. Fresh outside
  pointers have symbolic addresses and stay accessible past the first
  page. An address computed from a nondet integer, or from integers the
  program reads, stays the outside memory as on main: telling it from an
  environment pointer turned into an integer and back would need
  provenance on integers.
- Fresh pointers from the environment (main's arguments, nondet pointers,
  the results of calls without a body and of inline assembly) are
  constrained to be null or at least 4096 (Memory::outsideAddress). A
  pre-state left arbitrary (a loop transition's pointer phis, a scalar
  transition's inputs) keeps every address, so that a proof from it stays
  sound. A first version mapped the address with `ite(a < 4096, 0, a)`;
  that made the solver twice as slow on a driver task (see below), while
  the constraint, which means the same for a fresh input, is faster than
  main there.
- Bytes the environment wrote get a provenance of their own, -3, beside the
  integer (-1) and garbage (-2) ones: the initial memory at the program's
  start (not that of an arbitrary pre-state), and what a call without a
  body, __VERIFIER_nondet_memory or a loop's call havoc writes. A loop
  plan's own havoc keeps -1, or a proof from the arbitrary header would
  drop states the program reaches. Every reader that takes -1 for "holds
  no pointer" takes -3 alike (Memory::base, the provenance completeness
  test, loopScalarObjects' scalar proof, pointers()). A pointer loaded from
  such bytes reads the integer they hold, so that a union's two views
  agree: a small nonzero one is an invalid pointer, as from an integer's
  bytes. A first version mapped a small one to null instead; then a union
  a bodyless call filled with 8 read as 8 and as null at once (a review
  found `x.u == 8 && x.p == 0` reachable, natively not). The price: a
  driver's `d->priv->x`, with `d->priv` read from memory the environment
  wrote and not checked, is now an invalid dereference where it may be
  small (see Measurements). Memory::mayBe tells, from the provenance
  term, which of these can be there; it caches its walk of store chains
  per array, and reads a lambda at the index read, which it does not
  cache.
- main's argv and envp: arrays of pointers the runtime wrote, their bytes
  given provenance -5 and words each null or past the first page
  (Memory::runtimePointers, a lambda over a fresh array of words, mapped
  as `ite(w < 4096, 0, w)`): the content itself is mapped, so both views
  agree. argv's modelled entries are stored over it, and an entry past
  argc's null keeps it. envp, a fresh pointer before, is now an array
  object of a nondet count of entries and a null after them. Leaving
  argv's entries past the null with the environment's bytes failed
  deref_garbage_argv; storing every made pointer with a provenance of its
  own fixed that but stopped copies and fills from seeing integer-only
  provenance arrays (uthash_OAT_nondet_test1-2 went from 0.3 s to more
  than 240 s).

## Tests

New: deref_int_address (TRUE) and deref_int_address_fail (FALSE_DEREF,
invalid-pointer), each at -m32 and -m64. Built natively with UBSan and
ASan, the fail twin stops with a SEGV on address 0x8 at both widths and the
safe one runs clean. deref_const_address_{4096,65536}_fail read
`(const int *)0x1000` (and 0x10000) directly and after storing it in a
heap object; both reads fail at -m32 and -m64 (main: SUCCESSFUL), and
natively, with ASan and UBSan, each path stops with a SEGV on that
address at both widths. union_env_views (TRUE) and
union_env_views_deref_fail (FALSE_DEREF, invalid-pointer) read a union a
bodyless call fills, at -m32 and -m64; natively, with fill writing 8 and
ASan and UBSan, the first runs clean and the second stops with a SEGV on
address 0x8 at both widths.

Changed, keeping their intent:

- mem_lazy_layout_fromaddress stored through any nonzero nondet address
  and expected no failure; an address below 4096 now faults (as it does
  natively), so the store is guarded by `a >= 4096` and the exposed
  global's address is asserted to be at least 4096. It still shows that an
  outside store cannot reach a private global.
- assume_constant_pointer_address_fail assumed that a pointer to one of
  two globals equals 0x1000, now the lowest base, which only the first
  global laid out can take; it assumes 0x2000.
- mem_inttoptr_offset_fail writes at `(uintptr_t)a + 16` expecting to hit
  b. Natively, built with clang and with gcc at -m32 and -m64, the write
  does not reach b and the assertion holds (clang puts b below a, gcc a 8
  bytes below b). main's counterexample put b at address 4 and a at the top
  of the address space, so that the write wrapped past 0 into b; with no
  object in the first page that layout is gone. Objects are laid out in the
  order their addresses are first needed, so the test now takes a's
  address before b's, which lets b follow a, and fails again.
- struct_fields_stride_summary_wrap{32,64}_{false,safe} declared a global
  of 2^N - 40 bytes, which no longer fits above the first page, so the
  false variants answered SUCCESSFUL vacuously. The global is now 2^N -
  4108 bytes (count 357913599 and 1537228672809128959), the loop starting
  at the last element with a step of 344 elements, so that the store still
  wraps to offset 8; both false variants fail their assertion again and
  both safe ones pass.
- The unit test memory_havoc_provenance expects -3 where a call without a
  body writes no pointer.

Imported ESBMC tests, run over the 609 whose names mention deref, null,
int_address, inttoptr, garbage, ptr, pointer, addr, memsafe, memory or
invalid, and 216 more about layout, casts, argv and havoc; five changed and
were re-marked with tests/import_esbmc.py's mark(), and one is back as on main:

- deref_constant_int_address and deref_unmodelled_write_null pass all
  their expectations and are promoted to CORE.
- array_member_ptr_null_offset_read_fail and null_offset_int_read_fail
  now answer FAILED, as ESBMC does, through an invalid-pointer check;
  ESBMC says "NULL pointer", as it tracks that the address came from null
  (`(char *)0 + 16`). They stay FUTURE, re-marked FAILED. No ESBMC binary
  was at hand to confirm its property id.
- memspace_low_address_fail expects malloc to return an address below
  2013, which ESBMC allows without --reserve-first-page; it is now FUTURE.
- mem_intrinsics_invalid_pointer_fail: main answered FAILED only through
  bounds checks, with a or b starting just below 0x1000. With the first
  page reserved, those layouts are gone; the constant-address rule
  restores FAILED through its five invalid-pointer checks (memcmp, memset,
  memchr, memcpy's source and destination). It keeps its FUTURE marking:
  ESBMC's wording "invalid pointer on memcmp" and the like is not
  Vereda's.

The whole imported set (6532 tests) then showed 19 more changes, each
checked against main's binary:

- 17 FUTURE tests that dereference a constant address (github_1175 and
  its 13 variants, `(int *)90` and the like; github_2673; github_382_1 and
  _3) now answer FAILED as ESBMC does and meet every expectation: promoted
  to CORE.
- github_10905_fail needs buf at address 8 to 16 and github_2153_3 needs
  some_var below 256 (a pointer whose low byte alone is nondet); natively
  neither layout exists. They answer SUCCESSFUL and are now FUTURE, as
  ESBMC would with --reserve-first-page.
- github_10382 reads envp[0][0] and envp[1][0] and expects ESBMC's line
  for a NULL-pointer check on envp; envp is now an array object, never
  null, so the check is not emitted. The verdict agrees (SUCCESSFUL, with
  four passing bounds checks). Check the bounds on both source lines.

## Measurements

Verdicts, main (5d1c93fda) against the change, 60 s each, two at a time,
`--incremental-bmc --k-induction` under the valid-memsafety property: the
60 tasks drawn with random.Random(1662) from the sorted valid-memsafety
YAMLs, the eight openssl ones, and 20 ldv tasks that call functions
without a body (shuffled with random.Random(16621), those declaring a
bodyless function returning a pointer first, then other bodyless calls;
libc functions the models define left out). The only verdict changes are
the eight openssl tasks, TRUE to FALSE_DEREF at the new_compression read
(line 1514). 58 tasks answer correctly with both, 6 wrongly with both (the
same answer), 16 with neither. The time on the common correct answers was
77.2 s on main and 48.9 s with the change, a guide only (the machine was
loaded).

The ldv task dvb-usb-rtl28xxu (ldv-linux-3.4-simple, false(valid-deref))
showed what each step costs. Solving time, main 19 to 24 s (one run 43 s);
with fresh outside pointers mapped by `ite(a < 4096, 0, a)`, 47 to 58 s
(one 60 s run timed out); without the four new checks or
with made pointers stored as integers, no better; with the constraint
instead of the ite, 5.8 s. uthash_OAT_nondet_test1-2 took more than 240 s
when made pointers were stored with provenance -3, and 1 s now (0.3 s on
main).

Formula size (bytes of --dump-smt-only) over the 176 vereda tests run
under the memsafety property file, at their first RUN line, and the eight
openssl tasks at --unwind 16: 907,089,190 bytes on main, 874,101,492 with
the change (-3.6%; three buffer tests shrink by 17 to 19%). Small tests
grow by a few hundred bytes, the fresh pointers' constraint and the new
checks: deref_garbage from 2.7 to 8.8 KB, expired_return_recursive_fail
from 0.9 to 3.5 KB, the memtrack_typed tests by 0.4 to 1.4 KB each.
Pointer comparisons are as before (Memory::equal and the address order);
solving time was not measured.

Vereda's suite (ctest -L vereda, in two halves) passes: 2619 and 2619
tests. The whole imported set passes after the re-marking.

Remaining: ESBMC's NULL-pointer wording for a small address reached
from null by arithmetic (array_member_ptr_null_offset_read_fail,
null_offset_int_read_fail), which this rule reports as an invalid pointer;
and addresses computed from integers the program reads (not constants),
which stay the accessible outside memory. #629 stays open for both.

## Stored constant addresses on a guarded path

A review found the mark lost in two places. `s->p = (int *)0x2000` in a
calloc'd struct, read back under `if (nondet)`, gave TRUE (natively a SEGV
at 0x2000); without the `if`, or with 8, it gave FALSE_DEREF, and
`(int *)0x1000` read under `if (s->p)` gave TRUE as well.

First, Memory::store kept provenance -4 only where firstPage(v, true)
folded to true. For an address past the first page that condition is
"no object lies there", as one may, so the store fell back to -1. The
store now writes `ite(none, -4, -1)` where it may be such an address,
none being that condition. firstPage(p, true) and fromAddress's
constant-only entry now cover addresses past the first page only: one in
the first page needs no mark, as a load finds it invalid from its bits,
so a pointer that may be null, moved by a field offset, is stored as -1
as before and creates no -4 terms.

A later review found the mark too strong: a constant address stored
before a malloc that may place the block there, compared with the block
and dereferenced only where equal, answered FALSE_DEREF (natively clean;
main and the same program without the store say TRUE). The mark was
decided at the store and the load trusted it. The load now also requires
that its fresh conversion of the address names no object, as an unstored
conversion is decided at the conversion (#75).

Second, the walker binds a load's value as Encoder::assuming rewrites it
under the path's facts, and the rewritten term had no entry in the
first-page maps, which are keyed by term. A store of
`take ? (int *)0x2000 : &value` read under `if (take)` lost the mark this
way in a heap object or a global (a local kept it, as nothing folded).
Encoder::assuming now calls Memory::rewritten, which gives the new term
its own walk or the old entry where the two terms are equal.

New tests, each at -m32 and -m64 under valid-memsafety:
deref_stored_guard_{8,4096,8192}_{false,safe} (a constant stored in a
heap object, read on a nondet path or under `if (s->p)`),
deref_stored_choice_{heap,stack,global}_{false,safe} (a choice of the
constant and a local's address, the read correlated with it),
deref_stored_copy_global_{false,safe} (memcpy to a global, then `g.p[1]`)
deref_stored_malloc_match_{false,safe} (the malloc case above, the
false one dereferencing without comparing) and deref_stored_replaced_safe
(overwritten by a valid pointer before the read). The safe twins of the
guard tests replace the constant by a valid pointer on the paths that
read it, or read only where it is not the constant. main answers TRUE on
all of them, wrongly for the false ones. Built natively with clang
-fsanitize=address,undefined at -m64 and run with the nondet value 0 and
1, every false test stops with a SEGV at its address and every safe one
runs clean.

The rewritten mem_inttoptr_offset_fail and
assume_constant_pointer_address_fail keep their new forms: their
original forms still answer SUCCESSFUL with this change, as they depend
on objects lying in the first page (see Tests above), not on the mark.

The load tested every new provenance (-3, -4, -5) wherever a pointer's
provenance was not a constant, also in programs that never write them.
It now tests only those Memory::mayBe finds possible. heap-data/hash_fun.i
(-m64, valid-memsafety, no constant addresses) had four -4 tests and five
-5 ones; its formula at --unwind 3 is now 42.9 KB (41.7 KB on main, 43.5
KB before), the rest being the environment's -3. Its total time, three
runs each: 3.96 s, against 4.12 s on main and 5.28 s before.

memtrack_list_linked, three runs each, total time: 4.92 s with the
change at -m64 against 3.82 s on main and 3.75 s before it, and 1.50 s
against 1.34 s at -m32. Its formula at --unwind 3 is main's plus the
first-page checks (38.6 against 37.9 KB; no -4 or -5 term is left), and
the times are steady from run to run, so the difference is the solver's
answer to the formula's shape: the version before tested -4 and -5 too
and was faster on this task, but 30% slower on hash_fun. Keeping one of those
tests or the other moved the two tasks between 4.4 and 5.4 s each, and
none brought both back to main.

The Vereda suite (ctest -L vereda) passes in full with the change (6500
tests) and on main (6454), the 395 imported tests whose names mention
deref, pointer, memsafety, null or inttoptr pass, and check-guard-mutation
catches all 20 mutations.

Follow-up issues: #1688 (integer provenance; the two NULL-pointer property ids), #629,
#1836 (constant addresses moved by arithmetic, copied byte by byte, or chosen
as integers, which still lose the mark).
