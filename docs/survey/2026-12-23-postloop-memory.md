# Post-loop assertions on memory cells

The extra unreach-call candidate pass in #2542 follows registers through exit
phis. An assertion can also reload a value that remains in memory. For a simple
load compared with a constant, walk the dominator chain to the nearest loop
header dominating the load whose loop does not contain it. This chooses where
to try a candidate. The assertion does not establish any fact at that header.

Accept a fixed path of constant indices from a mutable defined global outside
TLS or a dominating frame-private alloca. Leave variable indices, volatile or
atomic loads and pointers obtained by dereferencing other pointers alone.
Reuse the witness expression evaluator to replay that address, load and
comparison against each arrival's memory. It checks readability, alignment and
tracked initialization. Convert loaded bits to the encoder's representation
before computing the comparison so native floating comparisons use the same
representation as ordinary loads.

Entry and preservation still have to hold independently. A write through an
alias can refute the proposal. Code after the loop runs normally even when
the check at the header succeeds.

## Measurements

Paired release builds against #2542 at 1e907211e, with incremental BMC and
k-induction for unreach-call. The table gives median reported total seconds
over three alternating runs at a maximum k of 3. Each positive control went
from UNKNOWN at that limit to proved at k = 1.

| Cell | 32-bit base | 32-bit patch | 64-bit base | 64-bit patch |
|---|---:|---:|---:|---:|
| Global integer array element | 0.504 | 0.228 | 0.383 | 0.141 |
| Private stack array element | 0.563 | 0.255 | 0.549 | 0.286 |
| Global float field | 2.249 | 0.728 | 1.825 | 0.584 |

With a bad initial value or a possible aliasing write, the induction check
explicitly dropped the proposal at both widths in the k = 3 runs. At a
maximum k of 16 both binaries found both bugs at both widths.

In a separate 32-bit run with a 60-second external limit per task, neither
build reached a verdict on float-benchs/image_filter or seq-pthread's
cs_fib_longer-1, cs_stack-1 and cs_queue-1. The last base bounds attempted
were respectively 1, 7, 6 and 2 on #2542 and 1, 7, 6 and 4 here. A single
timed run under concurrent load does not establish a speedup on the queue.

## Many assertions on one loop

A global int array of 1000 cells starts at zero. Each of 3000 iterations
chooses j by masking a nondeterministic integer with 511 and assigns
`x[j] = x[j] / 3 * 3`. After the loop a separate check calls reach_error
when each of the first N cells exceeds 1000. The unbounded retry checks
each proposal against the arrival memory. This becomes expensive.

Single 32-bit runs at k = 1, in reported total seconds. The last column
uses main 5fea9a754 plus the revised cell proposals.

| Checks | #2542 | Uncapped 112b0ef66 | Capped |
|---:|---:|---:|---:|
| 31 | 0.038 | 0.752 | 0.736 |
| 32 | 0.038 | 0.674 | 0.673 |
| 33 | 0.039 | 0.649 | 0.705 |
| 200 | 0.084 | 10.635 | 0.822 |
| 800 | 0.266 | timeout at 25 s | 0.472 |

The baseline returned UNKNOWN throughout. The uncapped branch proved every
completed case. With the register equality limit applied independently to
cell proposals per header, 31 and 32 still proved. The other cases returned
UNKNOWN. This can lose proofs and still costs time compared with #2542.

Only emitted cell proposals consume slots. Two successive loops with 33
checks each proposed 32 cells apiece. All assertions remain active. With
a possible exit after 12 iterations and only the omitted cell zero able to
receive 2000, the result was UNKNOWN at k = 1 and FAILED with a limit of 16.

Follow-up issues: none.
