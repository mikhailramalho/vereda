# Same-object check for relational pointer comparisons (#864)

C17 6.5.8p5 defines `<`, `<=`, `>` and `>=` on pointers only into one object,
or one past its end. ESBMC checks this in `goto_checkt::pointer_rel_check` as
`same-object-violation`, worded "Relational comparison between pointers is
only valid for pointers to the same object", with the claim `SAME-OBJECT(p, q)`.
Vereda now makes the same check.

## Gating

ESBMC makes the check unless `--no-pointer-check` or
`--no-pointer-relation-check` is given; `--no-standard-checks` sets both. Its
SV-COMP wrapper runs reach, overflow and memcleanup tasks with
`--no-pointer-check`, and runs memsafety tasks with the pointer check on, but
its `classify_memory_violation` maps no same-object failure to valid-deref,
valid-free or valid-memtrack, so the violation gives no SV-COMP answer.
Vereda therefore makes it only under `--property all` (the default), with
`--ub-pointer-check` and the new `--ub-pointer-relation-check` (default on;
`=false` disables, as ESBMC's `--no-pointer-relation-check`). Under any
`--property` the check is not made at all, so the walker never prunes a path
on it where it does not count. `tests/import_esbmc.py` maps ESBMC's flag to
the new one; `--no-standard-checks` already maps to `--ub-pointer-check=false`,
which turns the check off too, so its translation is unchanged.

## Where the comparison is still visible

The comparison does not survive the pass list in a usable form. In ESBMC's
github_1537, `(char *)0xFFFFFFFFFFFFFFFF <= "x"` becomes `icmp eq` after
mem2reg and InstCombine (nothing is above the largest address), and
InstCombine rewrites comparisons of pointers converted to integers. So ir
instruments the module before any pass, as it does for divisors:
`checkPointerRelations` puts `__vereda_check_same_object(p, q)` before each
relational `icmp` on two pointers. The function is declared as the dereference
check is (nounwind, inaccessible memory only, capturing nothing), so the passes
keep the call but do not treat the pointers as escaping. The call carries
`vereda.expr` metadata with `SAME-OBJECT(p, q)` when both operands are loads
of locals a declare record names, which is all ESBMC's imported tests need.

Rejected: checking at the encoder's `icmp` (the comparison may be gone or
turned into an equality), and checking `ptrtoint` comparisons (a program may
compare addresses as integers, which C defines).

The check is made only on IR clang produced (`llvm.ident` names clang): Rust
defines the ordering of raw pointers by address, and hand-written IR has no C
semantics. The library models are linked after the instrumentation, so a
comparison a model might make is not checked (none makes one now). Loop
summaries accept the call as they accept the
dereference check.

## Semantics

The walker's check holds where both pointers have the same object, offsets
aside, so one past the end, and further, is the same object, as ESBMC's
`same_object2tc`. Object 0 holds both null and the addresses outside the
program; ESBMC keeps them apart (two null pointers, or two pointers made from
integers, are one object; null against such an address is not), so the check
also asks that both or neither pointer be null. A failed check prunes its
path unless `--multi-property` is given, as the divisor check does.

ASan with `-fsanitize=pointer-compare` and `detect_invalid_pointer_pairs=2`
agrees on the stack, global and null cases of the new tests; it says nothing
about addresses outside any object it knows (`(char *)0x10`), where ESBMC and
Vereda report null against such an address.

## Tests

New: `tests/vereda/ptr_relation_*`. Promoted to CORE: `esbmc/github_1537-assume`,
`esbmc/github_1537-no-assume` and `esbmc/github_273_fail`. The two github_1537
tests also kept an `\bassertion str0 <= str1$` expectation, ESBMC's wording
for a failed assert that #862 meant to drop: the drop pattern did not match
after a written `\b`, and now does; no other imported test changes with it.
Eleven imported tests run with `--ub-pointer-relation-check=false` now, as
their test.desc asks.

Remaining gaps: the `SAME-OBJECT` line is printed only for two named locals
(ESBMC also prints `&x`, `p + 1` and member expressions); the `[INFO] Checks`
line lists `pointer-relation` for IR not compiled by clang, where the check is
not made.
