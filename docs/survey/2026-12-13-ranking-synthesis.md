# Ranking synthesis from transition counterexamples (#1784)

## Proof

The previous candidate grid combined at most two header phis. A weighted
candidate depended on a multiplication in an exit comparison. A change to
the guard could therefore hide a valid rank. The new search consumes pairs
of observations of the encoded transition. No source expression determines
the coefficients or limits the number of terms.

For each observation, take both signed and unsigned interpretations. Let
d be the vector of their mathematical pre-state minus post-state values
on one continuing execution. Find w with w.d > 0 on at least one
sample and w.d >= 0 on the others. A single feasible column gives
a sparse solution. Otherwise solve the stronger system
w.d >= 1 on every sample, splitting each unrestricted coefficient into
positive and negative parts. This loses no lexicographic solution. On a
finite sample, earlier components can always be scaled to outweigh later
ones. The exact dual simplex dictionary uses arbitrary-precision integers
with a common denominator per row and Bland's rule for degenerate pivots.

Check for an increase on the real transition with the original bit-vector
updates. The exact mathematical difference of two b-bit values fits
in b+1 signed bits. Its high bit is the comparison and its low bits are
the modular subtraction. Extend this difference before multiplying,
allowing for the full product and the sum of all products. A refuting
model cuts off that LP solution. UNSAT establishes nonincrease and
restricts the next component to transitions where the current one ties.
The witness it removes lies outside the remaining span. Hence
the dimension drops. There are finitely many possible difference vectors
within each component. An unavailable model or solver failure gives no
proof. Only UNSAT of the residual relation establishes termination.

Every component has a finite range and a positive integer gap on strict
descent. Neither the search nor the check assumes that signed overflow
is impossible. The existing sign dataflow provides supporting invariants
for every entry. It does not propose coefficients.

## Cost of a certificate

Forcing descent on the first model made a carry chain need coefficients
as wide as the full lower digits. On 4BitCounterPointer this lost a fast
answer at the 120 s limit. Allowing any strict witness finds the most
significant changing digit, then restricts the search to ties. The unit
with two 64-bit words lets the second reset to an arbitrary value when
the first decreases. It requires two nonincrease proofs and an empty
residual. Flattening into one weighted sum would fail this test.

A single coordinate needs just a comparison. For a sum, permute post
values with identical widths, weights and interpretations to cancel
common terms before multiplying. This preserves the exact sum and
lets the solver see simple updates even when registers exchange roles.
A satisfiable simultaneous stutter rules out all strict ranks before
a weighted query. All these tests use the same transition.

Large coefficients can make even a rejected query expensive. Divide
the LP solution by powers of two and round to the nearest integer,
starting with the coarsest scale. Retain a rounding only if it keeps
all sample margins nonnegative and at least one positive. Before
building products, seek a counterexample that increases one active
term while decreasing none. UNSAT of this comparison-only query is
insufficient for acceptance. The full exact check still follows.

On Thun-2, the original static probe took 0.63 s and 73 MiB. Coefficient
reduction alone took 0.69 s and 66 MiB. The comparison query alone
took 0.63 s and 70 MiB. Together they took 0.17 s and 43 MiB. All four
probes rejected a one-step proof. Relaxing the fallback LP to require
only one strict witness throughout simplex search lost Copenhagen to
the 120 s limit. Keeping all sampled LP inequalities strict before
rounding recovered that proof.

## State and control flow

A prefix-free transition starts with fresh enclosing values and arbitrary
bytes, including those of initialized globals. A helper uses its own frame
bindings on every call. The walker records fixed integer read addresses,
then reads those same cells in the pre-memory and merged post-memory.
Reads forwarded from a header phi need no extra coordinate. A store
through an alias, including a store in a loop-free callee, thus
contributes to the checked relation. A changing address cannot stand for
a fixed cell. Unsupported operations or roots decline the proof.

For one pointer argument, the only other accessible objects may
be fresh static allocas in this activation. A pointer from an earlier
call or dynamic allocation may alias anything. Accept that case only
if all accesses derive from that one root. Require a stable SSA value,
fresh binding and unobservable identity. Decline helper calls, globals,
pointer comparisons and integer conversions.

An interior pointer may start at any offset. Translate the arbitrary
initial bytes so that the root is at zero. This is a permutation of
the full pointer-width index space. GEP deltas and each individual
byte in a load or store add modulo that width, so equal addresses and
partial overlaps stay equal, even across zero. No alignment, null or
bounds check restricts the proof. Whole-object havoc replaces the
entire array. A simultaneous stutter can expose an alias that resets
progress. Check it before searching over opaque memory coordinates.

