# Unsigned carry under complement comparisons (#1827, #368)

Main proves the safe guarded addition, but retains a `bvuaddo` predicate
conjoined with the guard at both data models. Independent operand ranges
cannot express the relation between an operand and the complement of the
other. This is a folding gap, rather than a wrong verdict.

For width w, let M = 2^w - 1. Unsigned complement satisfies ~b = M - b,
so a + b > M if and only if ~b < a. This identity includes equality:
a == ~b gives the largest sum that does not wrap. It is valid at any
bit width, including one bit, without evaluating a potentially wrapping
host-language sum.

The unsigned overflow decision now asks the existing comparison decision
about that strict order and its inclusive negation. It tries both operand
orientations because Boolean facts preserve their operand order. The pair
order analysis also accepts complements of leaves. Its existing five rows
remain a partition of the values of the compared expressions; the proof
never requires their independence. This admits strict safe guards and
equality facts as well as the original inclusive guard. Signed comparisons
alone still leave unsigned carry undecided when both outcomes are possible.

These are exact implications. Recursive queries use the existing shared
decision budget, retain the range fallback and leave undecided checks to
the solver. There is no new budget, timing switch, global path-dependent
cache or weakened property. Restoring the encoder facts restores the
original overflow term.

The extended unit test derives its expected answer by enumerating concrete
unsigned arithmetic independently of the term builder. At widths one
through four it checks all input pairs for nine complement comparisons in
both polarities, including mixed outcomes at strict boundaries. It checks
both the decision API and encoder fact learning/restoration. Additional
cases cover widths 1, 8, 32, 64 and 128, unrelated operands, and signed
facts that do not establish unsigned carry. The existing paired signed
and unsigned order truth-table remains enabled. Both borrow and carry
chains explicitly check the shared decision budget.

The new safe and failing C fixtures use checked unsigned addition, so
wrapping boundary values have defined C behavior. Both data models check
reach_error under the unreach-call property. A formula regression requires
the safe fixture to reduce to `(assert false)`, which main does not do.

Clang 21 ASan and UBSan executions cover the Cartesian product of zero,
one, the two middle unsigned values and the maximum value. All 150
executions across the three fixtures and two data models agree with the
expected result. The 64-bit executions are native. Native i386 execution
was attempted for every new C fixture, but the environment rejects it
with SIGSYS (`Bad system call`); the 32-bit matrix therefore runs under
an i386 emulator as supplemental validation, not native validation.

The 24-task verdict sample covers the new twins, unsigned borrow facts,
paired sign facts and relational borrow/order failures. Main and candidate
agree on all answers: six successful and eighteen failed. There are no
wrong answers or lost answers in this sample. No performance measurements
were used.

The two requested ctest label halves reached their outer deadlines and
were continued by exact uncompleted test name. Both 3,253-entry manifests
are fully accounted for: 6,281 passing entries and 225 skipped entries
(221 FUTURE and four KNOWNBUG), with no unresolved failures or missing
entries. Two native sanitizer integration checks initially failed to
reserve shadow memory under the verifier address-space cap; both pass
with native sanitizer execution exempted, while verifier subprocesses
remain capped. The two remaining FUTURE accumulator cases were retried
with their normal harness timeout intact and ended as skipped.

Follow-up issues: native i386 ASan and UBSan validation on a host that permits i386 system calls.
