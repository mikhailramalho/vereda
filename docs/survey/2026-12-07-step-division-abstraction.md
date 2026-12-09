# Division abstraction in the inductive step (#1110)

Recorded 2026-12-07. Local measurements on cores 26-31, not the perf box.

#1104 found the slow step of hardness file-152 spends its time on eight 32-bit
signed divisions, and that the same query with the divisions as one
uninterpreted function is UNSAT in 2.9 s. The step now builds every integer
division and remainder as an application of an uninterpreted function, one per
operation and width; hash-consing and the exact constant folds stay. The
function admits the exact interpretation, so UNSAT proves the exact step.

On SAT the step solves again with every application equated to its exact
bit-vector operation, in a pushed scope that is popped afterwards, so the
retained solver resumes the next bound with the abstract query. The fallback
adds all equations at once rather than refining the divisions the model got
wrong. An SMT dump of the step includes the equations, so it describes the
exact step. The base case and ordinary BMC are unchanged; floating-point
division keeps its encoding. No time limit decides anything.

Tests: `kinduction_division_abstract_{safe,false}` (the abstraction alone
proves it, and a real violation) and `kinduction_division_exact_{safe,false}`
(signed and unsigned 32- and 64-bit division and remainder that need the
exact fallback; the false one fails at bound 3, after resumed exact solves).
All four ran natively under ASan and UBSan. The vereda suite and the
k-induction subset pass.

On the 10 hardness timeouts of #1095 (60 s, `--property unreach-call
--k-induction --max-k-step 3`): file-152 is proved at k = 1 in 9.6 s (base
solve 5.1 s, abstract step 4.2 s; it timed out before), and
operatoramount_amount250 file-60 is proved at k = 1 in 57.6 s (base 10.7 s,
step 46.6 s). Both proofs came from the abstraction. The other eight still
time out, most of them in the base case (#1111). No wrong answer.

Follow-up issues: #1111 (base-case solves).
