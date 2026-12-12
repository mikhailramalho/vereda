# Inductive steps in sequentialized concurrent programs

## Sample and proof phases

At sv-benchmarks 7512b3bc770, 162 YAML tasks in the three directories expect
TRUE for unreach-call. Of these, 63 are in seq-mthreaded, 86 in
seq-mthreaded-reduced, and 13 in seq-pthread. The draw used
`random.Random(1616).sample(sorted(paths), 30)` on their relative YAML paths,
without replacement or stratification. The first column is main at bd20445e. Every run used the YAML input and data model, its
unreach-call property, incremental BMC and k-induction. All 30 draws were ILP32. The 60-second
wall-clock limit includes compilation. Two tasks could run concurrently.
Times are local measurements and include contention from the build or tests.

An inconclusive step here means the verifier completed a step and printed
that result. A timeout solving the first base query and a refusal while
constructing the step provide no counterexample to an induction hypothesis.

| Main cohort | Tasks | Induction proof | Complete base proof | Timeout | FAILED |
| --- | ---: | ---: | ---: | ---: | ---: |
| Ring election (LCR), inconclusive step | 12 | 8 | 4 | 0 | 0 |
| FloodMax election, inconclusive step | 8 | 5 | 2 | 1 | 0 |
| seq-pthread, step construction refused | 3 | 0 | 1 | 2 | 0 |
| Startrek sequentialization, base case only | 7 | 0 | 2 | 4 | 1 |

All 20 tasks retained after the step filter are leader elections. Thirteen
eventually proved by induction within the time limit. Of the seven that did
not, six proved by complete unwinding. The remaining one was five-node
bounded optimized FloodMax, whose last unfinished query was the base at k=11.
This grouping uses source families and proof logs for all 30 and concrete
step models for the six cases below. It does not assign a lock or counter
invariant to the ten tasks without a failed step query.

## Five ring-election counterexamples

In LCR a node sends an identifier around a directed ring. An active node
forwards a larger identifier and elects itself upon receiving its own. The
assertion checks the number elected against the receive round. The reducer
can put the loop header between two node dispatches, so the phase bit for
one node can legitimately differ from the others at a header.

For each row, main dumped its prepared IR and k=1 step with
`--dump-ir-too --dump-smt-too --dump-dir` and `--max-k-step 1`. Z3 solved
the dumped step again with additional equalities fixing one counterexample.
The header phis have named `pre.*` symbols. For globals, the constant object
number in a havoc-array byte select identifies the IR global. The equalities
only select a model of the original query. The SAT and UNSAT columns below
refer to the same formula with different data values fixed. For all six pinned
failures, including FloodMax below, the property disjunct alone was SAT and
the candidate-violation disjunct alone was UNSAT.

Choose IDs 1 through N in ring order, all nodes active, no leader yet, and
`r1 = N-1`. For bounded loops set the iteration counter to `2*(N-1)`.
The modeled senders still offer their *own* IDs. At a full-loop header all
nodes are about to send, with empty message buffers. At the split header,
nodes 1 through N-1 have already sent those IDs into their new buffers.
Node N still has to send. The subsequent receive round advances the counter
to N. Each node receives its predecessor’s ID, none receives its own, and
the required single leader is missing.

| Sample row and task | Header in prepared IR | Unreachable state at that header | Stale IDs | Propagated IDs |
| --- | --- | --- | --- | --- |
| 9, bounded LCR-3 CFA | label_1417 | r1=2, send2=2 | SAT | UNSAT |
| 14, unbounded LCR-4 CFA | label_2908 | r1=3, send3=3 | SAT | UNSAT |
| 21, unbounded LCR-3 CFA | label_1400 | r1=2, send2=2 | SAT | UNSAT |
| 3, bounded variable-start LCR-6 NLH | label_185300 | r1=5, p5_new=5 | SAT | UNSAT |
| 6, unbounded LCR-7 NLH | label_28657 | r1=6, p6_new=6 | SAT | UNSAT |

With these IDs, node N always sends N. After the first receive, node 1
forwards N. After the second, node 2 forwards N. Repeating this argument
along the ring, the sender preceding node N must already hold N after N-1
receives. At a split header where that sender has just dispatched, its
outgoing buffer must hold N. All five queries became UNSAT when just the
single byte named in the table changed from N-1 to N, with every other
constraint retained. Synchronizing phase bits, keeping leader flags Boolean,
restricting messages to legal IDs and bounding the round counter all admit
the SAT examples.

## FloodMax counterexample

Row 8, three-node optimized FloodMax with the NLH reducer, has its header at
label_2451, immediately before the branch on the saved check result. Choose a
complete directed graph, IDs (1,2,3) and a true saved result. All three nodes
are in receive mode at round 1, all leader and nonleader flags are zero,
all messages are empty and the local maxima are still (1,2,3). The k=1
step is SAT. On receive, each node advances to round 2, compares its own ID
to its local maximum and declares itself leader. The next assertion sees
three leaders. On this graph the initial send reached every other node, so
after the first receive all maxima must be 3. Fixing only the maxima at
(3,3,3) made the same query UNSAT. In the general graph, progress depends
on how far the largest ID can travel over enabled links by that round.

