# Threshold widening and narrowing in the thread product

Signed thresholds gained one real proof and tightened two other invariants.
Narrowing added no proofs. I would keep the current policy. The gain
comes with a measurable cost on unsuccessful searches, and these results
alone give little reason to extend the sequential numeric closure from
#2251 and #2256 to threads. This experiment varies the numeric policy
inside the existing thread product. It does not test a new control
partition or scheduling model.

| Policy | Safe proofs | Unsafe certified | Work, million entries | Analysis CPU seconds |
| --- | ---: | ---: | ---: | ---: |
| Current unsigned extrema | 35 | 0 | 1,047.39 | 202.31 |
| Signed thresholds | 36 | 0 | 1,080.11 | 210.72 |
| Extrema then narrowing | 33 | 0 | 1,134.80 | 226.97 |
| Thresholds then narrowing | 33 | 0 | 1,115.77 | 219.13 |

## What improves

The gain is `goblint-regression/13-privatized_69-refine-protected-loop-interval_true`.
A producer increments the mutex-protected counter g only below 1000.
The consumer waits while g is nonpositive and checks that it is zero.
The comparison supplies the threshold needed to keep the counter bounded.
The isolated baseline stopped after 67,862 copied entries. Thresholds
closed in 223,922. A complete replay checked the widened result before
the combined run attempted to narrow it.

I also ran the ordinary incremental driver with k-induction, ILP32,
gnu99 and unreach-call on this input. Stock Vereda timed out at 60 s
while solving bound seven. With signed thresholds it returned TRUE at
bound one through the thread invariant in 0.139 s inside Vereda. Changing
the waiting assertion from g == 0 to g == 1 gave FALSE_REACH in 0.043 s.
These are single observations.

Of the 35 common proofs, thresholds tightened 1,446 individual facts in
`pthread-protocols/controller-railway` and 2,152 in
`pthread-protocols/controller-traffic-lights`. No other common proof
changed a comparable bound. Both controllers had the same control tuples
and no weaker comparable facts. The other 33 baseline proofs never
reached a widening site.

## Why the narrowing columns lose proofs

The table measures replacement. If the driver keeps an already closed
proof, narrowing after extrema retains 35 and narrowing after thresholds
retains 36. Neither adds a proof to its starting policy. No replay is
needed to keep an existing proof.

Both controllers failed containment on the replay after one descending
round. Under unsigned widening the first round made three changes for
railway and five for traffic lights. For railway the proposed difference
between two train_state snapshots was [0,4), but the next abstract step
gave [-3,3). For traffic lights a right_of_way snapshot difference of
[-1,1) received [-1,2). The combined policy also lost the protected
counter after 19 changes. Its proposed g snapshot difference of
[-1000,1000) received [-2147483648,1000). These failures were well
within budget. A tighter componentwise intersection need not stay closed
under the sparse difference transfers. Rejecting it prevents an
unjustified certificate. The failed check says nothing about whether a
concrete program can reach an error.

A [small worker](2026-12-19-thread-widening/control.c) increments a local counter up to 100
and may stop early. At LIMIT=100 the baseline declined, while all three
experiments closed. At LIMIT=99 all four declined. Thus the narrowing
probe can recover a spurious error when replay succeeds.

## Where the time went

The 12 pthread/fib_safe-* and pthread/fib_unsafe-* inputs explain 8.04
of the 8.41 extra CPU seconds for thresholds. None gained a proof.
The baseline stopped at about 1.49 million entries per input. Thresholds
spent almost the entire four-million budget on each. Across the twelve
inputs CPU time rose from 4.86 to 12.90 s. A [repeat](2026-12-19-thread-widening/fib-repeat.csv)
with the starting order shifted by two gave 4.82 and 12.86 s. The full
screen was run once. Small time differences elsewhere are inconclusive.

## Scope and method

For #2241 I ran the thread control product in isolation on Vereda
28ad96055d37cfbaf86e69c1bbe811d8262d0537, LLVM 23.1.6, Release, with
the linked C models. I used the 791 unreach-call tasks in Concurrency.set
at SV-Benchmarks eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26 and their YAML
widths and language versions. Clang rejected the two atomic casts in
pthread-atomic-qualifier/atomic-qual-cast on the safe side. This leaves
406 expected-safe and all 384 expected-unsafe inputs.

