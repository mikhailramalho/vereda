# Wrapped octagons for k-induction (#1783)

## Analysis and proof

At the first retry after an inconclusive safety step, infer loop-head
ranges and congruences for x, x+y and x-y. Negation supplies the other
orientations. Each row uses its source bit width. Branches intersect
ranges in signed or unsigned order, then propagate each endpoint through
related rows. Joining uses the gcd of the strides and phase difference.
Round nonwrapping arcs inward to the residue. Across uncertain wrap,
retain only factors shared with the bit-vector period. The implementation
uses unsigned 128-bit intermediates for widths up to 64.

Keep live dimensions, explicit pair relations and simultaneous phi
renaming. Track whole, non-escaping scalar globals and static allocas.
A worklist joins call inputs and relates returns and modified cells to
frozen entry values. It handles recursion without native stack descent.
Widen at retreating edges and on summary growth using comparison constants,
their neighbors and both order cuts. A descending pass recovers precision.

The ordinary walker checks every candidate at entry and preservation.
It reads cells from arrival memory. Source witnesses omit alloca addresses.
Independent root and inner obligations still apply. Retired or unrelated
settled headers need no new claims. No array contents, havoc semantics or
ranking logic changed.

## Choosing projections

* A dense ECA trial took 107.8 s. Avoid crossing unrelated literal-only
  cells. Their values still feed arithmetic, and intervals keep finite
  sets. Use transitive cell footprints and a backward slice rooted in
  functions reaching the unreach-call target. Forced analysis time on
  discover_list fell from 113.64 s to 2.16 s. Extra symbolic anchors
  raised it to 9 s and were dropped.
* Follow only explicit call-summary links. A new correlation at a join
  needs an existing row or changes in both operands. Direct copies keep
  explicit rows and identity. Stop the unreach-call slice at reach_error.
  A noreturn call directly before unreachable has no clobbered state to
  pass on. Invokes still have unwind edges. On discover_list the sparse
  version took 0.93 s. It removed 232 interval overlaps from unused
  proposals and preserved all 183 overlaps in proofs.
* A depth-one SAT model supplies already bound integer phi and invariant
  values. A refined query replaces an abstract sample. No new solver
  query is needed. Keep the group if a value is missing. Otherwise
  discard proposals already satisfied by the sample. If earlier lazy
  claims already exclude it, require a missing unary dimension or a
  residue implied by a queued equation that also excludes the point.
  Keep helpers together across headers.
* Rejecting every such group lost the high-bit proof and eight nested
  runs. Treating an offset by a fixed input as a separate coordinate
  raised nest-if3 from 1.31 to 2.05 CPU seconds. Recognizing the existing
  relative bound restored 1.29 s.
* Substitute earlier unary bounds into equations to remove implied
  ranges. A queued equation may fail induction while a low-bit claim
  survives, as in the bounded callee test. Keep those residues. Skip a
  binary range when one queued equation determines each changing operand
  from the rest, requiring an odd total coefficient for each. This
  selects a sparse basis and does not assert logical implication.

## Checks

Eight C families exercise wrap, high-bit distance, signed conversion,
odd strides, overshoot, constant sums, callee writes and nested updates.
At maximum k = 5 and widths 8/16/32/64 under ILP32 and LP64, both versions
reject all 64 false runs. Main at 54ced62c4 proves 46 of 64 safe runs.
The new proofs cover all 16 callee and nested cases plus 64-bit counters
in the ILP32 wrap and overshoot cases.

Clang 21 with AddressSanitizer and UndefinedBehaviorSanitizer confirmed
all 128 native outcomes on a finite input stream and 24 additional
controls. The parity witness agreed with x % 2 == 0 on 131072 inputs
per ABI. Retain the original 0,5 and parity programs as proof gains.
Separate 0,5,1 and xor cases preserve the inconclusive controls.

Units exercise phi swaps, cells, 4096 double-call levels, high-bit
strides, repeated terms and i128 fallback. A step of 512 becomes a
singleton after truncation to i1, i7 or i8. Form exclusive bounds by
adding one in the destination width. An assertion-enabled harness
joined every pair at widths one through eight and checked 2,736,908
endpoint memberships and representations across casts and arithmetic.

## Validation and corpus

The initial timings and full suite compare 6d671130d with 54ced62c4.
After merging 522ab395e, the induction, solver and invariant subset
passed 1154 checks with two known skips. The original inner 0, 5
cycle now proves at bound one by its checked remainder modulo five.
A 0, 5, 1 cycle keeps the bound-three back-edge test from #1704.
Both passed native Clang 21 address and undefined behavior checks
on ILP32 and LP64.

