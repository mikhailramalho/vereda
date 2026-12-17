# One provenance analysis for induction headers (#1782)

The original 706-row comparison in #1798 recorded a drop in step refusals
from 93 to 33. Safety induction already combines the destinations that the
loop and its direct callees may write. Ranking transitions and bounded
termination tails now share that header builder. Bounded tails still need
the exposure check that keeps escaped objects on concrete unwinding and
the direct stores used to certify affine prefixes.

The old tail scan traversed stored expressions twice to classify copied
initialisation and provenance. Neither result reached the walker. This
change removes both traversals and the unused scalar and assembly flags.
The provenance tests now exercise the shared analysis that determines
whether reachable objects bound the effects of a callback.

Moving the tests exposed a discrepancy. The shared analysis treated a
fresh floating-point value as a possible new pointer solely because of
its type. Floating-point stores now use the same provenance proof as
integer stores. The proof visits every relevant argument and return.
A load or a pointer converted to an integer and bitcast to double still
prevents narrowing. Transfers and aggregate stores remain conservative.

## Comparison against 1ee3c4ce3

The only new proof was the new regression test
`kinduction_callback_scalar`. At both widths it went from UNKNOWN through
bound three to a proof at one. The callback receives the address of a
freshly written float. An unrelated volatile local stays at seven. The
negative control checks the float itself three iterations after the call.
Both builds found the violation with a bound limit of six. The four
existing callback frame and reachability tests agreed at both widths.

There were no new benchmark answers. The sample used the first 30 loop
tasks in SV-Benchmarks eb5dbd4c217 sorted by YAML name with an unreach-call
property and a matching C source. Each run used the declared width,
incremental BMC and k-induction with maximum bound three and a 12-second
limit. Both builds returned 10 SUCCESSFUL, 8 FAILED and 10 UNKNOWN on
identical tasks. The same two runs reached the deadline on both builds.

One remaining case is a callback argument loaded through an acyclic
chain of slots in a callee. Resolving that argument in the header frame
would let the analysis check whether the chain stays stable across writes.

Follow-up issues: #1898
