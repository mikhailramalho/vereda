# Check floating abstraction inputs in an exact base walk

The seven remaining neural activation cases reached k = 1 but timed out
on 434491e48. Both floating abstraction queries found models. The next
step equated every abstract result with its exact IEEE operation and the
exact search did not finish. The second model for softmax_9 already
contained four inputs that failed the source assertion in an independent
GCC run. Earlier probes set all four inputs to the same value, making
each normalized output exactly one quarter.

Keep the reached floating return values from the last abstract query.
The model supplies the input bits only. Replay the sequence privately
at the same bound without abstraction. The replay has to consume all
inputs, match their widths and reach a concrete failing check. The
ordinary solver and witness code handle that failure. A different path
can discard a proposal, and the original exact search remains necessary
when replay is inconclusive. No state from the abstract model is used
to prove safety.

A sequential induction base records these floating returns even without
a witness request. If the IR would otherwise be discarded before solving,
keep it until abstract solving and replay finish. This can increase peak
memory during that phase. A spurious proposal can cost another walk.

## Measurements

I used the ILP32 wrapper with incremental BMC, k-induction, two CPUs per
task and a 60 second wall limit. Both comparison builds used LLVM 23.
The six other cases, expm1_3, expm1_4, expm1_5, logistic_7, sin_5 and
softplus_4, still timed out at k = 1. In a diagnostic run neither
abstract model triggered their assertion under independent execution.

The new ILP32 and LP64 controls use distinct positive inputs with a
common interval. One requires their product to be positive for failure.
The other requires a product of at least four even though both inputs
are strictly less than two. The test checks that an abstract product
cannot make a safe program fail.

softmax_9 now reports FALSE_REACH at k = 1 in 8.04 s using 198 MiB
peak RSS. An independent GCC -m32 build with SSE floating arithmetic
and contraction disabled consumed the four values from the YAML
violation witness and reached the source assertion.

The first timed run of sin_5 used 418 MiB on main and 504 MiB with
replay. A paired repeat gave 501 and 503 MiB. On expm1_5 the first
comparison was 316 and 424 MiB and the paired repeat was 436 and
474 MiB. These peaks include the exact solve running until timeout.
The individual private walks took about 1 ms.

The floating, witness, nondeterminism and replay selection passed
739 tests with 256 skips. All four new controls passed again after
strengthening the safe check to require an exact solver retry.

Follow-up issues: none
