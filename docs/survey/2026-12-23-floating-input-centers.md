# Replay comparison centers at distinct floating input sites

The existing floating replay gives each input the same value. Two inputs
with disjoint ranges cannot both satisfy their guards that way. Even a
single input may have an interesting interior away from the existing
comparison constants and their neighbors. On lunarlander_14 the baseline
was still in a base solver query at 60 seconds, with 2.1 GiB peak RSS.

After exhausting the existing trials, collect finite comparison constants
per input call. Associate a load with an input store at the same base and
constant offset. This association can miss aliasing or overwrites. It is
only used to suggest values. The walk executes the actual stores, compares
the resulting values and checks the ordinary violation formula. A failed
trial provides no facts to the symbolic search.

Try a single tuple using each site's midpoint between its lowest and
highest constants. Halve both endpoints in their original format before
adding to avoid overflow. Keep the lower endpoint if no strict interior
value results. Unmatched inputs receive zero. Skip the tuple when it only
repeats a common endpoint. This uses the existing replay bound and leaves
the order of all previous trials intact. An unsuccessful tuple can still
cost an extra walk and solver query on a safe input.

## Measurements

With the wrapper, k-induction, two CPUs and 60 seconds per task, the 46
neural network rows on 105a88515 gave 21 expected FALSE and 25 timeouts.
The tuple gives 30 expected FALSE and 16 timeouts with no wrong verdict.
The nine gains took 0.81 to 1.51 seconds. The new results are lunarlander 14, 15, 16, 18, 40 and 95 and the four-layer
width-16 poly networks at thresholds 3, 4 and 5. Replaying just distinct
lower endpoints recovered the six lunarlander cases. Using centers also
recovered the three poly cases.

For each of the 30 violation witnesses, an independent GCC build of the
input with the YAML return values reached the source assertion. The build
used -m32 -msse2 -mfpmath=sse -ffp-contract=off and trapped extra reads.
The 16 remaining timeouts include six larger poly networks, three prop_bool
cases and seven activation functions.

Seven alternating runs on safe controls gave median verifier times of
38 to 38 ms for float_candidates_safe, 28 to 33 ms for the new volatile
overwrite control and 211 to 205 ms for kinduction_fp_simple_products.
The floating, witness, nondeterminism and replay selection passed 852
tests with 258 skipped, including a standalone rerun of guarded_witness
with LLVM 23 clang. Three new tests cover both data models.

Follow-up issues: none