The initial suite passed 5718 checks with six expected skips. Of 5494
comparisons, conditional_counter_highbit gained a proof on both ABIs.
No answer was lost and no peak RSS increase exceeded 10%. Nine timing
controls repeated in head, main, main, head order stayed within 1%.
A nested false suffix that took 4 s and 79 MiB in an early trial
returned to 2.85-2.97 CPU seconds and 61-63 MiB after model filtering.
Main used 2.80-2.95 s and 61-64 MiB.

SV-Benchmarks eb5dbd4c21732c7a6bea1d66a81ac32d29cc8c26. All tasks
select unreach-call and ILP32. Use incremental BMC and k-induction,
120 s wall time and 8 GiB address space. Counts below give true,
false reachability, timeout and allocation failure in that order.

| Group | Main | With octagons |
|---|---:|---:|
| loop-invgen | 28/1/0/0 | 28/1/0/0 |
| loop-lit | 26/0/6/0 | 27/0/5/0 |
| loop-zilu | 26/0/1/0 | 26/0/1/0 |
| loop-acceleration | 21/18/4/0 | 22/18/3/0 |
| loops-crafted-1 | 31/4/10/10 | 32/4/12/7 |
| loop-invariants | 8/1/1/0 | 8/1/1/0 |
| #1696 ECA | 0/6/4/0 | 0/6/4/0 |
| #1696 controls | 31/19/0/0 | 31/19/0/0 |
| Total | 171/49/26/10 | 174/49/26/7 |

Three timeouts became proofs. Allocation failures on tasks 152, 160
and 161 became timeouts. No answer was lost or wrong. On 220 common
answers CPU time totaled 615.04 vs 543.26 s and wall time 620.20 vs
548.45 s. The largest peak RSS rise was 2.3%. Shared-host totals are
descriptive. Seven timing controls including tasks 17, 87 and 91
showed no material repeat regression. The domain ran on 104 tasks.
The largest reported time was 138 ms on task 205.

On gj2007b (0.22 CPU s) the new m-x in [-2147483647,1) keeps the
remembered earlier value below the next x. On functions_1-1 (0.19 s)
the return summary of a non-inlined addition preserves parity. In
sumt6 (75.45 s) the old producer supplies the conservation equation.
The new domain gives six separate ranges [0,20000002). The equation
alone timed out. Adding every pair raised sumt4 from 40.49 to 58.04 CPU
seconds. Keeping the independent bounds gave 38.85 s on sumt4 and 78.76 s
on sumt6 in isolation.

### Sampling after the merge

A second 256-task comparison of 07fe22bcd with 522ab395e preserved
all three gains with no losses. CPU time on common answers totaled
592.92 vs 557.62 s. On tasks 209-211 the step sampled only SSA inputs.
Missing cell values kept seven redundant proposals and triggered four
extra step queries. Sampling the original model gave zero for both
p_last_write and q_buf_0 at each active header.

A separate trial retained the persistent byte map at depth one and
read existing terms only for complete scalar globals in the domain.
It kept any residue refuting the sample even when a queued equation
also refuted it. Otherwise j == value could suppress parity before
failing preservation and delay the bounded callee proof from k=1 to 3.
In trial, merged, main, main, merged, trial order, mean CPU seconds
for main / merged / trial were 0.680/0.775/0.700 on task 209,
0.800/0.900/0.820 on 210 and 1.015/1.125/1.040 on 211. The final
implementation also caches eligible globals per step invocation and
validates every byte before consulting the model.

With the inner back-edge checks from #1704, an inner projection can
mention an enclosing phi that the inner body never reads. Missing j
kept three redundant claims on callee_several_inner_false. Two runs
rose from 2.51-2.52 CPU seconds and 59 MiB to 2.89 s and 79 MiB.
Including already bound enclosing phis let the same model rule out
the retry. An isolated run took 2.48/2.44 s and 59 MiB on ILP32/LP64,
and all 503 focused checks passed.

The broad residue rule raised vnew2 (184) from five base checks to
twelve, 0.90 to 1.60 CPU seconds and 52.3 to 59.1 MiB. Pairwise sums
modulo six excluded the step model. No single queued equation implied
them. When earlier claims already block the model, the final rule keeps
the exception only for a refuting residue directly implied by one queued
equation, using the same coefficient and offset test as subsumption.
A missing unary dimension still qualifies separately. This preserved
the bounded callee parity proof and restored five checks, 0.90 CPU
seconds and 52.4 MiB on vnew2 in isolation. All 503 focused checks
passed and all three new benchmark proofs held.

### Final comparison with 522ab395e

The final build passed 5738 tests with six skips. Of 5512 comparisons,
conditional_counter_highbit gained both proofs and none were lost.
For ten suite controls on fixed cores, run in head, main, main, head
order, mean CPU time differed by at most 1.7% and peak RSS by less
than 2%. Both callee_several_inner_false configurations matched main's
memory use (59 and 58 MiB). The largest increase was lib_getaddrinfo,
191 to 194.5 MiB.

