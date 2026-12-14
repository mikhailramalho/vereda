# Recovering heap pointers without losing address reuse (#1660)

## Why the walk changed

Before #1550, the root and taker maps served two purposes. Allocation
searched them for reusable starts. Integer-to-pointer conversion also used
them to stop when it had proved that an address belonged to an object
whose start was unique. The vacancy summary removed the maps. At
ac4c4d1a5 the decoder continued past **every** heap match in a module
with address comparisons, even before the first free.

That loses an important simplification in the Cir2c container models.
A known in-bounds address becomes a choice among exposed objects. The
decoder constructs range tests, object selectors and selected bases.
Loads and loop exits then depend on these choices. An exit which folded
during the walk can now require an unwinding query. On algorithm31 the
parent finishes at bound 1 with zero checks. The new walk leaves four
and repeatedly asks Bitwuzla about the adjacent-find loop.

## What the summary costs

On LP64 the summary has two arrays indexed by 64-bit symbolic starts.
An allocation reads the 65-bit maximum freed size plus one and the
32-bit live count. A large enough offer and zero count permit reuse.
The layout constraint permits either that choice or an ordered fresh
start, subject to alignment. Allocation binds the layout eagerly,
advances the end only for a fresh existing allocation, and stores the
count increment guarded by existence. The second count read uses the
same array and index. These are constant numbers of term operations
before folding, independent of the number of earlier objects.

For each possible heap target of a free, the object equality guards
both updates. A read of the previous lifetime, existence and selection
guard a decrement of the live count. A second read and store maintain
the maximum capacity, even across a smaller occupant. There is also
one lifetime store for the pointer. Thus a broad pointer choice can
multiply the work of a free. A restart updates only the count and
lifetime. Joins select the arrays with the path guard. None of these
operations needs to scan the old heap at allocation.

## Change and invariant

Keep a bit on the object when a free could have selected it. Set it in
the existing candidate loop after excluding invalid IDs, non-heap
objects and impossible equalities. Never clear it on a restart. A free
on another branch or a rolled-back speculative path can cost a shortcut
but cannot enable one. New objects, including replacements for removed
IDs, start with the bit clear.

Both the direct-base shortcut and the range scan require a proved
existing, in-bounds match. Earlier matches lose to this one, even if it
took their start. Fresh starts are disjoint including the one-past
address. A reused extent fits within the original reservation, and the
live count at its start blocks all later takers until a possible free.
Consequently a match with the bit clear wins. After a possible free the
decoder still resolves overlapping matches in allocation order. Keep
the existing modular range test for heaps in reuse mode. The bit
changes neither allocation constraints nor lifetime state.

## Where the time went

Scratch builds counted entries in the term builder just after walking,
before releasing its tables. These are hash-consed expression nodes,
not the driver's symbol count or solver-internal clauses. Counts are
snapshots per bound. A resumed walk retains earlier work. Heap and free
columns count allocation calls and heap candidates of lifetime ends
in the walk, including candidates before equality folding. Times in this
table are the instrumented driver's walk and solve seconds. A dash in
the solve column means the process was killed during that query at the
60 s overall limit.

| Task | Revision | k | Terms | Heap | Free candidates | Walk | Solve |
|---|---|---:|---:|---:|---:|---:|---:|
| algorithm31 | parent | 1 | 98,282 | 1 | 1 | 0.219 | 0.000 |
| algorithm31 | ac4c4d1a5 | 1 | 98,626 | 1 | 1 | 0.319 | 0.717 |
| algorithm31 | ac4c4d1a5 | 3 | 118,710 | 1 | 1 | 0.545 | 30.005 |
| algorithm31 | ac4c4d1a5 | 5 | 140,134 | 1 | 1 | 0.848 | — |
| empty | parent | 1 | 577,816 | 5 | 5 | 1.248 | 0.000 |
| empty_bug | parent | 1 | 577,103 | 5 | 4 | 1.278 | 0.046 |
| both empty cases | ac4c4d1a5 | 1 | 135,053 | 3 | 2 | 0.295 / 0.279 | 0.062 / 0.060 |
| both empty cases | ac4c4d1a5 | 3 | 135,448 | 3 | 2 | 0.003 | 0.000 |
| empty | ac4c4d1a5 | 5 | 889,633 | 6 | 15 | 20.756 | — |
| empty_bug | ac4c4d1a5 | 5 | 889,738 | 6 | 15 | 20.551 | — |

The first algorithm31 walk gains only 344 nodes. Its sole allocation
asks for 36 bytes. No subsequent allocation even consults the offer.
The empty cases reach less code at the first bound, then resume.
By bound 5 three single-target lifetime ends are followed by two
with six heap candidates each. The ordinary ac4c4d1a5 binary also
timed out on all three. Its algorithm31 bound 3 solve took 45.812 s,
and the two bound 5 queue walks took 31.016 and 29.485 s before
timing out in the solver. With the shortcut all three finish at bound
1 with solve times 0.000, 0.000 and 0.051 s respectively.

## Cir2c comparison

The parent column is bd20445e, a main build from before ac4c4d1a5. Main is
b16ed2e8b. The change uses the same build configuration. All runs used the
change's front end, Clang 23, incremental BMC and k-induction, two slots,
60 s wall limit per invocation and an 8 GiB address-space cap. These
are local wall seconds including compilation, rounded here. Some runs
overlapped builds. The host and limits differ from BenchExec.

