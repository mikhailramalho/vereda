# Affine cell updates through branching callees (#1949)

At `69b5a0d9` the 64-bit reproducer remained UNKNOWN through bound
three. The straight-line restriction hid both stores from discovery,
even though each path preserves `y = 3*x + 2` modulo the integer width.

Discovery now records reachable blocks in reverse postorder for each
direct writer with an acyclic CFG and normal exits. The hull reuses
that order for all widths. It binds actual arguments at each call,
applies phi assignments on incoming edges and joins the affine spaces
before executing the shared suffix once. All returns contribute to
the caller state. A backedge or unsupported exit keeps the ordinary
unknown-write transfer. The walker still checks entry and preservation.

With `--k-induction --max-k-step 3`, the reproducer now proves at bound
one on both ILP32 and LP64. Changing the larger increment from 12 to
11 gives a counterexample on both targets. An LP64 variant that merges
the increment before the second store also proves at bound one.

Follow-up issues: none
