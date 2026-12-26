# Learn branch facts on demand

At 6a57675de, a sample that weakened a claim started a second search. It
fixed the sample's inputs and asked whether any fact still standing would
fail after one step. This recursively tested all surviving equations and
comparisons on every side. In psyco_net_1 the solver has to consider a step
with over 6,000 symbols. In the SSL client examples, sparsely visited states
fit accidental equations with free input coefficients, and every missing
state number supplied a possible disequality on every branch.

Search now tests a claim when it is needed to block a failed step or to
support another such claim. Entry and back-edge counterexamples still weaken
all the relevant facts. Unobserved branch sides wait for a sample. The
unconditional header keeps the initial false claim that requests an entry
sample. A surviving model or undecided query cancels the proposal.
When a retry would discard a proved inner transition, we leave purely
unconditional proposals to existing producers. Otherwise an unconditional
equality can still close a step, as in kinduction_witness_nonlinear_without.
A conditional proof can keep supporting facts from every header. The ordinary
induction checks remain authoritative.

The fitted basis covers loop-carried phis. A fixed input can participate in
guards, orders and imported candidates. A fitted equation is sent to the
solver only if its coefficients after normalization need shifts, negations
and addition. Other rows still contribute when weakening the basis. We
retain constant comparisons as guards and bounds without synthesizing
one disequality per missing value. This trades away some possible fitted
relations, including those requiring general multipliers or fixed inputs.
Dropping predecessor searches entirely lost the phase and parity proofs.
Restricting coefficients to unit magnitude lost half.

## Measurements

Release build with LLVM 23. The SV-COMP wrapper used unreach-call, the
task YAML data model, incremental BMC and k-induction. Times are one local
verifier Total time in seconds. A 40 CPU-second measurement limit applies
to each run. Concurrent local tests introduce timing noise.

| Task | Main 47bbd4a0c | 6a57675de | Change | Verdict |
| --- | ---: | ---: | ---: | --- |
| s3_clnt_2.BV.c.cil-1a | 1.26 | >40 | 4.12 | TRUE |
| s3_clnt_3.BV.c.cil-2a | 0.72 | >40 | 1.49 | FALSE |
| psyco_net_1 | 10.40 | >40 | 16.62 | FALSE |
| apache-get-tag.i.p+sep-reducer | 18.17 | >40 | 18.46 | TRUE |
| egcd3-ll_unwindbound5 | 0.10 | 0.18 | 0.26 | FALSE |

On the first four, learning consumed 2.69, 1.04, 5.84 and 0.43 seconds.
In the reducer, three unconditional proposals had restarted induction and
sent the base case to bounds 7 and 15. It now proves at bound 3 again.

All twelve gains over main in the original survey still prove, in 0.13 to
1.08 seconds. Main ran out of measurement time on all twelve. These were
phases_1-1, Mono1_1-2, mono-crafted_6, 8, 11 and 13, half,
benchmark05_conjunctive, ddlm2013, psyco_security, psyco_abp_1-3 and
psyco_io_1. The rerun covered 17 selected tasks out of the original 515.

Follow-up issues: none.
