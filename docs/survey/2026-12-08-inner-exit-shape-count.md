# Inner-exit shape count

The baseline is 48d3030d, the head of #1199 (stacked on #1157, #1168, #1172,
#1180 and #1188). No verifier code was changed.
YAML inputs, widths and expected verdicts come from sv-benchmarks/c.
All runs use CPUs 70-79, four slots and GNU timeout with SIGKILL at 300 s.
The 64 loop-invgen properties give 39 TRUE, 1 FALSE and 24 timeouts.
NetBSD overflow first received SIGTERM at 283.06 s. Its isolated replay times out at 300.01 s.
The unreach-call measurements below give TRUE, FALSE, timeouts and summed seconds.
Loop-invgen: 23, 1, 5, 1557.30 s over 29 properties. Loop-lit: 24, 0, 8, 2405.72 s over 32.
Loop-new: 8, 0, 3, 1282.56 s over 11. Loops-crafted-1: 21, 4, 30, 9137.04 s over 55.
No expected-false task returns TRUE. Commands and results are in scratch/before.

The 65 unresolved properties each have an SMT-only and a solved-dump replay at k=1.
Solved dumps also visit the existing lazy refinements. Local Z3 supplies free-variable model values.
The 87 step queries are SAT. Their disjunction includes candidate and cut obligations, not just assertions.
Nineteen properties have no step: the driver excludes overflow and termination. Three safety steps are unsupported.
The remaining 43 safety tasks have models. Forty have flat or sequential loops; three have nests described below.
Per-property shapes, diagnoses and model paths are in scratch/triage.csv and scratch/triage.json.
Here O means no-overflow, T termination and U unreach-call. These lines cover all 24 loop-invgen timeouts.

NetBSD_loop (O): signed flat unit loop. No step.
SpamAssassin-loop (T), SpamAssassin-loop.i.v+cfa-reducer (O): signed nest, conditional strides i=1/2 and j=1/3. No steps.
apache-escape-absolute and apache-escape-absolute.i.v+cfa-reducer (O): signed sequential unit loops. No steps.
apache-get-tag.i.v+lhb-reducer (O), apache-get-tag (T): signed sequential loops with optional extra unit updates. No steps.
apache-get-tag.i.v+nlh-reducer (U): signed sequential equality-controlled loops. The model admits negative carried t; local signed ranges are missing.
fragtest_simple (U): signed sequential unit loops. The model separates later k=0 from j=196607; a cross-loop nonnegative relation is missing.
half_2 (O,T,U): signed sequential strides 2 and 1. O and T have no steps. U admits n=5,i=16384,k=-8187; i<=n+1 is a flat overshoot gap.
heapsort (T,U): signed nest, optional j+1 followed by j*2. T has no step. U admits r=851968>n=606258; r<=n is missing. There is no fixed stride.
id_build, id_build.i.p+nlh-reducer, id_build.i.p+sep-reducer and id_build.i.v+lhb-reducer (O): signed unit nests. No steps.
id_trans (O): signed flat unit loop with division. No step.
nest-if3 (U): signed unit inner counter, conditional outer l+1. The model has 0<l=322978<n=610353 and reaches the existing inner cut.
nested6 and nested9 (O): signed affine unit nests. No steps; both U properties prove TRUE.
sendmail-close-angle (O): signed flat unit loop. No step.
string_concat-noarr (T): sequential unit loops and a terminal self-loop. No step; termination is expected false.

Loop-lit bhmr2007: flat conditional updates; the model violates a+b=3*i. Ddlm2013: flat unsigned updates; parity and flag relations are missing.
Loop-lit gj2007b: flat conditional saved counter; m exceeds n. All four gsv2008 variants: flat variable updates; x<0,y=INT_MAX is admitted.
Loop-lit mcmillan2006: sequential array loops. The step rejects a loop write whose base may be null or outside the program.
Loop-new count_by_k: flat variable stride; k=9,i=8999994 lacks divisibility. Count_by_nondet: flat fresh stride; k=1000031>i=80258.
Loop-new half: flat conditional unit updates; the model loses the parity/count relation. Nested-1 proves TRUE.
Crafted Mono1_1-1, Mono3_1, Mono4_1, Mono5_1 and Mono6_1: flat conditional loops, expected false, with distant real violations.
Crafted Mono1_1-2: flat conditional strides 1/2; odd x=99999999 needs phase congruence, not an overshoot interval.
Crafted iftelse: flat unsigned stride 3 and conditional counters; the model has i=5,j=UINT_MAX-2. Loopv1 and loopv3 lack congruences modulo 3 and 4.
Crafted mono-crafted_1, _3, _6, _7, _8, _9, _10, _11, _12, _13 and _14: flat or sequential conditional phases. Models lose phase bounds, congruences or cross-loop equalities.
Crafted nested_delay_nd: signed unit inner counter and conditional flag store. Refined models leave a,b and inner st,c unrelated; guarded flag/count facts are needed.
Crafted sumt2 through sumt6: flat unsigned conditional updates; models violate the sum of the carried counters equalling l.
Crafted vnew1: unsigned sequential strides 3 and 1; n=49152,i=147456,k=0 exposes the flat overshoot gap i<=n+2.
Crafted vnew2: flat unsigned stride 3; i=j=k=20000000 lacks divisibility by 3. Its next value is SIZE+2; an overshoot interval permits this bad value.
Crafted theatreSquare and watermelon: flat loops in sequential calls. Both steps reject multiple outer loops across reachable functions.

No timeout supplies a new unsigned, fixed non-unit or conditional inner-counter exit path for the existing lazy producer.
The unsigned nested3/nested5 cases give 3 TRUE and 3 FALSE in 0.14–0.18 s. The non-unit nested bh2017-ex1-poly proves TRUE in 0.55 s.
Half_2 and vnew1 match the numeric overshoot form, but their flat steps never invoke the inner producer. Supporting them needs a separate refinement entry point.
Work stops after the count. No producer, new proof path, new C fixture, native sanitizer run or after sweep was added.
Fresh build passes. CTest -R kinduction -j16: 257 passed, 27 skipped, 22.47 s. CTest -L vereda -j16: 3530 passed, 5 skipped, 255.90 s.
CTest uses a four-slot verifier launcher. Sweeps, isolated replay, diagnostics and CTest phases do not overlap. Logs are under scratch/.
Follow-up issues: #1201 (overshoot bounds after a strided exit, half_2 and vnew1),
#1200 (linear equalities over conditionally updated counters, sumt*, bhmr2007,
half), #1177 (congruences), #1194 (loops in callees), #1186 (no-overflow step).
Termination proofs and deep expected-false counterexamples are not filed.
