# Induction through recursive callbacks

Issue #2057 groups five unreach-call timeouts. The recursion refusal
identified four expected TRUE tasks and one expected FALSE task in the
49d1f9767 rerun. A direct inspection of the lowered call graph found
that none of the four safe tasks has a path from main to an error call.
Their callback cycles can still exhaust any finite recursion bound.

The reachability worklist already follows every defined call and its
continuation in its first pass, including edges back to visited functions.
A fixed point without any error call proves the property even when
invariant loads prune no branch. Use that result in k-induction when
a call cycle is reachable from the entry. Applying it to acyclic graphs
skipped 29 checks of induction, unsupported cases and witness contents
across the regression shards. Acyclic calls keep the ordinary proof and
witness paths. Keep existing refusals for
unsupported calls and thread creation. The ordinary walk still handles
explicit bounds and formula dumps. Two slot tests and a witness test
now call reach_error on an incorrect load as well as checking the
assertion, so both property modes still exercise induction.

When the graph contains a potential error, admit a recursive cycle
entirely below a loop header. The base and step walk the actual calls,
including writes and return values, to the current bound. Recursion
cuts remain obligations even in assumed iterations. A reachable cut
prevents a proof. Re-entering a function above the loop body still
invalidates the enumeration of outer header invocations. The recursion
claim mutation can now run without disabling the outer recursion guard.

## Paired driver runs

Wall time in seconds includes compilation, with LP64, k-induction,
the unreach-call property file and a 60 s limit per task. Both runs
used d157e5a35 as the base. The four gains all came from the
control-flow proof. Each produced a correctness witness.

| Driver | Expected | Main | With change |
|---|---|---|---|
| hid-primax | TRUE | timeout | TRUE 1.01 |
| dvb_dummy_fe | TRUE | timeout | TRUE 1.02 |
| ec100 | TRUE | timeout | TRUE 1.11 |
| tifm_core | TRUE | timeout | TRUE 1.21 |
| vfio | FALSE | timeout | timeout |

The group went from zero to four correct results out of five.
The vfio call graph reaches an error target. Induction still refuses
a stack allocation in vfio_group_fops_unl_ioctl. The safe recursive
regression needs an actual induction proof. The false twin reaches
the error in the callee, and the deeper cut tests remain UNKNOWN.

## Deferring the step behind recursion cuts

Admitting the recursion made esbmc-k-induction/digital-controller 560
times slower. A ten-trip loop calls a recursive float filter whose depth
reaches ten. Before, the step was unavailable and the base unrolled the
loop, finishing at bound 11 in 0.02 s. After, each bound from 1 to 10
also ran a step, and every one was inconclusive because its recursion
cut was reachable. Exact float solving took 0.006 s at k = 1, 15 s at
k = 5 and 62 s at k = 9: 110 s and 1.9 GB in all.

The step can only admit recursion inside a loop body, and it keeps
every recursion cut as an obligation in each iteration, from a header
state that includes the reachable one. If the base reaches a recursion
cut at bound k, the step at the same depth reaches it too and cannot
hold. The driver now treats such a cut as base work: while the base's
solver reports a recursion cut reached, the step waits for the next
bound. It runs as before at the last configured bound. No threshold is
involved. Deferral only reorders work, so every answer keeps its
soundness argument; for the loop whose body holds the cut, a skipped
step could not have held.
The safe callback test still proves at bound 3, now after two deferred
bounds.

| Test | Before admitting recursion | Admitted | Deferred |
|---|---|---|---|
| digital-controller, wall s | 0.15 | 109.8 | 0.15 |
| digital-controller, peak MB | 49 | 1955 | 49 |

## After merging main

Main's reachability proof (#2071) now returns its own result for a
traversal that finds no target, and finishes the run under the default
step limit, so this change keeps that result and drops its own
three-way one. The control-flow test now runs without a step limit.
Current main already proves all eight driver tasks of the group (the
32_1 and 43_1a variants of the four above) before unrolling, and this
change gives the same answers at the same speed:

| Driver | Main | With change |
|---|---|---|
| hid-primax | TRUE 0.27, 0.27 | TRUE 0.27, 0.27 |
| dvb_dummy_fe | TRUE 0.35, 0.33 | TRUE 0.35, 0.34 |
| ec100 | TRUE 0.37, 0.36 | TRUE 0.37, 0.35 |
| tifm_core | TRUE 0.43, 0.38 | TRUE 0.43, 0.39 |

The admission of recursion in the step remains for loops whose call
graph does reach an error call, as in the callback regression tests.

Follow-up issues: none
