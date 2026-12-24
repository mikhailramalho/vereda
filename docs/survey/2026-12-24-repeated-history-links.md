# Repeated observations of immutable heap links

The allocation-order proof from #2594 works when the program holds
each link in a temporary. With `p->previous && p->previous->previous == p`,
the guard and dereference can instead read the same field twice. A history
row admits many generations, so the second observation could independently
select null even when the first was non-null.

## Proof and lifetime

Certify a link at its load. As in #2594, all possible root generations
must initialize the entire field with null or a strictly older pointer
from the closed set of sites. The loop has no releases or opaque effects.
All stores must target checked fresh allocations. A write through an
older alias, a partial overlap or a missing initializer invalidates the
certificate. Cache this static result by root PHI and byte displacement.
Only simple pointer reads in the default address space participate.

The observation table is separate and lasts one header visit. The first
component of a path is the actual pointer PHI. Extend it with each field
offset, using the dominating load of the preceding path as its name.
The allocation tag cannot serve as that name because two saved pointers
can denote different generations from the same site. At a branch where
the previous read does not dominate, start a new group.

At every hop check the dominating observation of its prefix for null.
By induction on path length the base is identical if the prefix was
valid. The initialized field has not changed, so it denotes the same
pointer on both reads. Reuse the value only on the historical arm and
keep exact stores intact. Apply equality and the prior strict-age proof
only while the full path is valid. All other observations retain the
ordinary abstraction.

## Measurements

Compared with eca09a3e2 on unreach-call, k-induction and maximum k of
five, 35 small programs at both widths gave 14 additional proofs. These
were a saved root and a retained root at two and three hops, an interior
field, a repeated null test and a comparison across a branch. Nine
UNKNOWN and five 20-second cutoffs became proofs. All 14 previous
proofs remained, including the exact newest-tag correlation from #2582.

In a paired 64-bit rerun at 60 seconds, the two-hop saved root went
from UNKNOWN in 17.844 s to a proof in 0.180 s. Three hops went from
the cutoff to 0.096 s. These are single measurements under load, using
the same -O1 build settings. At maximum k of one, the separately
generated repeated chains of two, three, four and six hops all proved
at both widths. None of their self-link twins proved. Direct unrolling
to five found all eight counterexamples on both builds.

Direct unrolling to five also found all 42 violations in the original
matrix on both builds. Those included different roots at one site,
different offsets, differing prefixes with equal last offsets, branch
updates, mutation through aliases and replacement after free.
Induction found the same violations. Two 64-bit negatives on the new
build exceeded the initial 20 seconds under load and needed a rerun.
On CPU 27, serial runs in both orders took 17.8 and 20.1 s on main
and 17.5 and 16.6 s here for the interior mutation. The self-link took
20.2 and 21.0 s on main and 17.3 and 18.7 s here. All four pairs
reported the violation.

The 40 unreach-call tasks from #2594 used their declared data model,
maximum k of four, 12 seconds and 3 GiB per run. Both builds gave 11
TRUE and nine FALSE. Eight UNKNOWN and twelve cutoffs became four
UNKNOWN and sixteen cutoffs. Rerunning shared_mem1, dancing, dll-01-2
and dll-circular-2 at 45 seconds gave UNKNOWN on both builds in each
case. No additional SV-COMP verdicts were measured. Limits only apply
to the experiments.

The focused heap, history, frame, pointer and points-to regression
selection had 313 passes, four skips and no failures.

Follow-up issues: none