## Candidate decision

The common missing fact relates the protocol phase to *which ID has
arrived*. For the ring it depends on ID order along the directed path. For
FloodMax it also depends on the enabled links. A greater step depth can
reconstruct enough sends and receives to discharge some of these proofs,
as the induction results in the sample show.

The current candidate checker accepts a range or finite union of ranges on
a same-width wrapping affine expression, optionally reduced modulo a
constant. Its optional signed-comparison guard takes two loop-invariant
operands. The equalities in the five controls depend on both a changing
round and the winner’s identity. Applying them throughout the loop fails
at initialization for the very same IDs. The FloodMax equality additionally
depends on connectivity. The counterexamples already obey sender/receiver
scheduling and the ordinary single-variable bounds. No common sufficient
producer for these cases was identified in the existing language. A proof
would need to describe message propagation by phase and establish the
intermediate hops on entry and across dispatches. The pointwise UNSAT
controls establish neither of those obligations for arbitrary IDs. This is
a diagnosis-only change.

## Other outcomes

The [earlier survey for issue #1616](2026-12-12-callee-loops-several-entries.md)
isolated a pointer-initializer refusal and, after exact expansion,
a separate protocol-state failure on cs_szymanski and three other tasks (#1616).
At bd20445e all three sampled seq-pthread inputs reported
the entered-once loop-shape refusal. cs_sync then proved by complete
unwinding. At d8f9f4bb1, cs_szymanski and cs_queue-1 instead
reached the refusal for writing an object that may hold pointers, while
cs_sync kept the entered-once refusal. None gave a failed step model.

The seven Startrek inputs finished or timed out in the base case at k=1.
One result disagreed with its YAML, and the YAML is wrong. On rekh_aso.2.M4-2,
main at bd20445e reported `reach_error` reachable at bound 1; main at d8f9f4bb1 with
#1630 applied does the same in 37 s once given more than 60 s, and so does ESBMC. Replaying
Vereda's witness natively (all 1,274 nondet values in order, -m32 and -m64,
UBSan with float-cast and float-divide checks) reaches `reach_error` with no
undefined behaviour; rekh_aso.3.M4, also labelled TRUE, replays the same way
with 470 values. Task 3 reads the obstacle flag and writes the forward
command inside `__startrek_get_pi_lock(0)` / `__startrek_release_pi_lock(0)`,
whose priority ceiling should keep task 2 from preempting it. sv-benchmarks
commit 3cd1ab621d8 replaced those locks with empty stubs, so task 2 can set
the obstacle between task 3's read and its writes, and the next hyperperiod's
check fails.

## Same-sample comparison

The second column is main at d8f9f4bb1.
Main at bd20445e gave 13 induction proofs, 9 base proofs, 7 timeouts and 1 FAILED.
Main at d8f9f4bb1 gave 13 induction proofs, 10 base proofs, 7 timeouts and 0 FAILED.
The two revisions already differ. Differences between
the columns cannot be attributed to an invariant added by this investigation.
Timeout bounds identify the last base bound started. A dash means main
never printed an inconclusive step.

| Draw | YAML task | Main outcome | Main s | Main inconclusive k | Checkout outcome | Checkout s |
| ---: | --- | --- | ---: | --- | --- | ---: |
| 1 | seq-mthreaded/rekh_nxt.1.M4-2.yml | timeout k=1 | 60.01 | — | base k=1 | 43.83 |
| 2 | seq-mthreaded/pals_floodmax.4.ufo.UNBOUNDED.pals.yml | induction k=7 | 49.86 | 1, 3, 5 | induction k=7 | 39.70 |
| 3 | seq-mthreaded-reduced/pals_lcr-var-start-time.6.ufo.BOUNDED-12.pals.c.v+nlh-reducer.yml | base k=11 | 7.93 | 1, 3, 5, 7, 9 | base k=11 | 6.25 |
| 4 | seq-mthreaded-reduced/pals_lcr.7.ufo.BOUNDED-14.pals.c.v+lhb-reducer.yml | base k=13 | 8.41 | 1, 3, 5, 7, 9, 11 | base k=13 | 7.12 |
| 5 | seq-mthreaded/rekh_nxt.2.M4-1.yml | base k=1 | 15.99 | — | base k=1 | 17.18 |
| 6 | seq-mthreaded-reduced/pals_lcr.7.ufo.UNBOUNDED.pals.c.v+nlh-reducer.yml | induction k=17 | 23.49 | 1, 3, 5, 7, 9, 11, 13, 15 | induction k=17 | 29.59 |
| 7 | seq-mthreaded-reduced/pals_lcr.3.ufo.UNBOUNDED.pals.c.v+lhb-reducer.yml | induction k=9 | 0.84 | 1, 3, 5, 7 | induction k=9 | 1.11 |
| 8 | seq-mthreaded-reduced/pals_opt-floodmax.3.ufo.UNBOUNDED.pals.c.v+nlh-reducer.yml | induction k=5 | 0.81 | 1, 3 | induction k=5 | 1.17 |
| 9 | seq-mthreaded-reduced/pals_lcr.3.ufo.BOUNDED-6.pals.c.v+cfa-reducer.yml | base k=7 | 0.40 | 1, 3, 5 | base k=7 | 0.80 |
| 10 | seq-mthreaded-reduced/pals_opt-floodmax.4.ufo.BOUNDED-8.pals.c.v+nlh-reducer.yml | base k=3 | 29.50 | 1 | base k=3 | 37.80 |
| 11 | seq-pthread/cs_szymanski.yml | timeout k=13 | 60.01 | — | timeout k=13 | 60.00 |
| 12 | seq-mthreaded/pals_opt-floodmax.3.ufo.BOUNDED-6.pals.yml | base k=7 | 1.17 | 1, 3 | base k=7 | 1.24 |
| 13 | seq-mthreaded/pals_floodmax.3.ufo.UNBOUNDED.pals.yml | induction k=5 | 2.10 | 1, 3 | induction k=5 | 1.04 |
| 14 | seq-mthreaded-reduced/pals_lcr.4.ufo.UNBOUNDED.pals.c.v+cfa-reducer.yml | induction k=11 | 1.93 | 1, 3, 5, 7, 9 | induction k=11 | 1.39 |
| 15 | seq-mthreaded/pals_opt-floodmax.3.ufo.UNBOUNDED.pals.yml | induction k=5 | 1.60 | 1, 3 | induction k=5 | 1.07 |
| 16 | seq-mthreaded/pals_lcr-var-start-time.4.ufo.UNBOUNDED.pals.yml | induction k=11 | 8.19 | 1, 3, 5, 7, 9 | induction k=11 | 6.73 |
| 17 | seq-mthreaded/pals_opt-floodmax.5.ufo.BOUNDED-10.pals.yml | timeout k=11 | 60.01 | 1, 3, 7 | timeout k=11 | 60.01 |
| 18 | seq-pthread/cs_queue-1.yml | timeout k=7 | 60.01 | — | timeout k=7 | 60.01 |
| 19 | seq-mthreaded/rekh_ctm.4.yml | timeout k=1 | 60.01 | — | timeout k=1 | 60.00 |
| 20 | seq-mthreaded/rekh_aso.2.M4-2.yml | FAILED k=1 | 58.09 | — | timeout k=1 | 60.00 |
| 21 | seq-mthreaded-reduced/pals_lcr.3.ufo.UNBOUNDED.pals.c.v+cfa-reducer.yml | induction k=9 | 0.61 | 1, 3, 5, 7 | induction k=9 | 0.77 |
| 22 | seq-mthreaded/rekcba_nxt.2.M4-1.yml | timeout k=1 | 60.00 | — | timeout k=1 | 60.00 |
| 23 | seq-mthreaded/rekh_nxt.1.M1-2.yml | base k=1 | 13.93 | — | base k=1 | 18.69 |
| 24 | seq-mthreaded-reduced/pals_lcr.5.ufo.UNBOUNDED.pals.c.v+lhb-reducer.yml | induction k=13 | 3.36 | 1, 3, 5, 7, 9, 11 | induction k=13 | 4.25 |
| 25 | seq-mthreaded-reduced/pals_lcr-var-start-time.4.ufo.UNBOUNDED.pals.c.v+lhb-reducer.yml | induction k=11 | 6.69 | 1, 3, 5, 7, 9 | induction k=11 | 7.60 |
| 26 | seq-mthreaded-reduced/pals_opt-floodmax.3.ufo.UNBOUNDED.pals.c.v+lhb-reducer.yml | induction k=5 | 1.11 | 1, 3 | induction k=5 | 1.43 |
| 27 | seq-mthreaded-reduced/pals_lcr.4.ufo.UNBOUNDED.pals.c.v+lhb-reducer.yml | induction k=11 | 1.67 | 1, 3, 5, 7, 9 | induction k=11 | 1.70 |
| 28 | seq-mthreaded/pals_lcr.4.ufo.BOUNDED-8.pals.yml | base k=9 | 0.56 | 1, 3, 7 | base k=9 | 0.58 |
| 29 | seq-pthread/cs_sync.yml | base k=5 | 28.10 | — | base k=3 | 13.33 |
| 30 | seq-mthreaded/rekcba_nxt.1.M1-2.yml | timeout k=1 | 60.01 | — | timeout k=1 | 60.00 |

Follow-up issues: #1634 (round-dependent propagation of identifiers in ring and graph elections), #1616 (pointer initialization and scheduler-state consistency in the seq-pthread protocols). The two mislabelled rekh_aso tasks are not reported upstream yet.
