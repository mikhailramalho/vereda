# Hardware induction from an unreachable register combination

On the 30 expected-TRUE tasks, main proved six at the first bound. Twenty-two timed out after an explicitly inconclusive inductive step. The linked-list FIFO reported that induction was unavailable at `llvm.lifetime.start.p0`. The ridecore array last reported loading the bitcode and produced no step result. Seven tasks expose a common limit of the checked candidate language at k=1. A bad starting state can contain a reachable vector of *all* the 8-bit registers and a reachable vector of *all* the wider registers, taken from different executions. The proof needs a relation between the vectors. A range on a single register, an equality between two registers of the same width, or even an arbitrary predicate on all registers of one width accepts the combined state.

## Draw and runs

The sampling frame was the sorted list of `btor2c-*.yml` files in each suite whose `unreach-call.prp` entry has `expected_verdict: true`. There were 3 eligible array tasks and 724 eligible BV tasks. With one Python `random.Random(20261212)` instance, I used `sample(array, 2)` followed by `sample(bv, 28)`, without replacement. Both suites are represented by construction. The result is a stratified sample and the counts below describe this draw.

Each run used the YAML input and property, Clang 23, `--incremental-bmc --k-induction`, and the YAML data model (LP64 in all 30 cases). The 60-second wall limit included compilation and IR preparation. At most two Vereda runs occupied the benchmark slots. The before column is main at `bd20445e`, the comparison main at `d8f9f4bb1`.

## Reading the step counterexamples

I bounded diagnostic reruns at k=1 and used `--dump-ir-too --dump-smt-too --dump-dir`. The ordinary run still solved the step. The base unwinding query and the failing step query have different meanings. The latter starts at the `pre.*` header symbols, assumes a safe first iteration, then checks the next iteration. For the detailed cases I also isolated the `reach_error` obligation from candidate checks in a scratch build of the supplied revision.

I recorded the concrete entry PHIs and, for one safe iteration, the input and back-edge PHIs using fresh SMT names equated to the walker's actual terms. Each arrival kept its own guard. For a state vector `s`, the diagnostic query required the step to fail from `s`. For **each width** it also required an independent execution of zero, one or two transitions from reset ending with *that entire width's projection* of `s`. In symbols, for each width `w`, there must be a reachable `r_w` with `r_w[w] = s[w]`. The free inputs in the prefix executions and the failing step were independent.

I checked the resulting models by compiling the dumped IR, supplying the model's nondeterministic inputs at their original call sites, and comparing every PHI in each projected group at the claimed clock. A separate replay replaced the reset PHIs with the **whole combined vector** and kept the original loop body. It reached the program's error function at clock 1 in every row below. Clock 0 is the first header visit. These are native executions of the normalized IR. Reachability of each projection and failure of the combined state are directly reproducible. Unreachability of the combined state in the original machine follows from this failure and the benchmark's expected-TRUE property.

| Task | Register groups matched from reset (width × count, clock) | Next-clock property failure |
| --- | --- | --- |
| cal122 | 32 × 11 at 1, 8 × 60 at 2 | `var_279` and `var_327` disagree on signed greater-than, `bad_334` |
| cal136 | 32 × 11 at 1, 8 × 60 at 2 | The two predicates testing for an all-ones value disagree, `bad_373` |
| cal137 | 32 × 11 at 1, 8 × 60 at 2 | `var_263` and `var_296` disagree on signed greater-than, `bad_304` |
| cal80 | 32 × 13 and 16 × 6 at 1, 8 × 69 at 2 | The zero/nonzero tests `var_265` and `var_287` disagree, `bad_294` |
| cambridge.3.prop1-func-interl | 16 × 4 and 8 × 34 at 2, on different executions | The low bit of `state_62` becomes 1 while the low bit of `state_92` stays 0, `bad_95` |
| needham.2.prop3-back-serstep | 16 × 11 and 1 × 1 at 1, 8 × 40 at 2 | The validity bit `state_111` admits the data pattern matched by `bad_181` |

