# Do-loop entry claims with the merged importer (#1814, part of #1159)

The importer merged in #1709 inserts witness markers only at while and for
conditions. All four claims in each do-loop witness from the closed #1786
draft were rejected as unsupported locations. This change adds do placement
to that importer; it does not bring back the earlier importer draft.

For a literal, main-file `do` keyword at the requested function, line and
column, the private translation unit now contains:

```c
do if ((__vereda_marker((claim)), 1)) body while (condition);
```

The marker observes the state before the first body execution and before
each subsequent execution. A continue still evaluates the trailing condition;
a false condition exits without another marker evaluation. The always-true if
adds no loop and leaves the complete original body and trailing test intact.
It also keeps claim operands outside declarations in a compound body.
No brace or semicolon search is needed for a single statement body.

The front end requires one matching AST insertion point and a literal keyword
with its known token length. Macro-generated keywords and locations at the
trailing while or its condition are rejected. While/for condition placement
continues to use its existing prefix, including macro conditions. Only the
private copy is edited. The merged backend still requires the marker to be in
a natural loop header, a unique corresponding original loop start, and
available original operands of the same types. Candidate initialization,
induction checking and removal are unchanged. This adds no assumptions to the
original program and relaxes no expression checks. In particular, the draft's
division claim remains rejected by the merged front end.

## Reproduction and regression tests

The draft's safe and false programs and companion witnesses are now active
regressions at both ILP32 and LP64 with unreach-call and k-induction up to four.
The error condition uses the equivalent unsigned low-bit test instead of
remainder. Three candidates must import at the body header. On the safe
program the `i != 0` claim must be rejected, since the first entry has `i == 0`.
The false twin still reaches its error after the recurrence adds nine instead
of eight. The safe recurrence adds eight.

The current merged verifier can already prove this safe program without the
witness, unlike the earlier draft surveyed on December 12. Therefore verdicts
alone do not reproduce the missing placement: requiring imported candidates
and rejection of the initial-state claim makes the regression observable.
Before this change the front end drops every claim and both widths report
SUCCESSFUL for safe and FAILED for false. After placement the same verdicts
remain, with three imported candidates. The named pair is the comparison
sample; no wider task sweep or performance study is needed.

The YAML/clang boundary tests additionally cover body-local shadowing,
continue, an unbraced comma-expression body, immediate first-iteration errors
paired with the false `i != 0` claim, macro-generated do rejection and
trailing-while location rejection. Both target widths pass. The valid outer-variable claim must remain retained;
the shadowing test would fail if it bound the body's local declaration.

Every new program variant was compiled with clang and ASan+UBSan for both
widths. At 64 bits all safe variants exit zero and all false twins reach their
explicit trap without a preceding sanitizer diagnostic. Leak detection was
disabled because it cannot run under this runner's tracing restrictions.
At 32 bits execution is blocked by SIGSYS, even for an unsanitized program
whose main only returns zero. Thus native 32-bit sanitizer agreement remains
unverified here; compilation succeeds and verifier checks pass at both widths.
As a supplemental check, all 32-bit sanitizer variants were executed under
qemu-i386: safe variants exited zero and false variants reached their traps.
Emulation does not replace the requested native check.

## Full-label validation

Both requested ctest parity halves were run with six jobs and the prescribed
external limit. They completed 3251 and 3225 cases respectively before that
limit. The 26 remaining ordinary cases passed in a separate run. Two native
sanitizer tests initially inherited the verifier address-space cap and could
not reserve ASan shadow memory; both passed when rerun with native processes
exempt and verifier invocations still capped. The final unique-case totals
are 6279 passed and 224 skipped, with one existing FUTURE
summary_count_accumulator case unfinished at the external limit even on retry.
The other pending FUTURE accumulator run completed as a skip at its internal
test timeout. Neither accumulator run uses witness import. No timeout was
counted as a program answer. All four focused regressions pass.

Follow-up issues: native 32-bit ASan+UBSan execution on a runner that permits 32-bit processes; completing the existing FUTURE accumulator checks beyond this run's limits; broader candidate expression definedness remains outside this placement change, as recorded under #1159.