An invariant expression such as a[i] may use an external i. Evaluate
its address before the walk, outside branch facts. A path may temporarily
equate i to a changing phi without making it a repeatable coordinate.

A pointer coordinate measures object size minus offset with a sign bit.
Pointer comparisons require one fixed underlying allocation. For a phi
anchored at object starts on every outside edge, check inductively that
its offset stays within the object or one past, using the actual modular
update. Only a successful check constrains the header. No dereference
is taken as evidence of a valid address.

For a nested loop use the induction walker's arbitrary final iteration,
including all exits after havoc of possible writes. A parent rank bounds
the number of completed iterations. Each child must independently
terminate, including on later outer entries. The recurrent-state engine
is unchanged.

## Controls

The eight families stride, inclusive, wrap, lex, nested, alias, stack and
global each have terminating and repeating variants at unsigned widths
8, 16, 32 and 64. Three more pairs exercise a coupled three-coordinate
update, pointer distance and a carry chain. Each data model runs 35
pairs. Clang with AddressSanitizer and UndefinedBehaviorSanitizer
completed all 70 positive native runs. All 70 negative runs reached
the 250 ms observation limit without sanitizer diagnostics. The
coupled cycle uses the repeating choices 1, 0, 1, 0, 0. Other native
controls use a nonzero choice. Separately, an odd target and even
step encounter a null store. Both native data models diagnose that
store. A second negative control attempts a write to a const global.
AddressSanitizer diagnoses the write on both data models. Neither
failure can discard a backedge in a termination proof.

Two additional pairs use an interior pointer argument with aliasing
indices and with a branch that can equate an index to a changing phi.
The four further negative controls exercise a null argument, a reset
through a global or through an integer, and an odd count that wraps.
The same native check completed four positive runs and observed twelve
bounded repeats without a diagnostic.

Three more pairs cover a re-entered outer guard, matching inner and
outer bounds, and a heap array with two derived addresses. The latch
in the first pair changes the upper bound to UINT_MAX. The entry test
rules that out for the initial value only. In the heap case i is a
symbolic bit. A second write at 1 - i preserves progress, but at i
it resets the counter. Both data models completed all three positive
runs and reached the observation limit for all three negative runs.

A final pair addresses a four-byte counter at offsets -2 through 1.
A write to offset 2 preserves progress. A write to offset 0 restores
the third byte as the low word wraps. Two more negative controls use
two pointer arguments or two calls that return the same address.
Both native data models completed the disjoint case and reached the
observation limit on the other three.

The pointer-distance positive uses an actual array of 104 integers.
Its sole header phi advances one or two elements while the pointer
is below element 101. The inductive range covers both updates.
Allowing a zero step instead leaves an infinite path. A further
negative test advances a pointer using a byte index in a 256-element
array. The index wraps before the pointer reaches one past. Both data
models retained the pointer comparison and both phis, reported UNKNOWN
on main and here, and repeated without diagnostics in the native test.

In all, 41 pairs across two data models plus the extra controls yield
182 verifier runs with --max-k-step 3. Compared with main, 56 unknowns
became termination proofs. The other 26 proofs, 30 nontermination
reports and 70 unknowns were unchanged.

## How much the old proof routes cover

A separate instrumented driver counted the earlier static prover's
successes on a clone. On the original module it ran synthesis on each
reachable loop, bypassing the inclusive-bound rewrite, object-walk
checks, cell promotions and recursion transformation. A raw proof
requires the call audit and a rank on every reachable loop. The
combined column also accepts ordinary SCEV trip bounds. Neither column
uses the recurrent-state prover or bounded unwinding. The 120 s cap
applies to the entire diagnostic, including the clone.

| Termination set | Tasks | Expected true | Earlier | Raw | Combined |
| --- | ---: | ---: | ---: | ---: | ---: |
| crafted | 65 | 50 | 13 | 17 | 18 |
| crafted-lit | 66 | 61 | 32 | 33 | 34 |
| memory-alloca | 103 | 101 | 62 | 46 | 57 |
| memory-linkedlists | 18 | 10 | 0 | 0 | 0 |
| memory-state | 8 | 8 | 7 | 8 | 8 |
| nla | 33 | 26 | 5 | 0 | 5 |
| numeric | 15 | 15 | 6 | 4 | 4 |
| restricted-15 | 103 | 69 | 54 | 64 | 66 |
| Total | 411 | 340 | 179 | 172 | 192 |