On the same 256 tasks the final build repeated all three gains and
lost no answers. True rose from 171 to 174, false stayed at 49 and
timeouts at 26. Tasks 152, 160 and 161 again went from allocation
failure to timeout. There were no wrong answers. On 220 common answers,
no peak RSS increase exceeded 10%. Total seconds on the shared host
were 592.92 vs 550.53 CPU, 597.71 vs 555.76 wall, 43.683 vs 44.365
walking and 405.205 vs 359.908 solving. In the same fixed-core order
vnew2 averaged 0.92 CPU seconds on both builds. ECA tasks 209, 210,
211, 213, 215 and 216 still cost 0.015-0.030 extra CPU seconds each.

## Producer overlap

Replay of all 102 main induction proofs found 501 distinct task, role,
header and claim rows with entry and step evidence. A single domain row
covered 183. The table counts matches over old rows by producer, once
per task, header and claim. Producers can coincide. Useful means retained
in a proof, without claiming necessity. All includes unused proposals.
The diagnostic folds constants, repeated terms, signs and invertible
odd scales and checks compatible low bits, moduli and range containment.
It does not combine separate rows.

| Producer | Useful | All |
|---|---:|---:|
| Wrapped intervals | 100/241 | 253/5283 |
| Global cells | 2/140 | 3/2712 |
| Relational at header | 28/37 | 251/960 |
| Comparison inner | 8/9 | 40/448 |
| Inner bounds | 16/17 | 217/278 |
| Path equalities | 4/14 | 12/108 |
| Affine recurrences | 4/10 | 10/51 |
| Remainders | 12/12 | 26/37 |
| Differences | 7/11 | 12/33 |
| Sequential | 2/5 | 18/32 |
| Strides | 3/3 | 15/24 |
| Comparison ranges | 1/2 | 3/24 |
| Recurrence bounds | 3/4 | 5/10 |
| Distances | 1/2 | 1/5 |
| Conditional counters | 2/4 | 2/4 |
| Sizes | 0/1 | 0/1 |

Uncovered affine, difference and path rows include sums over three
or more variables. Weighted minepump correlations and sets with holes
also exceed individual projections. No quotient-product, global residue
or global recurrence row survived in these proofs.

### Removing scalar producers

In a separate build disable only scalar phi output, leaving global
effects and conditional bounds intact. Scan 1649 active induction
configurations with both disabled, including 357 imports. An imported
incremental-26 timeout reached neither producer. Rerun all 114 emitting
configurations with both enabled and each applicable removal alone.
Flag counts compare CPU time and peak RSS increases over 10% in a
single pass. The joint row uses the scan, not a paired timing replay.

| Disabled | Cases | Lost proofs | CPU flags | RSS flags |
|---|---:|---:|---:|---:|
| Stride | 54 | 8 | 2 | 0 |
| Remainder | 112 | 0 | 5 | 2 |
| Both | 114 | 0 | 24 | 2 |

Removing stride alone loses all eight signed-wrap proofs. A queued
modulo-six proposal blocks parity selection, then fails across wrap.
Removing remainders alone loses two expected drop diagnostics on
remainder_wrap_false. On several_inner_safe it raises CPU time from
0.71/0.69 to 6.30/6.22 s and peak RSS from 50/51 to 95/95 MiB.

The added guarded-wrap pair isolates a proof loss for either removal
that omits remainders. Increment x by three, return on x < old, then
check divisibility by three after the loop. The domain loses the odd
factor before observing the guard. The earlier checked proposal proves
it at bound one. Without it both ABIs give UNKNOWN through five.
Incrementing by four fails with every configuration. The four new
runner checks and four native sanitized executions passed separately.
Retain both producers.

## Per-task analysis times

Force the domain once per prepared module, even when the base normally
finishes first. Setup is included in total. Both exclude parsing and
solver work. Median setup/total was 56/430 microseconds. The maxima
were 47.137 ms setup on task 202 and 934.568 ms total on task 137.
All 256 also completed with assertions enabled.

