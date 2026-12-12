# Cross-width relations in hardware induction

Every pair of registers in each of the seven failing k=1 headers can occur together in an execution from reset. The executions can differ from pair to pair. This rules out a proof for **any of the seven** using a conjunction of valid two-register predicates on the prepared header PHIs, including arbitrary slices, extensions, comparisons and lookup tables. A proof over these PHIs needs at least one relation involving three or more registers. The experiments establish a lower bound on arity. They do not establish that three registers suffice.

## Register relations at the two clocks

The following predicates name the safety obligation at the failing clock using the original C identifiers. A set flag means that its low bit is one. The next table gives exact necessary exclusions at the *preceding*, individually safe clock, in the prepared IR. Confusing the two clocks would turn a property check into an unjustified header invariant.

| Task | Safety obligation at the failing clock |
| --- | --- |
| cal122 | If `state_212` is set, `var_279 == var_327` (signed greater-than results). |
| cal136 | If `state_212` is set, `var_301 == var_366` (all-ones tests). |
| cal137 | If `state_212` is set, `var_263 == var_296` (signed greater-than results). |
| cal80 | If `state_230` is set, `var_265 == var_287` (zero tests). |
| cal97 | If `state_212` is set, `var_316 == var_395` (all-ones tests). |
| cambridge.3.prop1-func-interl | `(state_62 & 1) == 0 \|\| (state_92 & 1) == 1`. |
| needham.2.prop3-back-serstep | When validity bit 111 is set, the data fields cannot all be zero with exactly flags 41, 53, 65, 79 and 93 set among the odd flags 41 through 107. The data fields are 7, 9, 11, 13, 15, 17, 19, 21, 23, 25, 28, 30, 32, 34, 36 and 38. |

For each row, let `P(s,u)` be its safety predicate on header state `s` and clock input `u`, and let `T(s,u)` be the benchmark’s back-edge assignment. The exact one-step condition on an admitted starting header is that for every safe back edge from `s` and every next input `v`, `P(T(s,u),v)` holds. This condition specifies the required exclusion for every input. An inductive strengthening must also establish its own preservation.

Each row below means **forbid the conjunction of all the listed matches**. A match `r/m=v` abbreviates `(state_r.0 & m) == v`, with hexadecimal masks and values and decimal register numbers. With the baseline ranges and the witness inputs fixed, the conjunction implies a failing continuation. This is a necessary exclusion for a proof, independent of how a prover represents it. Six exclusions come from `2026-12-12-hardware-step-inconclusive.md`. For cal97 I fixed the starting PHIs to the replayed mixed header, solved for the continuation inputs, then reduced the starting bits against the negated failure query. The 46-bit result with 32 fixed inputs also gave UNSAT.

| Task | Simultaneous matches to exclude | Exclusion preserved on its own? |
| --- | --- | --- |
| cal122 | `212/1=0 221/1000000=0 223/1=1 281/180=180 3453/1=1 3456/ffffff=fa005d 3477/1=0 4948/400000=0` | No |
| cal136 | `212/1=0 220/418000=418000 222/1=1 303/814000=814000 3490/1=1 3493/b7afff=23ae69 3514/1=0 4986/e3af00=400000` | No |
| cal137 | `212/1=0 217/1000000=0 219/1=1 264/1000000=0 3422/1=1 3425/b5a000=0 3446/1=0 4917/3c8000=3c8000` | No |
| cal80 | `230/1=0 234/1=1 236/1=1 242/fff=323 266/20=0 3828/1=1 3839/1=0 3846/2=0 3858/3=2 5547/fff=324 7994/30=30` | Yes |
| cal97 | `212/1=0 218/400170=0 220/1=1 317/1000100=0 3520/1=1 3523/ffffff=0 3544/1=0 5016/a0eccc=a0ec4c` | No |
| cambridge.3.prop1-func-interl | `10/2=0 92/1=0`, `(%xor & 3) == 1`, and exactly flags 42, 60, 64 and 74 have the low bit set among even flags 42 through 86. | No |
| needham.2.prop3-back-serstep | Data fields as above, all zero except 21 = 0x934 and 38 = 0xa25. Exactly flags 43, 55, 65, 81 and 95 have the low bit set among odd flags 41 through 107. Bit 111 is set and `%tobool8195.not` is false. | No |

A forbidden combination of masked register values is one clause family that expresses all seven necessary exclusions. All seven exclusions hold at entry. I checked preservation by requiring the exclusion at an arbitrary header and its violation at the next safe back edge. Only cal80 gave UNSAT. The k=1 property query with the exclusion at the starting header remained SAT in every case, including cal80.

