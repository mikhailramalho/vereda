# Locals initialised on separate branches in repeated-state proofs (#1372)

A screen at bound six of the expected-false tasks in product-lines,
eca-rers2012, ldv-linux-3.4-simple, seq-mthreaded, systemc and locks found
the largest group in product-lines. Instrumenting the checked input audit
at 853b3bc5 showed 165 rejections of a local in isLowWaterLevel and 80 in
isHighWaterLevel. Each branch writes the local before the join, but no
single store dominates the load. With lifetime markers the audit required
both a dominating store and a successful all-path lifetime check.

The lifetime check already proves every read follows a write since the
latest start on every path. Keep the structural requirements explicit
(simple aligned whole-slot accesses and lifetime markers only), then rely
on that check alone for marked slots. Unmarked slots keep the dominance
fast path. The negative regression restarts the lifetime on only one arm.

Paired uninstrumented runs on all 334 expected-false product-lines tasks
used the task data model, LLVM 23, ten workers, an eight-second wall limit
and `--property termination --incremental-bmc --k-induction --max-k-step 6`.

| Before | After | Tasks |
|---|---|---:|
| FALSE_TERMINATION | FALSE_TERMINATION | 80 |
| UNKNOWN | FALSE_TERMINATION | 245 |
| UNKNOWN | UNKNOWN | 9 |

With unlimited steps and a 60-second wall limit, minepump_spec1_product17.cil.c
timed out at bound 4285 before and reported FALSE_TERMINATION in 0.027 s
(verifier time) after. The nine remaining tasks are elevator variants.

Follow-up issues: #1982.
