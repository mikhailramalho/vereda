# Affine equalities from induction models

A failed depth-one step can start from an unreachable valuation of the
header PHIs. Two counters might always advance together even when each
update uses nonlinear operations. A branch can transfer a unit between
flags while preserving their sum. The static affine pass loses some of
these correlations.

## Proposal and proof

Use the first pre-havoc constants as a seed for equations on integer
PHIs. Reuse the retained transition to find a successor violating those
equations under their joint hypothesis. Keep unchanged rows. Combine
rows with equal changes by subtraction and opposite changes by addition.
For example, a transition from (1, 0, 0) to (0, 1, 0) suggests x + y = 1.
A later transfer to z then suggests x + y + z = 1. Zero extend the inputs
and allow enough bits for their total. The original updates retain their
bit-vector semantics, including wraparound.

Query only while some equation excludes a failed step input that the
static pass missed. Each successful round merges at least two rows.
Disjoint supports keep total coefficient storage linear. Greedy pairing
can miss overlapping and weighted relations. Stop when a sample gives no
new relation. A dense elimination prototype ran over 15 s on
at.7.prop1-func-interl versus about 1 s on main. Probing independent
changes one by one also roughly doubled the cost on
pgm_protocol.2.prop6-back-serstep in an exploratory run.

The sample only proposes candidates. One seed can be unrepresentative of
other entries. The ordinary candidate checks still have to establish
initiation and preservation, and the base case and safety step still
have to succeed. Missing values and unsupported solver results abandon
the proposal.

## Measurements

Compared Release builds against c578dbe73 with LLVM 23.1.6 and
sv-benchmarks eb5dbd4c217. Used the unmodified hardware-verification-bv
btor2c-lazyMod inputs, unreach-call, incremental BMC and k-induction.
No additional assertions or simple-path assumption were used.

| Task | Main at k = 1 | Sampled at k = 1 | ILP32 / LP64 total seconds |
| --- | --- | --- | --- |
| diagonal | unknown | proved | 0.061 / 0.072 |
| client_server | unknown | proved | 0.091 / 0.084 |
| Heap | unknown | unknown | |
| h_Vending | unknown | unknown | |

The first proof uses state_8 = state_6. The second uses
state_7 + state_9 + state_12 + state_14 + state_75 = 1.
The diagonal correctness witness names the equality. The client_server
witness has an empty invariant set because the header debug binding for
state_75 is poison. The internal proof still uses the full relation.
The unsafe anderson.3.prop1-back-serstep, collision.2.prop1-back-serstep
and arbitrated_top_n5_w8_d16_e0 inputs gave counterexamples at bounds
5, 7 and 19 respectively on both architectures.

For a broader cost check, took every 26th input starting at the first
in sorted btor2c-lazyMod.*.c order, LP64, max-k-step 1, six workers,
30 s external measurement limit including compilation. Both builds
proved 9, returned unknown on 35, and timed out on the same 3. For the
44 completed pairs, median wall-time ratio was 0.998 and summed wall
times were 162.9 and 164.1 s. Three paired reruns of the largest absolute
increases gave median verifier times in seconds of 7.28 to 6.96 for
cal72, 8.78 to 9.28 for pgm_protocol.2.prop6-back-serstep and 7.60
to 7.98 for cal167. Shared-machine noise and the depth-one limit
restrict what this sample says about full-run performance.

Follow-up issues: none.