The five CAL circuits suggest a smaller conditional formula. When the data selector is set, require equal words on the two arms of the property calculation. The tested (selector, word pairs) were (223, 221=281) for cal122, (222, 220=303) for cal136, (219, 217=264) for cal137, (236, 242=266 and 248=271 and 253=275) for cal80, and (220, 218=317) for cal97. A selector and a pair of words distinguish the recorded cal122, cal136, cal137 and cal80 headers. This gives a three-register template separating four of seven witnesses from every reset prefix through clock 4, with the minimum possible arity for that separation. Cal97 has both selected words equal to zero in its witness. All five formulas passed entry, and no violation was reachable in one through four clocks. All five failed the unbounded one-iteration preservation obligation. Requiring the respective formula at the start still allowed the failing step in all five cases.

Three narrower selector-guarded formulas did pass **both** induction checks and excluded their recorded mixed header. In the following expressions the register numbers denote the prepared PHIs and `bit(g)` is the low bit. Each formula still left a SAT k=1 property query.

| Task | Checked relation |
| --- | --- |
| cal80 | `bit(236) ⇒ ((5547 XOR 7994) & 0x214) == 0` |
| cal136 | `bit(222) ⇒ ((220 XOR 303) & 0x2d) == 0` |
| cal137 | `bit(219) ⇒ ((217 XOR 264) & 1) == 0` |

## Why no binary family covers the cases

Fix the whole mixed header `s` from the hardware step replay. For each cross-width pair `i,j`, solve a reset-prefix query for a clock `t` where **both** `R[t][i] == s[i]` and `R[t][j] == s[j]`. Inputs are shared within a prefix and fresh between clocks. A model covers every pair whose values match at the same clock. Repeat for uncovered pairs. The earlier whole-width reset replays already cover all same-width pairs. The pair totals are sums of the products of the register counts of distinct widths.

| Task | Cross-width pairs matched | Reset clocks sufficient |
| --- | ---: | --- |
| cal122 | 660 / 660 | 0–2 |
| cal136 | 660 / 660 | 0–2 |
| cal137 | 660 / 660 | 0–2 |
| cal80 | 1,389 / 1,389 | 0–2 |
| cal97 | 704 / 704 | 0–2 |
| cambridge.3.prop1-func-interl | 136 / 136 | 0–2 for 135 pairs. The pair `state_92.0 == 0, %xor == 1` first matched at clock 9. |
| needham.2.prop3-back-serstep | 491 / 491 | 0–2 |

I independently replayed the schedules in the compiled reset IR, recording every header value at each clock. I credited a pair only after both recorded values matched at the same clock. Across the seven tasks this covered all 4,700 cross-width pairs, including the clock-9 Cambridge match. The replay used the previous survey’s per-width schedules and 1,036 additional solver-selected schedules. Replaying each whole injected vector with its original continuation reached `reach_error` at clock 1 in all seven cases.

Every valid predicate on a pair holds at its matching reachable header and therefore on the mixed header. The conjunction admits the whole starting state. If inductive, it also admits the state after the safe transition. The replay then reaches the error. This argument also allows arbitrary predicates on each entire width group, since each group has its own matching execution. A different state representation or an auxiliary history register changes the argument.

As a second check I ran 32 reset simulations of 40 header visits per task, with xorshift32 seeds 1 through 32. I grouped individual register bits by identical or complementary histories and required all observed bit equalities, complements and constants on the starting PHIs of the property query. Six queries were SAT even under this overestimate of valid bit equalities. Needham gave UNSAT under the sampled equalities. Sampling can retain false equalities, which is why the reachable-pair check matters there.

I also tested conditional bit equalities, complements and constants jointly under each polarity of selected control bits. I initialized equivalence classes from the native reset traces and split them on countermodels until their conjunction passed entry and preservation. With the low bits of flags 223, 3453 and 3477 as alternative guards, cal122 kept 291 representative equalities. Cal97 kept 283 with guards 220, 3520 and 3544. Cambridge kept 640 with guards 92 and 62. In all three cases the recorded mixed header satisfied the entire checked conjunction and the property step remained SAT.

## Checked proposals

The prepared function bodies in the changed build matched the diagnostic IR for all seven after excluding debug records, debug attachments and blank lines. All seven carry the register state in PHIs and have no mutable LLVM globals.

