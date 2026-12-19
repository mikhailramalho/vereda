# Checked cycles across dispatch and input loops

On 7e6c213bb the lasso audit requires every branch of a function to pass.
In drm_usb only dispatch arms read uninitialized pointers. In SystemC the
scheduler can bypass an uninitialized local in a callee. Constant-guard
loops sometimes have a bare unreachable cleanup default.

On a private copy we can stop at such blocks. This may lose valid cycles,
but no edge returns from a stopped block. Both ordinary audits still
apply. A two-iteration probe on this copy can supply a counterexample
only. If the probe fails the normal walk continues unchanged.

Fixed byte allocas go through the same lifetime, initialization and
offset checks as arrays. Constant-divisor remainder must exclude zero
and signed minus one.

When an integer input is compared with a small alphabet of literals and
passed to a helper, try those choices on its integer globals. A search
examines up to 64 inputs along a path, 2,048 states and two million
instructions. The helper may repeat a state while its caller advances.
Every hint must therefore pass an independent walk from program entry
on the checked graph. Only a repeated header state with its memory read
footprint in one activation can give FALSE_TERMINATION.

## Named inputs from #2246

Release LLVM 23.1.6 and Bitwuzla with each SV-Benchmarks YAML width,
vereda.py --property termination --max-k-step 32, one run per input
with a 14 second wall limit. Times are verifier-reported seconds.

| Input | Verdict | Seconds |
| --- | --- | ---: |
| drm_usb 32_1 | FALSE_TERMINATION | 0.048 |
| drm_usb 43_1a | FALSE_TERMINATION | 0.039 |
| Problem14_label54 | FALSE_TERMINATION | 0.122 |
| Urban-2013WST-Fig1-alloca | FALSE_TERMINATION | 0.020 |
| kundu2.cil | FALSE_TERMINATION | 0.070 |
| pc_sfifo_2.cil-2 | FALSE_TERMINATION | 0.037 |
| for_infinite_loop_1 | FALSE_TERMINATION | 0.018 |
| for_infinite_loop_2 | FALSE_TERMINATION | 0.017 |
| array14_alloca | UNKNOWN | 4.016 |
| array15_alloca | UNKNOWN | 5.705 |
| HarrisLalNoriRajamani-2010SAS-Fig3-alloca | UNKNOWN | 0.045 |

The two arrays still require reasoning about runtime lengths and
data-dependent indices. Harris Fig3 is a terminating control in the
available termination-memory-alloca YAML. This sample measures named
cases only.

Follow-up issues: #2246