A seventh task, `cal97`, also admitted a mixed-width counterexample. Native reset prefixes matched all 11 of its 32-bit PHIs at clock 1 and all 64 of its 8-bit PHIs at clock 2.

### Which starting values must be excluded?

The following are sufficient patterns in those SAT models. They use the prepared IR names because LLVM can change the representation of a source latch. For example, the `cal137` PHI `state_212.0` takes 255 at reset and 254 on the back edge. Treating its raw byte as a C Boolean would reverse the interpretation. Below, `N/m=v` means `(state_N.0 & m) == v`, with hexadecimal masks and values. The required relation excludes the **conjunction** in the row. The individual equalities are compatible with reachable executions.

| Task | Simultaneous values at the arbitrary header |
| --- | --- |
| cal122 | `212/1=0  221/1000000=0  223/1=1  281/180=180  3453/1=1  3456/ffffff=fa005d  3477/1=0  4948/400000=0` |
| cal136 | `212/1=0  220/418000=418000  222/1=1  303/814000=814000  3490/1=1  3493/b7afff=23ae69  3514/1=0  4986/e3af00=400000` |
| cal137 | `212/1=0  217/1000000=0  219/1=1  264/1000000=0  3422/1=1  3425/b5a000=0  3446/1=0  4917/3c8000=3c8000` |
| cal80 | `230/1=0  234/1=1  236/1=1  242/fff=323  266/20=0  3828/1=1  3839/1=0  3846/2=0  3858/3=2  5547/fff=324  7994/30=30` |
| cambridge.3.prop1-func-interl | `10/2=0`, `92/1=0`, `(%xor & 3)=1`. Among the even-numbered flags 42 through 86, the low bit is set only in 42, 60, 64 and 74. |
| needham.2.prop3-back-serstep | `state_21=0x934`, `state_38=0xa25`. Fields 7, 9, 11, 13, 15, 17, 19, 23, 25, 28, 30, 32, 34 and 36 are zero. Among the odd-numbered flags 41 through 107, only 43, 55, 65, 81 and 95 have their low bit set. The low bit of 111 is set and `%tobool8195.not` is false. |

For each row I fixed the model inputs, retained the exact operation equations and applicable baseline range hypotheses, and asked whether the listed starting bits could avoid the failing step obligation. All six queries were UNSAT. This gives a concrete necessary exclusion for safety. Inductiveness and sufficiency of an individual exclusion are separate proof obligations.

### What the checker can express

A [Candidate](../../src/analysis/candidates.h) tests a modular linear sum against one or more ranges. The [walker](../../src/walker/walker.cpp) requires every operand to have the range's bit width. Its optional signed-comparison guard uses loop-invariant operands of that same width. A generator in [recurrences.cpp](../../src/analysis/recurrences.cpp) cannot request a slice of a wider loop PHI or a guard on a changing control PHI.

Suppose a proposed one-step strengthening is a conjunction of valid single-width facts on these registers. Every fact must hold on the corresponding native reset execution, so it holds on the combined header. If the conjunction passes preservation, it also holds after the safe transition from that header. The native continuation still reaches the error. This rules out that family for this k=1 proof even if the producer proposes all such facts. The argument concerns state PHIs in the prepared loop. A different IR representation, added history, or a proof at another k has different hypotheses.

In `train-gate.2.prop1-func-interl`, one model has the low bits of `state_57` and `state_61` both set while the invalid-transition bit `state_105` is clear. The flags must be mutually exclusive when the monitor is clear. I proposed all forbidden single- and two-flag assignments over the 32 one-bit source flags under that guard. Iteratively dropping model-refuted proposals left 159 clauses whose conjunction passed initiation and preservation. The failing model violates the clause for 57 and 61. The k=1 property query remained SAT under the entire conjunction. This is a checked example of a missing fact that excludes one counterexample and leaves a second one.