The producer indexes SSA values on latch inputs to integer header PHIs and values stored directly into integer global cells. It matches a conversion against a register carrying the same source expression. A direct reference to a header PHI or a load of a scalar global also supplies a prospective operand. The walker checks the relationship on the new header even when the update used the preceding value.

The matcher recognizes truncation, signed or zero extension, a contiguous low-bit mask and a constant right shift. An i1 slice can also appear as a test that a single masked bit is set, or as a signed comparison with zero for the sign bit. LLVM can move a truncation across the mask or narrow the word before shifting. Each matched spelling records the original word, low bit, bit count and extension of the resulting slice to the destination width. A slice cannot cross the end of the word. One representative per SSA expression and at most eight lookups per update bound the number of proposals independently of the number of register pairs or possible bit offsets.

The walker reads both operands on the same arrival, converts the selected operand and uses the existing equality, initiation and preservation machinery. For i1 operands it converts the Boolean to a one-bit vector before extraction or extension. Candidate comparison and diagnostic output retain the conversion. The source-invariant exporter skips a projected claim because its C expression printer only handles unmodified operands.

In the safe regression a mismatch detected on one clock is reported on the next. The checks use a middle byte, the low byte, zero- and sign-extended bytes, bit 3 stored in an unsigned byte, and a one-bit Boolean testing bit 5. The changed checker proves safety at k=1 on both data models. In the failing regression the slice update is correct but the reset byte is wrong. The entry obligation prevents this proposal from hiding the reachable error. In a separate IR check using scalar globals, the same bit-3 claim was emitted for both versions. Conditionally overwriting the flag after the paired stores let the checker refute preservation, drop the candidate and report FAILED.

## Measurements

Both runs used Clang 23, the YAML reachability property, LP64, incremental BMC and k-induction, with a 60-second wall limit including compilation. The comparison is main at `bd20445e` against the trial on main at `4ad277e50`, so differences can also include changes between the two revisions; machine load varied.

The sampling frame was the sorted list of `btor2c-*.yml` in the BV suite, partitioned by the expected verdict for `unreach-call.prp`. One Python `random.Random(1638)` instance drew 60 TRUE tasks, then 20 FALSE tasks, without replacement. Cambridge also belongs to the seven, giving 86 distinct tasks per binary in the comparison. TO means the 60-second limit expired. Times are wall seconds rounded to one decimal place.

| Group | N | Before answers | After answers | Both answered | Before time on common answers | After time on common answers |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Seven | 7 | 0 | 0 | 0 | 0.0 s | 0.0 s |
| Sample TRUE | 60 | 12 | 12 | 12 | 30.0 s | 29.6 s |
| Sample FALSE | 20 | 16 | 16 | 16 | 49.6 s | 48.1 s |

All answered verdicts agreed with the YAML expectations. Both binaries answered 28 of the 80 sampled tasks. Those tasks took 79.6 s before and 77.7 s after in total. The producer emitted projected claims on 0 of the seven and 0 of the 80 sampled tasks.

The table gives every task in draw order. The time difference is after minus before and is reported only when both binaries answered. Task names omit `btor2c-`.

