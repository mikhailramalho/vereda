# Unit tests deleted values the encoder still had bound (#2139)

`vereda/fptosi_sat` aborted once in CI with `mkFPIsNaN: sort (_ BitVec 33)
is not usable here`. The verifier was not at fault; the test was.

## Cause

The encoder keeps each value's term in a map keyed by the value's address,
and `Encoder::value` looks there before it encodes a constant. The test
built a call per input, encoded it, and deleted it, while the encoder lived
on. A `ConstantFP` made later could get the deleted call's address, and the
encoder then returned the call's i33 result for the float constant, which
reached `mkFPIsNaN`. Whether an address comes back depends on the allocator,
so the test failed only now and then. A copy of the test that logged each
reuse found thousands of reused call addresses per run, and on one run a
float constant at a deleted call's address, which aborted with the same
error on an i8 result.

`vereda/float_miter` had the same flaw: it deleted a float `fneg` and its
argument, then made double constants with the same encoder.

In a verification run the IR outlives the encoder, so no bound value is
deleted and this cannot happen there.

## Fix

Both tests keep every value they make until the encoder is done with them,
then delete them.

| `vereda/fptosi_sat`, 40 runs | failures |
| --- | --- |
| before | 1 |
| after | 0 |

Follow-up issues: none