## Other relation checks

I partitioned register PHIs by width and initial value, proposed same-width word equalities and equalities to the observed constants, and repeatedly split each class on a countermodel to initiation or preservation. On 17 inconclusive tasks the fixed point left a satisfiable k=1 step. On 7 protocol tasks I also tested the conjunction of all surviving guarded pairwise flag exclusions. All 7 still had a satisfiable step. All 22 sets of original range hypotheses passed separate initiation and preservation queries.

The backward `serstep` encodings load all but two state registers directly from distinct inputs. One of the other registers marks the first clock and the last carries transition validity. For 5 tasks I found a counterexample for which three overlapping projections each matched a short execution from reset. The first projection omitted validity, the second omitted the registers supplying the initial goal test, and the third contained validity and those goal registers. Every register pair is present together in one projection. A predicate that excludes the counterexample has to relate validity, goal and other state. Any conjunction of unary ranges, pairwise mutexes or pairwise equalities accepts it. The tasks were `synapse.3.prop1-back-serstep`, `at.4.prop1-back-serstep`, `needham.2.prop3-back-serstep`, `peterson.7.prop1-back-serstep`, `leader_election.2.prop1-back-serstep`.

For both `lup.3.prop1-back-serstep` and `elevator.5.prop1-back-serstep`, all registers except the monitor matched a header at clock 1. The monitor matched a different clock-1 execution. This demonstrates that a relation involving the monitor and data is needed to exclude the reported starting state.

For `msmie.4.prop1-func-interl`, `pgm_protocol.5.prop2-func-interl`, `cal166`, `lup.3.prop1-back-serstep`, `pgm_protocol.6.prop6-func-interl`, `needham.2.prop2-func-interl`, `elevator.5.prop1-back-serstep`, partitioning the ordered header PHIs into three or four groups and matching each group on a separate reachable prefix still permitted a failing step. This rules out unary register facts as a complete k=1 strengthening for those witnesses. It leaves the precise relation between the groups open.

In `cal191` a separate native test collected 192 actual headers from reset and then selected the register values in four groups from those headers. The mixed header passed the first check and reached `reach_error` at the next clock. Repeating the same inputs reproduced the failure. This establishes a cross-register requirement there without relying on an inconclusive solver query.

Both FireWire trees admit a failing step with the entire property projection at its reset value. For three nodes the prepared PHIs `(state_80.0, state_625.0)` start at `(6, 0)` in both the reset and step queries. For five nodes `(state_208.0, state_1433.0)` start at `(10, 0)`. From each such starting pair the step can reach prepared mode 1 with the monitor clear. LLVM carries the XOR-decoded mode at the header. In the C source the two mode registers start at zero and the bad mode values are 7 and 11 respectively. Neither a range on the mode nor any predicate on the mode and monitor together can rule out these starting states. The supporting fact about another protocol register remains undetermined for these two tasks.

For `cal97`, `cal137`, `synapse.3.prop1-back-serstep`, `at.4.prop1-back-serstep`, `cal122`, `cal166`, `cal136`, `cal80`, a separate query found a failing start with a safe transition back to exactly the same complete register vector. For all eight, a native replay checked every PHI after this extra clock and reached the original error function at clock 2. Repeating the self-loop inputs gives arbitrary safe prefixes of the failing continuation. Increasing k alone cannot eliminate these witnesses. On the five CAL tasks with both a self-loop and reachable projections at each width, any conjunction of inductive same-width PHI facts still admits such a start at every k.

A checked producer is justified when its accepted candidates discharge the property. None of the tested families closed multiple failing tasks. The native mixed-width counterexamples specifically require a change to the checked operand or predicate representation for a k=1 proof over the present state PHIs. I left the verifier unchanged.

## Fixed sample