No static proof disagreed with an expected false label. Before the
coefficient changes the raw driver hit the limit on cohencu5-both-t,
knuth-nosqrt-both-t and lcm1-both-t. All three final probes completed
without a proof. The combined column includes 48 tasks the earlier
static pass missed, but misses 35 that it proved. These are
diagnostic differences. Production still has additional proof routes.

Each row below counts earlier proofs where the named rule fired, and
how many of those same tasks the raw and combined modes proved. Rows
overlap. A fired rule need not have been the decisive one.

| Earlier route | Proved | Raw | Combined |
| --- | ---: | ---: | ---: |
| boundInclusive | 15 | 13 | 13 |
| walksObject | 27 | 0 | 0 |
| walksNarrowObject | 0 | 0 | 0 |
| promoteProofCells | 26 | 22 | 22 |
| promoteLoopCells | 9 | 9 | 9 |
| removeDescendingRecursion | 3 | 0 | 0 |
| single coordinate | 26 | 25 | 25 |
| pair | 13 | 13 | 13 |
| exit-derived weights | 0 | 0 | 0 |
| entry sign refinement | 1 | 0 | 0 |

The new LP subsumes the old single, pair and exit-derived candidate
families, which were removed. For c.08-alloca the earlier single rank
also benefited from promotion. Disabling promotion in the raw run
leaves its second loop unproved. The weighted unit also tests a
hidden coefficient. A three-input regression needs a rank over
more than two coordinates.

All 27 object walks are sentinel scans, six in crafted-lit and 21
in memory-alloca. Seven use one string (four lengths, including one
tail recursion, two character searches and one replacement). Twenty
use two strings (three comparisons, nine nested span or set searches,
one subsequence scan and seven copies or concatenations). A moving
pointer phi from a formal is outside the single-root model. Multiple
formals additionally require an alias proof. Even with those restrictions
lifted, arbitrary initial bytes could be nonzero throughout, so the
offset could wrap and distance would cease to decrease.