Use LP64 and unreach-call. T means SUCCESSFUL, F means FAILED, TO means
timeout and U means UNKNOWN. The following eight rows give every verdict
change. The two empty cases timed out locally instead of reproducing the
reported out-of-memory termination.

| Cir2c suffix | Parent | Main | Change |
|---|---:|---:|---:|
| algorithm_algorithm31 | T 1.19 | TO 60.06 | T 0.56 |
| priority_queue_priority_queue_empty | T 2.41 | TO 60.33 | T 1.56 |
| priority_queue_priority_queue_empty_bug | F 2.82 | TO 60.28 | F 1.64 |
| algorithm_algorithm100 | F 1.14 | TO 60.06 | F 0.77 |
| algorithm_algorithm41_stable_sort1 | T 0.74 | TO 60.05 | T 0.72 |
| priority_queue_priority_queue_pop | T 0.92 | TO 60.05 | T 0.77 |
| priority_queue_priority_queue_push | T 0.90 | TO 60.06 | T 0.84 |
| vector_vector55_insert | TO 60.11 | TO 60.11 | F 2.19 |

For the extra sample, sort the 574 Cir2c YAML names, exclude algorithm31
and the two priority_queue_empty variants, and take
`random.Random(1660).sample(names, 60)`. None of the other five issue
tasks was drawn. All three builds give the same 35 T, 24 F and one TO
(algorithm_algorithm39, solving bound 3). Every definite answer in
both sets agrees with its YAML.

| All 68 | T | F | TO | Seconds on the 59 answered by all |
|---|---:|---:|---:|---:|
| Parent | 40 | 26 | 2 | 24.091 |
| Main | 35 | 24 | 9 | 22.779 |
| Change | 40 | 27 | 1 | 22.342 |

The two comparisons with main also have exactly those 59 common
answers. Parent and change share 66 answers, 34.211 vs 29.206 s,
including seven issue tasks at 10.120 vs 6.864 s. The parent itself
times out solving bound 3 on vector55_insert. The new shortcut can
also recognize the latest allocation when it took an earlier start.

## Other issue tasks

Use the same limits and strategy, ILP32 except LP64 for who-1.
Check no-overflow on who-1, benchmark08 and recursified_geo3-ll2,
valid-memsafety on both CVE tasks and unreach-call elsewhere.
Run the parent for each timeout, then a build of ac4c4d1a5
when the parent answered. A dash means no run.

| Task | Parent | ac4c4d1a5 | Main | Change |
|---|---:|---:|---:|---:|
| batchnorm_2_safe | T 4.55 | T 5.33 | TO 60.03 | TO 60.03 |
| batchnorm_3_unsafe | F 3.81 | F 4.60 | TO 60.02 | TO 60.02 |
| batchnorm_4_safe | T 4.38 | T 4.35 | TO 60.02 | TO 60.02 |
| batchnorm_5_unsafe | F 11.66 | F 11.70 | TO 60.02 | TO 60.02 |
| batchnorm_6_safe | T 22.54 | T 23.37 | TO 60.02 | TO 60.02 |
| batchnorm_7_unsafe | F 25.46 | F 26.03 | TO 60.02 | TO 60.02 |
| batchnorm_10_safe | TO 60.03 | - | TO 60.02 | TO 60.02 |
| batchnorm_11_unsafe | F 27.10 | F 27.06 | TO 60.02 | TO 60.02 |
| who-1.i | TO 60.06 | - | TO 60.03 | TO 60.03 |
| benchmark08_conjunctive.i | - | - | F 0.18 | F 0.20 |
| recursified_geo3-ll2.c | F 11.43 | F 11.46 | TO 60.02 | TO 60.02 |
| stb_1_memtrack.i | TO 60.04 | - | TO 60.05 | TO 60.06 |
| radare2Fixed.i | - | - | U 25.30 | U 24.92 |
| standard_strcmp_ground.i | TO 60.04 | - | TO 60.44 | TO 60.41 |

All 12 timeouts persist with this change. Seven batchnorm answers
and the overflow in recursified_geo3-ll2 survive ac4c4d1a5. Main
stalls in the first induction step on the batchnorm tasks and in the
bound 3 solve on recursified_geo3-ll2. Neither group needs heap reuse.
Batchnorm 10, who-1, stb_1_memtrack and standard_strcmp_ground
already time out on the parent, so this comparison cannot attribute
those losses to #1550. Batchnorm 10 runs out of time in the parent's
first base solve. Both who-1 and stb stop in the bound 3 solve.
The strcmp loop keeps unwinding. Both current builds find the
expected overflow on benchmark08. Both report incomplete handling
of a string read through a pointer into many objects at line 637 of
radare2Fixed.

## Reuse and regression checks

The #1550 400-round LP64 probe with unwind 100000 and unwinding
assertions disabled is SUCCESSFUL. Walk / solve seconds are 1.212 /
0.811 on main and 1.232 / 0.784 here. On both builds the existing
mem_reuse_candidate_false test finds the counterexample at both
widths, and memory_reuse_candidates passes. An additional
check of the guarded join verifies that decoding a reused address
selects the later object at offsets 0, 3 and 8 (one past) at both
widths. No change in verification semantics calls for a new test.

The two vereda CTest halves each report zero failures out of 2,608
with five skips, in 159.70 and 157.29 s.

Follow-up issues: #1660 (isolate the later batchnorm and recursified overflow regressions, investigate the older who-1, stb and strcmp timeouts and the algorithm39 solver query, and handle the unresolved radare2Fixed string read), #1667.
