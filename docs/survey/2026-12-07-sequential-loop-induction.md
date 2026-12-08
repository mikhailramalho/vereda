# Induction over sequential loops in main (#1105)

Recorded 2026-12-07.

The driver now requires one step per loop at the base case bound k.
The call audit admits several unnested loops in main, each entered once.
Loops in callees retain the existing single-loop restriction.

Each step abstracts preceding loops with the existing header havoc and
one iteration, suppresses their checks, drops back edges, and retains exits.
Prefix checks are not proof obligations. Allowing violating prefix states
only strengthens the target obligation. At the target, k iterations from
this abstract arrival are checked before the usual arbitrary-header step.
Checked exits walk to the next loop or program exit. Later loops end paths.
Each loop retains its solver and checked arrival prefix between bounds.
The arbitrary-header obligation is rebuilt after extending that prefix.
The existing checkpoint fallback still restarts when suffix constraints
or completed paths prevent retaining a prefix.

For soundness, take a shortest violating execution. A violation before
any loop is covered by the base case. Otherwise attribute it to the last
loop L visited before it, including code after L up to the next header or
program exit. The transition for each preceding loop covers its final
iteration and exit. All preceding checks hold on this execution, so its
arrival at L survives the assumptions. If the violation is in one of L's
first k iterations, the checked arrival walk finds it. Otherwise start
the arbitrary-header walk k visits earlier. Those k iterations satisfy
the hypotheses; the next checked iteration finds the violation. This
also covers violations between loops and after the last loop. Thus base
safety and all loop steps leave no counterexample. A satisfiable step
only leaves the proof inconclusive.

Six C regressions run at 32 and 64 bits. Two and three loops prove safe;
violations late in loop two, between loops, after the last loop, and in
loop two's first iteration after a long first loop remain UNKNOWN.
All six run natively at 64 bits under ASan and UBSan, with leak detection
disabled for the sandbox. The false cases reach their intended assertion.
The incremental formula test compares both target loops against fresh
walks at bounds 1, 2, 4 and 7, with safe and unsafe variants.

Measurements on CPUs 32-39, two verifier processes, 60 s per task:
`--property unreach-call --k-induction --max-k-step 3`, 64-bit front end.
Times include compilation and process startup; logs are in scratch/.

| SV-COMP task | verdict | proof | wall seconds | peak MB |
|---|---|---|---|---|
| loops/string-1 | SUCCESSFUL | induction k=1 | 0.208 | 40 |
| loops/veris.c_sendmail_tTflag_arr_one_loop | SUCCESSFUL | induction k=1 | 0.206 | 38 |
| loop-acceleration/array_3-1 | SUCCESSFUL | induction k=1 | 0.306 | 77 |
| array-examples/sanfoundry_24-1 | SUCCESSFUL | complete base k=1 | 0.208 | 36 |

The Vereda CTest selection has 3304 passes and 3 skips after reruns.
The full run took 1652.26 s; 13 wrapper failures passed in a 45.73 s rerun.
The wrapper caused 2 cleanup timeouts and hid rustc-path.txt in 11 tests.
The corrected wrapper preserves process groups and supplies that file.
The k-induction subset has 103 passes and 28 skips in 51.07 s.
No nesting, multiple loop activations, or new write-set policies were added.
## Candidates across the loops' steps (2026-12-08)

After the merge with the loop-header candidates (#1093), the step for loop L
also assumes each earlier loop's candidates where it abstracts that loop, on
the arbitrary header state before its one iteration. That is sound because
the proof needs every loop's step at the same bound, and the earlier loop's
own step checks those candidates on its entry arrival and one iteration after
its havoc; its arrival depends only on loops before it, so no step rests on
a later one. All steps must therefore use the same candidates: a candidate
one step drops is dropped from every step, the other steps are walked again,
and the round restarts, once per dropped candidate. Without that,
`kinduction_sequential_drop_false` (a wrong candidate the first loop's step
refutes, which the second loop's step assumed first) is reported SUCCESSFUL.

With it, `github_1092_3_true` (a flag kept in {0,1,2} by the first loop and
asserted in the second) is proved at k = 1 in 0.12 s instead of ending
UNKNOWN after 4.8 s, and `github_1092_2_true`, `interval_widening_delay` and
`multi_property_kinduction_interval_success` turn from FUTURE to CORE.
Several-loop mode now admits loops in any entry function, not one named
main, and a bound stops at the first inconclusive step.

Follow-up issues: nested loops and loops in loop-body callees remain #1106;
several loops in a callee remain unsupported; printf in a loop remains #1107;
invariants for callee loops from the call-site state remain #1129.
