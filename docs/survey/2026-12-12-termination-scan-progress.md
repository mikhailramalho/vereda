# Termination of searches with memory-dependent exits (#360)

The historical 29 unanswered array tasks predate both object bounds and
fixed-cell promotion. Main already proves `cstrlen` and `count_down`.
At unwind 1, four of the 42 array-memsafety tasks with a termination
property still give UNKNOWN. Their progress is visible in SSA, but a
single affine recurrence misses it. Promoting a load from a moving
address as though it were a fixed cell would change the search.

## Progress through an object

Consider a pointer phi at the loop header. Trace every backedge value
backwards through phis and unit byte steps. The search records separately
whether a step has occurred, so reaching a shared definition via a step
cannot mask a path with no step. Every path back to the header value
must have taken a step. Reject other origins, including resets, other
header phis and values from outside the loop. Require a single direction
across the whole graph.

Each step must access the byte at its source. The access either dominates
the step or occurs in the same block, which must finish before a backedge
can use the result. This covers post-increment where the pointer addition
precedes the load. Under the existing termination assumption of in-bounds
access, an infinite run cannot take infinitely many such steps through
one finite object. No particular sentinel or memory contents are assumed.

* In `openbsd_cstrstr` the inner loop advances the outer pointer an unknown
  number of times. A cycle in the SSA graph is harmless. On a finite trip
  to a latch, following the actual incoming values backwards always goes
  to earlier dynamic definitions and ultimately this iteration's header.
  The prover still checks each inner loop separately.
* In `cstrncat` the short-circuit arm skips the access, but the boolean phi
  on that edge forces an immediate exit. In `substring` the unchanged
  pointer comes from a return arm. A cleanup switch uses the very same
  comparison that selected that arm. Ignore an incoming value only if
  its edge forces the merge block's terminator outside the loop.

## Progress through an index range

In `diff`, a hit sets a flag and leaves the index unchanged. Match the
incoming edges of the index and flag phis at the unique latch by block.
A constant flag value that falsifies a mandatory continuation test
precludes another backedge. Every other incoming value must increment
the header index by exactly one. A strict signed or unsigned upper guard
on every continuing iteration excludes the corresponding maximum, even
if the bound changes. Thus an infinite sequence of backedges would be
strictly increasing in a finite order. The proof uses no overflow flags.

Both arguments are sufficient conditions checked on existing IR. Failure
leaves the other proofs and the walk available. Neither argument gives
an exact trip count for summarizing the loop's effects.

## Validation

With the ILP32 data model and `--property termination --unwind 1`, main
(d7e67cdc) and the changed verifier agree on 38 TRUE results. The four
cases above move from UNKNOWN to TRUE. All 42 match the expected verdicts.
The sample contains only terminating tasks. At both widths the five
infinite controls fail verification. The global control has a proved
repeated state. The four array and pointer controls give UNKNOWN on
unwinding failure, so they check refusal of a false termination proof.

Follow-up issues: Prove recurrent states for moving pointers and indexed array loads.
