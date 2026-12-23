# Fold concrete loop prefixes in floating input trials

The unrestricted wrapper enables unlimited incremental bounds. Its private
floating trials still walked once with the default maximum of 384 and
without the incremental walker's loop folding. In a diagnostic run on
poly_512_thresh_3, explicitly raising that maximum to 2048 exposed a
violation in 0.4 seconds with input 3. The default search timed out.

For unlimited incremental runs, give each floating trial a fresh incremental
walker. Its existing rules can extend concrete prefixes within the ordinary
growth and storage allowances. Discard the state after that trial. Explicit
bounded runs keep the old walk. A candidate must still satisfy the ordinary
violation query. A cut or inconclusive trial leaves the unrestricted search
intact. An unsuccessful trial may now spend longer walking a concrete loop.

## Measurements

On the 46 neural network FALSE rows, 4162b1b3a gave 30 FALSE and 16
timeouts. With folding, 36 gave FALSE and 10 timed out. Both used the
wrapper, ILP32, incremental BMC with induction, two CPUs and 60 seconds per
task. Jobs ran concurrently, so times describe observed costs only.
The three poly_512 thresholds 3 through 5 took 0.88 to 0.95 seconds.
The three prop_bool rows took 2.79 to 3.77 seconds. The three poly_1024
and seven activation rows timed out on both builds.

For all 36 witnesses a separate GCC build using -m32 -msse2 -mfpmath=sse
-ffp-contract=off consumed the YAML return values in order with a trap
for extra reads. All reached the error, with 33 source assertion failures
and three calls to a supplied reach_error for programs declaring it extern.

Seven alternating runs on each safe control gave median verifier times
of 26 to 25 ms for float_candidates_safe, 24 to 23 ms for
float_candidates_distinct_safe and 127 to 126 ms for kinduction_fp_simple_products.
All 39 selected regressions passed, including a 500-iteration trial and
its explicit four-step bound on both data models.

Follow-up issues: none
