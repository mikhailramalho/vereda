# Reuse loop and affine row information

The walk caches static exit and no-trace decisions by loop within one thread
mode. Summary and induction eligibility is still checked at each call.
Wide candidate rows index terms by identity and cancellation partners by
coefficient. Iterating each bucket in original order preserves cancellation
of conditional updates even for self-inverse coefficients.

On 76baac707, a direct extraction of the row assembly and partner walk
took 95.2 ms for 25 rows of 1,000 independent 32-bit symbols with coefficient
one. The indexed code took 2.4 ms. Two-term rows over 100,000 repetitions
took 6.0 and 6.5 ms respectively. This measures row preparation only.
Opposite coefficients may still require quadratically many actual
cancellations. The loop cache has no isolated timing.

Follow-up issues: none.