The existing object walker instead relies on a compulsory progressing
access eventually leaving a valid object. Keep that separate premise.
Pruning invalid accesses from the whole ranking relation could erase
unrelated repeating states. Narrow indices can also wrap inside a valid
object. A proof without that premise needs an invariant from the actual
arguments, such as a zero byte ahead of the cursor, and preservation of
that byte across stores and calls (#1715). Recursion still requires
a call-depth proof. Disabling entry signs lost all eight positive sign
controls that the raw checker proved.

The local controls independently exercise the earlier proof routes.
They covered five inclusive bounds, three object walks and one narrow
object walk, six private-cell promotions, eight loop-cell promotions,
27 recursion proofs, ten single ranks, two pair ranks and six weighted
ranks. Raw synthesis recovered all these cases except the four object
walks, two private cells and the recursion proofs.

### Coverage by earlier proof route

These lists identify every earlier proof involving the six helpers.
A covered task has a raw synthesis proof of the entire program.
Adding ordinary SCEV counts changes none of these classifications.
A task can appear under multiple routes. To measure the effect of
removing one route, we also ran the separate trials below.

Corpus names omit the `termination-` directory prefix and `.yml` suffix.
Local test names omit `termination_` and `.c`.

#### `boundInclusive`

Covered (13)

- **crafted**  `Arrays01-EquivalentConstantIndices-1`,
  `SyntaxSupportPointer01-1`, `SyntaxSupportPointer01-2`
- **crafted-lit**  `AliasDarteFeautrierGonnord-SAS2010-speedpldi4`,
  `AliasDarteFeautrierGonnord-SAS2010-while2`
- **memory-alloca**  `array01-alloca-1`, `b.14-alloca`, `b.16-alloca`,
  `b.18-alloca`, `count_down-alloca-2`
- **restricted-15**  `PastaB16`, `b.09_assume`, `b.16`

Uncovered (2)

- **crafted-lit**  `BrockschmidtCookFuhs-CAV2013-Fig1`
- **memory-alloca**  `BrockschmidtCookFuhs-2013CAV-Fig1-alloca-2`

Raw synthesis also covers `guard_le_far_true`, `guard_le_true`,
`guard_le_unsigned_true` and both runs of `loop_cell_array_safe`.

#### `walksObject`

Uncovered (27)

- **crafted-lit**  `cstrcmp`, `cstrcspn`, `cstrlen`, `cstrpbrk`, `cstrspn`,
  `strchr-2`
- **memory-alloca**  `cstrcat-alloca-1`, `cstrchr-alloca-1`,
  `cstrcmp-alloca-1`, `cstrcpy-alloca-2`, `cstrcspn-alloca-2`,
  `cstrlen-alloca-1`, `cstrpbrk-alloca-1`, `cstrspn-alloca-2`,
  `openbsd_cstpcpy-alloca-2`, `openbsd_cstrcat-alloca-1`,
  `openbsd_cstrcmp-alloca-2`, `openbsd_cstrcpy-alloca-1`,
  `openbsd_cstrcspn-alloca-1`, `openbsd_cstrlcpy-alloca-2`,
  `openbsd_cstrlen-alloca-2`, `openbsd_cstrncat-alloca-1`,
  `openbsd_cstrpbrk-alloca-1`, `openbsd_cstrspn-alloca-1`,
  `rec_strlen-alloca-2`, `strreplace-alloca-1`, `subseq-alloca-1`

Both runs of `object_walk` and the 32-bit run of `unsigned_object_safe`
remain uncovered.

#### `walksNarrowObject`

No corpus proof used this route. The 64-bit run of `unsigned_object_safe`
remains uncovered.

#### `promoteProofCells`

Covered (22)

- **memory-alloca**  `Avery-2006FLOPS-Tabel1_true-alloca`,
  `Urban-2013WST-Fig2-alloca-2`, `a.01-alloca`, `a.04-alloca`, `a.05-alloca`,
  `a.06-alloca`, `a.07-alloca`, `a.08-alloca`, `b.01-alloca`, `b.05-alloca`,
  `b.06-alloca`, `b.07-alloca`, `b.14-alloca`, `b.16-alloca`, `b.18-alloca`,
  `c.02-alloca`, `c.07-alloca`, `easySum-alloca`, `java_Break-alloca`,
  `java_Continue1-alloca`, `java_Nested-alloca`, `java_Sequence-alloca`

Uncovered (4)

- **memory-alloca**  `BrockschmidtCookFuhs-2013CAV-Fig1-alloca-2`,
  `c.01-no-inv-alloca`, `c.08-alloca`, `genady-alloca`

Raw synthesis covers `loop_cell_liveout_safe` and `private_cell_safe` on both
data models. It misses `private_cell_assume_safe` on both.

#### `promoteLoopCells`

Covered (9)

- **crafted**  `Arrays01-EquivalentConstantIndices-1`,
  `SyntaxSupportPointer01-1`, `SyntaxSupportPointer01-2`
- **memory-alloca**  `array01-alloca-1`, `count_down-alloca-2`
- **memory-state**  `memory_harder_array_via_ptr`,
  `memory_harder_global_struct`, `memory_harder_heap_int`,
  `memory_harder_ptr_to_ptr`

Raw synthesis covers `loop_cell_array_safe`, `loop_cell_liveout_safe`,
`loop_cell_packed_safe` and `loop_cell_safe` on both data models.

#### `removeDescendingRecursion`

Uncovered (3)

- **numeric**  `EvenOdd01-2`, `Fibonacci01-2`, `rec_counter1`

All 27 local runs remain uncovered. These are `recursive_ascent_safe` (CASE 0
through 4), `recursive_combined_safe` (FORM 0 through 4) and
`recursive_descent_safe` (FORM 0 through 2) on both data models, plus
`recursive_hidden_loop_safe`.

## Costs of retiring the rewrites

The eight loop-cell controls are four pointer-argument programs on
two data models. Supporting a single formal pointer was enough for
all eight. The corpus instead contains nine earlier proofs with loop
cell promotion. Of those, two fixed memory cases and one constant
index needed no opaque base, and one formal argument worked with
ordinary SCEV. Four cases depended on a pointer from safe_malloc,
including a double pointer simplified in preparation. The last case
used a dynamically sized alloca. A single opaque SSA base covered the
remaining five, and also made the earlier SCEV-assisted case work
without SCEV. Removing promotion retained these 17 proofs, but the
verifier took 0.012-0.018 s and 38-41 MiB instead of 0.008-0.010 s
and 32-35 MiB. Retain promotion as a cheap route to a trip count.

The inclusive rewrite ran on 42 corpus tasks before any walk. With
all other passes enabled, disabling only that rewrite lost two
Brockschmidt-Cook-Fuhs Fig. 1 proofs and recovered PastaB15, PastaB17,
b.15 and b.17. A trial propagating outer dominating guards recovered
the two proofs. It raised memory from 32 to 38-39 MiB and time from
0.008-0.009 s to 0.023-0.029 s on those two cases. Three local guard
tests saw similar costs. Instead, ask SCEV for the original count
before changing the comparison. Keeping a countable inner exit intact
lets the outer proof see its relation to the enclosing guard. Only
invalidate SCEV and rewrite when it cannot count. This preserved all
23 earlier proofs among the 42, gained four, and left 15 unproved.
The two Fig. 1 proofs now took 0.009 s and 31-32 MiB. All five local
inclusive controls still proved. These probes compare static proofs
and exclude any later bounded walk.

## Paired termination results

Compare main at 54ced62c4 with this change on the 411 termination tasks
in sv-benchmarks at eb5dbd4c2. Use each task's data model and property
file with --incremental-bmc --k-induction, 120 s and 8 GiB of address
space. These are end-to-end verdicts, including bounded walks and
nontermination checks.

| Termination set | Main TRUE | New TRUE | Gained | FALSE on both |
| --- | ---: | ---: | ---: | ---: |
| crafted | 18 | 22 | 4 | 6 |
| crafted-lit | 35 | 43 | 8 | 4 |
| memory-alloca | 69 | 87 | 18 | 0 |
| memory-linkedlists | 0 | 0 | 0 | 0 |
| memory-state | 8 | 8 | 0 | 0 |
| nla | 8 | 8 | 0 | 0 |
| numeric | 8 | 9 | 1 | 0 |
| restricted-15 | 59 | 67 | 8 | 26 |
| Total | 205 | 244 | 39 | 36 |

No answer was lost and none contradicted the task label. Of the 39
new proofs, 36 had timed out on main. The other three (b.17-alloca,
PastaB17 and b.17) exhausted memory on main. LeeJonesBen-Amram-POPL2001-Ex4
went from a timeout to memory exhaustion and remains unanswered.

The original runs recorded 161 versus 124 timeouts and eight versus six
memory failures. Both fermat-alloca logs hit the 256 MiB output cap.
Repeating only that pair with a 2 GiB output cap and the same time and
memory limits gave two timeouts, bringing the totals to 162 and 125.

On the 241 tasks both versions answered, total CPU time went from
88.85 to 80.85 s, and summed elapsed time from 95.69 to 86.91 s.
No peak memory increase exceeded ten percent in these pairs.
The host was shared, so these sums are descriptive.

To check four apparent slowdowns, repeat each task in the order new,
main, main, new. CPU times for ps2-both-t and ps4-both-t were 0.13 s
throughout. On Mysore-2 the mean changed from 4.555 to 4.495 s, with
six percent higher mean peak memory. All repeats gave TRUE.

On cohencu7-both-t both versions needed complete unwinding to bound
1003. The CPU increase from 10.57 to 10.96 s in the original pair
persisted. The repeat means were 9.800 and 10.485 s (seven percent),
and mean peak memory rose from 73.9 to 78.1 MiB. For the first new
and main repeats, the reported walk plus solve times differed by
less than 0.02 s. The peak before the first solve rose from 43 to
70 MiB. A separate synthesis trace showed six single-coordinate
refutations followed by two rejected sums with large coefficients.

Dropping products of symbolic operands cut the static probe to
0.075 s but lost the raw proofs of ex3a-alloca, ex3a and ex3b,
where a variable is squared. Replacing only invariant products by
fresh values still took 0.49 s and 72 MiB. Combining conflicting
signed and unsigned coefficients when a value keeps its sign in
the cheap refutation query left both large candidates unchanged.
Keep the original exact search and report this remaining cost.

## Validation costs

The first memory encoding included a symbolic origin and extent.
On an aliased index reset the verifier took 0.049 s and 43 MiB.
Translation and the early stutter query reduced that to 0.015 s
and 39 MiB. Main took 0.012 s and 38 MiB. We checked this and four
other memory flags against main in both orders. All ten comparisons
kept the answer. The largest verifier memory rise was 36 to 39 MiB
(8.3 percent), and the extra verifier time was 1 to 4 ms. Elapsed
time including compilation changed by -1 to +10 ms over baselines
of 157 to 167 ms. No aggregate speedup follows from these short runs.

The affected suite passed 889 configurations, including solver-backed
transition and ranking units. Both pointer wrap configurations then
passed the same regression runner independently.

The full local suite passed 5,756 tests with six existing skips. Of
5,494 tests compared directly with main, only the two data models of
ranking_loops_outer_safe changed verdict, both UNKNOWN to SUCCESSFUL.

For integration, the measured patch applied without conflicts to
522ab395e, including the newer induction and solver changes. A fresh
build passed 1,800 selected tests with two existing FUTURE skips
(kinduction_heap_iteration_safe and kinduction_heap_list_safe).
The passing tests include all 182 new configurations and 23 solver
tests. The performance comparison above uses the original base.

Follow-up issues: #1714, #1715.
