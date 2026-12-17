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

Follow-up issues: none