Use the group order above, sorted by unreach-call YAML filename within
each directory. Tasks 196-255 follow the 60-row sample table of
[the #1696 survey](2026-12-12-affine-choice-ranges.md) in order.
Each row gives its first ID, then four consecutive setup/total pairs
in microseconds.

| First | +0 | +1 | +2 | +3 |
|---:|---:|---:|---:|---:|
| 0 | 69/1158 | 55/363 | 101/3394 | 114/1956 |
| 4 | 149/2757 | 97/3491 | 293/6413 | 1173/19479 |
| 8 | 1858/96561 | 117/2431 | 148/3759 | 78/1237 |
| 12 | 46/549 | 53/1291 | 61/830 | 90/1146 |
| 16 | 300/1885 | 415/1915 | 815/2443 | 55/1034 |
| 20 | 45/280 | 85/1254 | 57/1126 | 73/1488 |
| 24 | 112/1190 | 57/1426 | 61/2221 | 52/745 |
| 28 | 46/697 | 56/413 | 45/380 | 56/547 |
| 32 | 50/713 | 60/677 | 55/1303 | 57/360 |
| 36 | 44/585 | 47/989 | 50/554 | 47/779 |
| 40 | 52/559 | 129/777 | 46/549 | 55/568 |
| 44 | 49/622 | 43/320 | 43/323 | 40/498 |
| 48 | 49/335 | 46/349 | 52/204 | 61/690 |
| 52 | 48/797 | 44/543 | 52/580 | 51/814 |
| 56 | 52/563 | 51/173 | 51/200 | 43/187 |
| 60 | 40/128 | 47/189 | 28/30 | 43/573 |
| 64 | 53/604 | 49/292 | 52/454 | 55/307 |
| 68 | 30/31 | 53/185 | 55/497 | 48/564 |
| 72 | 47/466 | 52/847 | 63/570 | 49/194 |
| 76 | 31/33 | 53/264 | 36/38 | 46/153 |
| 80 | 54/181 | 49/646 | 53/180 | 58/286 |
| 84 | 54/264 | 41/43 | 50/191 | 48/251 |
| 88 | 57/193 | 54/193 | 57/173 | 49/272 |
| 92 | 48/160 | 45/264 | 48/343 | 51/374 |
| 96 | 48/407 | 50/222 | 58/216 | 26/36 |
| 100 | 53/225 | 52/225 | 66/735 | 56/250 |
| 104 | 54/267 | 52/228 | 47/197 | 54/535 |
| 108 | 48/546 | 121/256 | 48/248 | 54/242 |
| 112 | 44/201 | 43/197 | 170/291 | 35/45 |
| 116 | 45/174 | 31/46 | 48/150 | 36/47 |
| 120 | 44/141 | 59/203 | 58/202 | 49/171 |
| 124 | 37/48 | 47/179 | 41/52 | 53/278 |
| 128 | 51/244 | 50/152 | 47/147 | 53/239 |
| 132 | 44/218 | 53/548 | 56/473 | 86/560 |
| 136 | 50/443 | 1690/934568 | 57/610 | 53/599 |
| 140 | 58/796 | 57/661 | 53/1141 | 61/1183 |
| 144 | 58/1895 | 57/1220 | 68/1786 | 75/1560 |
| 148 | 46/402 | 49/483 | 45/215 | 58/1111 |
| 152 | 77/447 | 60/287 | 53/706 | 47/1228 |
| 156 | 58/1566 | 54/1601 | 42/347 | 51/949 |
| 160 | 56/540 | 53/487 | 50/744 | 54/460 |
| 164 | 54/884 | 46/405 | 52/4856 | 64/5848 |
| 168 | 83/4679 | 82/4675 | 81/431 | 60/841 |
| 172 | 62/857 | 50/195 | 52/906 | 62/1531 |
| 176 | 56/2375 | 74/3336 | 76/4774 | 83/8061 |
| 180 | 89/10706 | 102/14009 | 52/55 | 90/906 |
| 184 | 52/611 | 52/54 | 44/156 | 54/149 |
| 188 | 54/377 | 57/186 | 37/48 | 52/353 |
| 192 | 46/268 | 50/382 | 38/49 | 49/185 |
| 196 | 39307/158462 | 39528/158136 | 42041/161205 | 42777/165526 |
| 200 | 44835/172173 | 38217/162350 | 47137/171142 | 41937/164720 |
| 204 | 42692/164242 | 41459/167844 | 333/19897 | 396/19943 |
| 208 | 619/33901 | 459/44191 | 596/26148 | 736/32178 |
| 212 | 385/20070 | 507/21256 | 576/26641 | 519/28116 |
| 216 | 645/34806 | 109/470 | 103/413 | 96/111 |
| 220 | 230/242 | 128/393 | 104/107 | 104/107 |
| 224 | 123/436 | 106/111 | 119/124 | 115/119 |
| 228 | 129/399 | 115/119 | 117/122 | 117/122 |
| 232 | 123/409 | 119/123 | 119/123 | 125/130 |
| 236 | 133/419 | 123/128 | 128/136 | 123/128 |
| 240 | 122/432 | 117/121 | 121/125 | 118/123 |
| 244 | 133/429 | 125/130 | 134/139 | 120/125 |
| 248 | 132/417 | 126/131 | 121/125 | 129/133 |
| 252 | 123/402 | 130/136 | 130/135 | 132/148 |

Follow-up issues: #1675, #1782, #1784.
