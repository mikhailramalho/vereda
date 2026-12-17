# Guarded local offsets and changing links in induction

The two LP64 unreach-call tasks from #1594 already pass on main at
1ae21e21d. I used the 32_1 ldv-linux-3.4-simple YAML inputs (.i), Clang
23 and -m64 --incremental-bmc --k-induction --max-k-step 3. Times are
single verifier runs in seconds.

| Driver | Main | Revised | Proof on both |
| --- | --- | --- | --- |
| paride--kbic | 0.072 | 0.073 | Invariant global loads exclude all error calls |
| misc--vmw_balloon | 0.809 | 0.458 | k-induction at bound 1 |

Kbic still supplies no local bound for the mode load described in the
[earlier survey](2026-12-12-ldv-local-index-link-closures.md). Its proof
bypasses the step. Deriving a range from the array size or the success
of earlier accesses would assume the very bound needed by the audit.

The private-local audit can use a comparison on a dominating edge when
known bits alone do not bound an integer displacement. Share the branch
range query with divisor candidate generation. Follow integer casts and
constant arithmetic with wrapped ranges, checking each operand where it
is consumed. A bound applies to the compared SSA value. A new load or
nondeterministic call needs its own bound. Every intermediate address
still has to fit the local and the complete capture audit still applies.

For changing links, the induction path through headerState already
allows arbitrary pointer phis for load recurrences and applies the loop
write footprint to memory. This covers symbolic seeds and link changes
without enumerating a finite graph. Keep the separate acyclic graph
and stability checks for termination ranks. An initial graph alone
cannot justify a rank after a mutation.

| New test on both widths | Main | Revised |
| --- | --- | --- |
| kinduction_local_guard_safe | UNKNOWN through 5 | SUCCESSFUL at 1 |
| kinduction_local_guard_unknown | UNKNOWN through 2 | UNKNOWN through 2 |
| kinduction_changing_links_false | FAILED at 3 | FAILED at 3 |

The second test assumes a range after forming the address, before the
dereference. The third can start at a, move to b, replace b's successor
with c, then reach c and report the failure on the next iteration.
Host Clang 23 ASan and UBSan executions returned zero for both local
tests and reached the error handler for changing links, without sanitizer
diagnostics. The harness returned two for the first twelve nondeterministic
calls and zero afterwards.

The related local, link, pointer, capture and arithmetic selection ran
272 CTest entries. 268 passed. Both widths of explicit_state_local_safe
and termination_private_cell_assume_safe skipped with the same verdicts
as the baseline.