| Task | Expected | Before (s) | After (s) | Difference (s) |
| --- | --- | ---: | ---: | ---: |
| lazyMod.cal122 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal136 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal137 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal80 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal97 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cambridge.3.prop1-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.needham.2.prop3-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| **Seeded sample** | | | | |
| lazyMod.loyd.3.prop1-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.vcegar_QF_BV_itc99_b13_p06 | TRUE | TRUE 0.2 | TRUE 0.3 | +0.1 |
| lazyMod.safe_analog_estimation_convergence | TRUE | TRUE 9.1 | TRUE 10.7 | +1.6 |
| lazyMod.lamport.5.prop1-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.vis_arrays_vsaR_p12 | TRUE | TRUE 0.2 | TRUE 0.2 | +0.0 |
| lazyMod.cal76 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.vis_arrays_field5 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.pgm_protocol.6.prop2-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.bakery.3.prop1-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.pgm_protocol.2.prop6-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal36 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.anderson.4.prop1-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal5 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal180 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.lamport_nonatomic.1.prop1-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.vcegar_QF_BV_itc99_b13_p17 | TRUE | TRUE 0.3 | TRUE 0.2 | -0.1 |
| lazyMod.cal90 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.exit.3.prop1-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal37 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cambridge.3.prop1-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal224 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal21 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.leader_filters.1.prop1-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.brp2.4.prop3-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal171 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal84 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal157 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.pgm_protocol.7.prop6-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal214 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.exit.5.prop1-func-interl | TRUE | TRUE 17.9 | TRUE 16.6 | -1.3 |
| lazyMod.firewire_tree.5.prop2-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal17 | TRUE | TRUE 0.2 | TRUE 0.2 | +0.0 |
| lazyMod.seq | TRUE | TRUE 0.3 | TRUE 0.2 | -0.1 |
| lazyMod.leader_filters.7.prop1-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.brp2.1.prop2-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal235 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.pgm_protocol.7.prop2-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.peterson.7.prop1-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.h_b02 | TRUE | TRUE 0.3 | TRUE 0.2 | -0.1 |
| lazyMod.cal68 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.vcegar_QF_BV_itc99_b13_p21 | TRUE | TRUE 0.2 | TRUE 0.2 | +0.0 |
| lazyMod.lifts.3.prop1-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal7 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal197 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.rushhour.4.prop1-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.leader_election.1.prop1-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.leader_election.2.prop1-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal167 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.brp2.3.prop3-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.swap_two | TRUE | TRUE 0.2 | TRUE 0.1 | -0.1 |
| lazyMod.vcegar_QF_BV_pj_icu_icctl_p4 | TRUE | TRUE 0.7 | TRUE 0.3 | -0.4 |
| lazyMod.cal146 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.leader_filters.5.prop1-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.h_Vsa16 | TRUE | TRUE 0.4 | TRUE 0.4 | +0.0 |
| lazyMod.brp2.5.prop2-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal115 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.brp2.1.prop3-func-interl | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal108 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.cal144 | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.fischer.1.prop1-back-serstep | TRUE | TO 60.0 | TO 60.0 | — |
| lazyMod.arbitrated_top_n4_w8_d16_e0 | FALSE | FALSE 6.3 | FALSE 5.7 | -0.6 |
| lazyMod.resistance.2.prop1-back-serstep | FALSE | FALSE 0.5 | FALSE 0.4 | -0.1 |
| lazyMod.loyd.1.prop1-back-serstep | FALSE | FALSE 2.7 | FALSE 2.5 | -0.2 |
| lazyMod.bridge.2.prop1-func-interl | FALSE | FALSE 15.0 | FALSE 14.6 | -0.4 |
| lazyMod.noninitstate | FALSE | FALSE 0.2 | FALSE 0.1 | -0.1 |
| lazyMod.arbitrated_top_n5_w16_d8_e0 | FALSE | FALSE 1.2 | FALSE 1.1 | -0.1 |
| lazyMod.anderson.3.prop1-back-serstep | FALSE | FALSE 0.5 | FALSE 0.5 | +0.0 |
| lazyMod.collision.2.prop1-back-serstep | FALSE | FALSE 1.8 | FALSE 2.4 | +0.6 |
| lazyMod.arbitrated_top_n4_w8_d32_e0 | FALSE | TO 60.0 | TO 60.0 | — |
| lazyMod.mul10 | FALSE | TO 60.0 | TO 60.0 | — |
| lazyMod.iprotocol.7.prop1-func-interl | FALSE | FALSE 0.8 | FALSE 0.9 | +0.1 |
| lazyMod.telephony.1.prop1-back-serstep | FALSE | FALSE 3.0 | FALSE 2.4 | -0.6 |
| lazyMod.gear.2.prop1-back-serstep | FALSE | TO 60.0 | TO 60.0 | — |
| lazyMod.iprotocol.1.prop1-back-serstep | FALSE | FALSE 0.6 | FALSE 0.6 | +0.0 |
| lazyMod.arbitrated_top_n5_w8_d16_e0 | FALSE | FALSE 8.0 | FALSE 7.6 | -0.4 |
| lazyMod.eq_sdp_v5 | FALSE | FALSE 0.4 | FALSE 0.2 | -0.2 |
| lazyMod.arbitrated_top_n4_w16_d32_e0 | FALSE | TO 60.0 | TO 60.0 | — |
| lazyMod.lann.8.prop1-back-serstep | FALSE | FALSE 2.1 | FALSE 2.0 | -0.1 |
| lazyMod.needham.2.prop4-func-interl | FALSE | FALSE 5.1 | FALSE 5.9 | +0.8 |
| lazyMod.brp.2.prop1-back-serstep | FALSE | FALSE 1.4 | FALSE 1.2 | -0.2 |

The trial's cross-width proposals are not adopted, since no two-register relation can exclude a recorded counterexample.

Follow-up issues: #1638 stays open for inductive joint control and datapath invariants over three or more registers for the seven hardware tasks.
