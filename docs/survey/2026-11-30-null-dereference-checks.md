# Null dereference checks

The first slice of valid dereference (#29): an access through a null pointer
fails, as ESBMC's `dereference failure: NULL pointer`
(`<function>.null-pointer-dereference.<n>`). It is on by default with the
other pointer checks (`--ub-pointer-check`) under property `all`, and off
under `--property-file`, so ReachSafety formulas do not change.

## Keeping the accesses

IR preparation deletes or rewrites null accesses before the walk:
`int *p = 0; int x = *p;` loses its load to mem2reg and InstCombine, and
`return *p` becomes InstCombine's undefined-behaviour marker
(`store i1 true, ptr poison`). As `checkDivisors` does for divisions, `ir`
now inserts `call void @__vereda_check_deref(ptr base)` before every load,
store and atomic access before mem2reg, and the walker checks the call
instead of the access.

- The call takes the pointer, not `icmp ne p, null`. In the models a
  comparison of a pointer a loop advances with null captured its address:
  LLVM inferred `captures(address)` on `memcmp`'s and `bcmp`'s parameters,
  every object passed to them became exposed, and a write through a pointer
  made from an integer could then reach a string literal
  (`mem_lazy_layout_fromaddress` reported a write to a string constant).
- The callee is `nounwind` and touches only inaccessible memory, but is not
  `willreturn`: LLVM deletes a call that surely returns before undefined
  behaviour, and did so for `return *p`.
- The check tests the access's base (`getUnderlyingObject`), not its
  address: `q->b` reads at `q + 4`, which is not null where `q` is. A loop
  phi that only advances from one start is based on that start: `strcmp`'s
  `s + k`, with `s` a non-null pointer from outside the program (object 0
  at a nonzero offset), could otherwise wrap to null and fail spuriously.
- A check made on a pointer read from a local (`q = &p->arr[k]; *q`) gets
  the access's own pointer once mem2reg runs, so `settleDerefChecks` sets
  each call's argument to its base, or drops the call where that is an
  alloca, a global, or known not null, which with a dominator tree also
  covers a pointer an earlier access or a test showed not null (three
  checks of `p` for `p->a + p->b + p->c` become one). It runs between
  mem2reg and SROA, which otherwise kept in memory a local whose address a
  check still used, and again after InstCombine.
- The models get the checks too, so `strcmp(NULL, ...)` fails in `strcmp`.

## main's arguments

Main's arguments were fresh values: `argv` could be null and its entries
any pointer, which the null check turned into false failures (`csmith`
tests read `argv[1]` when `argc == 2`). C17 5.1.2.2.1p2 makes
`argv[0] .. argv[argc - 1]` point to strings, with `argv[argc]` null. The
walker now gives a used `argv` an object of its own holding the first
`min(argc, 8) + 1` entries (fresh non-null pointers, then null at `argc`);
a size growing with `argc` would have bounded `argc` by the largest object
(1 MB), which made `argc + 7` unable to overflow. `envp` is not null.

`argc` is at least 1, as ESBMC assumes. C allows 0, but then `argv[0]` is
null, and programs read the program's name unchecked (`argv[0][0]`,
`basename(argv[0])`): with 0 allowed every such program failed. Tests in
`check_flags.py` and `count_zeros.py` that used `argc` as a nondet integer
reaching 0 or going negative now use `argc - 1` or a larger constant.

These constraints hold for every property, so ReachSafety programs that use
`argv` get the argv object, nine fresh pointers and nine stores in their
formulas: a cost in exchange for not exploring an `argv` C rules out.

## Results

The 33 imported ESBMC tests whose expectation is a NULL dereference
(classified from ESBMC's `test.desc` files):

| main | this branch | tests |
|---|---|---|
| SUCCESSFUL | FAILED | 14 |
| UNKNOWN | FAILED | 3 |
| FAILED | FAILED | 5 |
| SUCCESSFUL | SUCCESSFUL | 6 |
| ERROR | ERROR | 5 |

The tests whose other expectations also hold are promoted to CORE; those
still unmet (a CWE line, ESBMC's frame for `__c11_atomic_store`, its
`invalid pointer` wording, trace values) are re-marked FAILED.

Across the whole imported suite, 36 further tests changed verdict: 33 now
give their expected one (32 promoted to CORE or re-marked, among them three
that pass now that `argc` is at least 1), and three expected SUCCESSFUL or
no FAILED and are now KNOWNBUG with a note each:

- `cstd/scanf-bug-2` writes through an unchecked `malloc` result; ESBMC
  fails it too and marks it KNOWNBUG.
- `esbmc/github_2673_roundtrip` truncates a 64-bit address to `int` and
  back, which can give null in Vereda's layout (low 32 bits 0); the pointer
  is not `a`'s address in a real run either.
- `esbmc-unix2/26_exStbKey` calls `eventBuffer->GetEvent` unchecked after
  setting `eventBuffer` through a function pointer whose target is unknown;
  Vereda havocs the call, so `eventBuffer` may stay null, while ESBMC drops
  the call and passes. Five memory-model tests in `tests/vereda` that write through pointers
that may be null on purpose run with `--ub-pointer-check=false`.

Under `--multi-property` a path goes on past a failed check, but
InstCombine deletes what follows a certain null access (`p->a` with `p`
null) as unreachable, as with a failed `assert` (#540): only accesses on
other paths are still reported.

Still missed: a pointer into the null object passed on or stored
(`set(&p->b)` with `p` null: the check sees `null + 4`, not null); a null
pointer used through integer arithmetic
(`null_offset_int_read_fail`, an address made from an integer, object 0 at
a nonzero offset: an invalid, not a null, pointer); NULL operands of
`memcmp` and `memcpy` the walker handles natively; a `%s` argument passed on
through a `va_list`.

Follow-up issues: #629 (invalid pointers from integers), #630 (memcmp, memcpy
and other native memory operations), #631 (%s through a va_list), #632
(argv strings and entries past the eighth).
