# Infinite executions that bypass opaque calls (#1369)

The [target survey](2026-12-11-unknown-target-survey.md) identified sixteen
environment-owned pointers and one callback reached through a global table
of struct pointers. A fallback may call any function whose address is taken.
In particular, both tgfx_timer and n411_init_board have their addresses
taken and can themselves call out. Assuming that every callback returns
would hide possible recursion.

An infinite execution can avoid all of those calls. For example, in
max2165 the loop can choose a nonzero continuation flag and a selector
outside the switch cases forever. The solver chose -1 for both. The
dispatcher's state stays at zero. The initialization and state equality
matter as much as the back edge.

## Candidate and proof

When the first refusal is a potential callback, try one private checked
lasso search up to bound two, respecting smaller requested bounds. Stop
paths at the beginning of each non-entry block of the entry function
containing an ordinary call. Keep intrinsics, verifier builtins and
recognized run ends for the usual audit. This drops whole paths including
argument evaluation in the same block. Simply deleting the call could make
a loop repeat by losing the effect that ends it.

The initial block is mandatory. Cutting it loses pppox, whose initialization
calls sock_register through pppox_init before dispatch. All surviving
calls still need the existing recurrent-state admission checks. The copy
goes through checked arithmetic, memory and register audits, then the
ordinary satisfiable repeated-state query. A cycle cannot use an inserted
abort edge. There is no proof of termination on the restricted copy. If no
cycle is certified, the original refusal stands. The original module, its
candidate functions and the walker fallback are unchanged.

## Historical 25

Compared f65eb6a93 with this change on sv-benchmarks eb5dbd4c217 using
LLVM 23.1.6, Release, the YAML data model, termination.prp,
`--incremental-bmc --k-induction --dump-ir-too`, ten workers and a
30-second limit per front-end invocation.

| Version | SUCCESSFUL | FAILED | UNKNOWN | Timeout | Wrong |
| --- | ---: | ---: | ---: | ---: | ---: |
| Baseline | 7 | 0 | 17 | 1 | 0 |
| Restricted candidate | 7 | 13 | 4 | 1 | 0 |

The new FALSE_TERMINATION answers are pppox, i2c-algo-pca, max2165,
mc44s803, mt2060, qt1010, tda18212, tda18218, dvb_dummy_fe, rtl2830,
stb6000, tda826x and tua6100. All thirteen agree with the task YAML.
The seven existing successes are the six parameter examples and
cs_stateful-1. Both versions time out on flow_funcptr_table.

The remaining UNKNOWNs are n411, both turbografx harnesses and btmrvl.
The last three already encounter the formatting helper in vsnprintf as
the first potential callback on this baseline. The btmrvl initialization
also allocates through a wrapper using a size parameter. No restricted
lasso is admitted there.

Follow-up issues: #1991 for the four driver diagnostics, #1424 for
repeated states in callees.