The driver calls the analysis after IR preparation and the existing
sequential mutex simplification, before bounded exploration. Each task
shares one prepared module across four fresh analyses. Their order rotates
by task index. CPU times cover the analysis and its cleanup, excluding
compilation, IR preparation and solving. Each task had a 60 second wall
limit for the four modes together. This
isolates the cost of the fallback. The ordinary driver can solve a task
before it needs the fallback.

All modes use the same three-update delay, 32 modular differences and
four-million-entry work budget. The baseline widens growing unsigned bounds
to type extrema. Thresholds use SignedThresholds for both ordinary ranges
and differences. For each width the sorted marks include the module's
integer comparison and switch constants and both modular neighbours.
There is no per-task tuning.

For narrowing, a possible error is a flagged terminal edge during ascent.
Stopping there immediately would leave no closed product to narrow.
If a widening site was visited, each descending round joins the initial
state and every enabled transition from a frozen map without widening.
It checks containment at every arrival, including handle identities and
modular differences. It intersects the old ranges and tracked differences
with that image via narrowRange, recovers finite ranges from top and drops
controls with no predecessors in the image. A proof requires an unchanged,
closed, error-free replay, or another complete check after round 32. An
escaping successor, unsupported transition or exhausted budget declines
the proof. The same budget covers both ascent and replay. The measurement
charges narrowing even on a product already sufficient for a proof, to
check whether it learns stronger facts. A failed replay does not fall back
to an earlier proof in the raw numbers.

## Reproduction

The [diagnostic patch](2026-12-19-thread-widening/probe.patch) applies to the revision above
in a clean clone. It changes only the measurement build. Use
the repository's LLVM 23 Release configuration and PyYAML. Set CLANG to
the clang path and SV to an SV-Benchmarks clone.

```sh
git apply --unidiff-zero docs/survey/2026-12-19-thread-widening/probe.patch
cmake --build build --target vereda models -j10
python3 docs/survey/2026-12-19-thread-widening/run.py "$SV/c" "$CLANG" 0 > paired.csv
python3 docs/survey/2026-12-19-thread-widening/run.py "$SV/c" "$CLANG" 0 paired.csv > facts.csv
FIB=1 python3 docs/survey/2026-12-19-thread-widening/run.py "$SV/c" "$CLANG" 2 > fib-repeat.csv
for limit in 99 100; do
  PROBE=0 ./vereda.py --bin build/vereda --clang "$CLANG" -DLIMIT=$limit -m64 \
    --property-file "$SV/c/properties/unreach-call.prp" --incremental-bmc \
    --k-induction docs/survey/2026-12-19-thread-widening/control.c
done
task="$SV/c/goblint-regression/13-privatized_69-refine-protected-loop-interval_true.c"
THRESHOLDS=1 timeout 60 ./vereda.py --bin build/vereda --clang "$CLANG" -m32 \
  --std=gnu99 --property-file "$SV/c/properties/unreach-call.prp" \
  --incremental-bmc --k-induction --witness protected.yml "$task"
```

Run the last command against a saved stock binary for the baseline.
Use PROBE=0 and EXPLAIN=1 together on the two controllers and the
protected counter to print rejected successor bounds.

[Paired rows](2026-12-19-thread-widening/paired.csv) use modes 0 through 3 in table order.
Only proof counts. Open includes an early error, unsupported operation
or exhausted budget. Error records a possible violation after closure,
escaped a failed containment check, and missing a front-end failure.
Work counts copied entries, widen counts arrivals eligible to widen,
passes counts completed descending images and changes includes interim
updates even when the final check fails.

[Fact comparisons](2026-12-19-thread-widening/facts.csv) rerun common proofs. Tighter and weaker
count strict range inclusions per slot or tracked difference at a common
control tuple. Missing bounds are top, with differences also inferred from
operand ranges when possible. Incomparable ranges contribute to neither
count. Dropped and added count distinct control tuples. The counts measure
individual facts, which can be redundant.

Follow-up issues: none
