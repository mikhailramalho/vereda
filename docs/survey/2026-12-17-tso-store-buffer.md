# TSO store buffers

Part of #1938. The default model is SC. With `--memory-model tso`, a
shared ordinary store issues in program order and becomes globally visible
at a later flush. A store has one flush across all its bytes. The last
enabled flush in each thread precedes the next enabled flush, system
seq_cst operation or fence, synchronization event and worker completion.
The encoding reserves one extra rank per possible flush. This lets a finite
prefix end with buffered stores by placing their flushes after the prefix.
It imposes no fixed queue size.

A read takes the latest visible write or the newest pending local store
to the same bytes. The local store's flush rank is a lower bound on the
source rank even while pending. Only a local source can reach or exceed
the load rank. Foreign visible writes can supersede an already flushed
local store. The byte encoding retains pointer provenance and handles
symbolic overlaps. Traces show instruction issue order. Flushes are
internal solver choices.

Seven litmus controls cover both models. The store-buffer test allows both
threads to observe their own write and read zero from the other under TSO.
SC rules this out, as do system seq_cst fences or seq_cst stores. The FIFO
and symbolic address tests verify publication order, forwarding and join
visibility. An acquire fence yields UNKNOWN. Verifier atomic regions,
race and deadlock checks also stay outside the TSO encoding.

The pthread-wmm inputs already implement buffers in C. Running the 19
`*_tso.oepc.i` inputs under default SC for ILP32 unreach-call with a
60 second limit per input found the expected violations in mix012 and
mix034 in 36.3 and 42.5 seconds. The other 17 reached the time limit
during solving. These measurements exercise the existing instrumented
encoding and give no evidence of a speedup from native TSO.

Follow-up issues: none
