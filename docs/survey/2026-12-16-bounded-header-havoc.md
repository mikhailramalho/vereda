# Shared header havoc for bounded termination tails (#1853)

A symbolic bound or a finite pointer walk lets the walker replace the
remaining iterations with one arbitrary iteration. The bounded transition
used to build a second memory plan and a second set of PHI values. It now
passes two refinements to `headerState`. Ranking and safety transitions
supply neither.

* For each nonescaping scalar object, every store must have a compatible
  affine address before we narrow its havoc. All prefixes and integer PHIs
  use the same iteration, between the cut and the symbolic bound. A wrap
  or a failed range operation keeps the shared whole-object havoc.
* Link traversal collects complete pointer values before havoc, including
  the cut frontier. A rank requires a null exit, progress on every back
  edge and an acyclic graph. The walker checks each link again against
  the final memory before using the transition.

The loop-specific analysis still checks eligibility and identifies direct
stores. The shared may-write analysis now decides which other bytes and
pointer tags may change. In particular a fixed pointer assignment can
coexist with a narrowed array. Removing the exposure check also admitted
four escaped-global cases that require concrete unwinding, so the bounded
transition retains that check.

At a maximum bound of four, the new `termination_prefix_slot_safe` test
changed from UNKNOWN with the local baseline to TRUE on both 32-bit and
64-bit targets. The twin can enter an infinite loop after the sixth index
stores a different pointer. It stayed UNKNOWN at both widths. The focused
termination run had 679 passes, 66 skips and no failures.
