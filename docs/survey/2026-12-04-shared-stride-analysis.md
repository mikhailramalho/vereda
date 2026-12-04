# Classify shared-stride bytes and arithmetic together

Baseline: main at 27c8f70efc6146ad42be17bfd24335d18d8d109f, including
merged #843 and #851. This follow-up does not claim #843's glob speedup.

Memory::ite previously queried arithmetic and then classified shared
stride guards, walking a value twice on the first query. The classifier
now returns both summaries in one traversal and populates the ordinary
arithmetic memo. Its arithmetic flag includes ITE guards even when the
stricter value classification permits their stride products. Array reads
remain opaque, and the object-flush decisions are unchanged.

Standalone arithmetic() keeps its separate traversal. Its own operation
check can skip operands, and cached nodes return immediately; this change
does not add a general stop after finding one arithmetic-bearing child.
Only the second runtime pass in the memory-merge caller is removed.

The unit classifies first, with explicit expected results, then queries
arithmetic(). This exercises the newly populated memo on both pointer
widths, including the nonlinear-root and ordinary postorder writes.
Constants, stride products, complex choices and opaque array reads are
covered alongside the existing solver proofs for pointer joins. Changing
either arithmetic-memo write to false makes the strengthened test fail
at its subsequent arithmetic() check; both mutations were tested.

The local Vereda suite completed 1617 selections with zero failures and
one existing skip; the imported sample completed 934 selections with
zero failures including expected skips. The 18 guardrails and seven
watchlist cases retained their verdicts after reversed-order confirmation
of shared-host cutoff and timing/memory outliers. No new speedup is
claimed from these noisy measurements. LLVM 23.1.6, camada 0.27 and
RelWithDebInfo were used, on CPUs 20-39 and 60-79 without compilation
overlapping timed runs.

SMT dumps are byte-identical for glob at bound 3, glob_append at bound 2,
and framebuffer, floppy, s3 and cars at bound 2. CI remains the separate
regression gate.

Related issue: #745; merged implementation: #843.