All task names below have the prefix `btor2c-lazyMod.`. The two array tasks appear first. For a timeout, k is the last **completed inconclusive** step reported in 60 seconds. The machine was loaded during parts of the measurement, so individual times and attained bounds are guides only.

| Task | Supplied main | Worktree | Relation or outcome |
| --- | --- | --- | --- |
| safe_linked_list_fifo_n2d4 | timeout, step unavailable | timeout, step unavailable | Lifetime intrinsic |
| unknown_ridecore_array | timeout, no step result | timeout, no step result | No step result |
| cal97 | timeout, k=3 | timeout, k=3 | Mixed widths |
| cal137 | timeout, k=7 | timeout, k=7 | Mixed widths |
| cal191 | timeout, k=3 | timeout, k=3 | Cross-register relation, native replay |
| vis_arrays_vsa16a_p3 | TRUE, k=1, 0.2 s | TRUE, k=1, 0.1 s | Proved at k=1 |
| vcegar_QF_BV_itc99_b13_p03 | TRUE, k=1, 0.2 s | TRUE, k=1, 0.2 s | Proved at k=1 |
| msmie.4.prop1-func-interl | timeout, k=17 | timeout, k=17 | Cross-register relation |
| train-gate.2.prop1-func-interl | timeout, k=83 | timeout, k=95 | Guarded mutual exclusion insufficient |
| pgm_protocol.5.prop2-func-interl | timeout, k=27 | timeout, k=31 | Cross-register relation |
| synapse.3.prop1-back-serstep | timeout, k=9 | timeout, k=13 | Validity, goal and other data |
| vcegar_QF_BV_itc99_b13_p04 | TRUE, k=1, 0.2 s | TRUE, k=1, 0.1 s | Proved at k=1 |
| at.4.prop1-back-serstep | timeout, k=7 | timeout, k=9 | Validity, goal and other data |
| cal122 | timeout, k=7 | timeout, k=7 | Mixed widths |
| cal166 | timeout, k=53 | timeout, k=101 | Cross-register relation |
| firewire_tree.3.prop3-func-interl | timeout, k=11 | timeout, k=13 | Protocol state beyond mode and monitor |
| lup.3.prop1-back-serstep | timeout, k=39 | timeout, k=47 | Monitor and data. Cross-register relation |
| cal48 | TRUE, k=1, 2.1 s | TRUE, k=1, 1.7 s | Proved at k=1 |
| needham.2.prop3-back-serstep | timeout, k=9 | timeout, k=9 | Mixed widths. Validity, goal and other data |
| firewire_tree.5.prop3-func-interl | timeout, k=5 | timeout, k=7 | Protocol state beyond mode and monitor |
| cambridge.3.prop1-func-interl | timeout, k=19 | timeout, k=21 | Mixed widths |
| resistance.2.prop2-func-interl | TRUE, k=1, 0.4 s | TRUE, k=1, 0.2 s | Proved at k=1 |
| cal136 | timeout, k=7 | timeout, k=7 | Mixed widths |
| peterson.7.prop1-back-serstep | timeout, k=15 | timeout, k=15 | Validity, goal and other data |
| leader_election.2.prop1-back-serstep | timeout, k=11 | timeout, k=11 | Validity, goal and other data |
| pgm_protocol.6.prop6-func-interl | timeout, k=25 | timeout, k=25 | Cross-register relation |
| needham.2.prop2-func-interl | timeout, k=13 | timeout, k=9 | Cross-register relation |
| vcegar_QF_BV_itc99_b13_p16 | TRUE, k=1, 0.2 s | TRUE, k=1, 0.4 s | Proved at k=1 |
| cal80 | timeout, k=25 | timeout, k=23 | Mixed widths |
| elevator.5.prop1-back-serstep | timeout, k=31 | timeout, k=31 | Monitor and data. Cross-register relation |

Follow-up issues: #1638 (checked relations between sliced or extended registers and changing control bits). The remaining protocol invariants and the array FIFO's lifetime intrinsic are recorded here only.
