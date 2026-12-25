# Narrow arithmetic by signed ranges

The term builder narrowed a product or a signed division only when an operand
was literally a sign extension or had known zero high bits, although it keeps
the signed range of every term. It now uses that range. A remainder, a choice
of constants or a sum of extended values narrows too, and so does a nonnegative
dividend under a negative divisor. The range used is the one that holds on
every path; ranges found under path facts live in a separate cache and never
reach the shared term. Nested divisions and remainders by constants are
composed before narrowing, which would otherwise hide the inner operation.

The overflow tests folded by power-of-two widths when built, and by exact
ranges only when decided later. Both now share the exact check. It runs before
the constant cases, since x + 1 overflows only at the maximum and becomes an
equality, which is not folded by ranges. The encoder's own query for overflow
tests met before the first branch is no longer needed.

User-space instructions, with a limit of 60 s of CPU time per task, for tasks
both builds finish. The first set is a random part of the 64-bit nonlinear
tasks. The second is a sample of solved tasks over all properties and
directories. No verdict was lost; one task near the limit in each set finished
in some runs only, at equal instruction counts where that could be compared.

| Set | Tasks | Change in instructions |
| --- | ---: | ---: |
| nla-digbench, `-ll` variants | 116 of 130 | -3.4% |
| Mixed sample | 206 of 209 | -0.9% |

| Task | Before (G) | After (G) |
| --- | ---: | ---: |
| btor2c-lazyMod.needham.3.prop4-back-serstep | 43.35 | 11.32 |
| prodbin-ll_valuebound100, no-overflow | 3.98 | 1.07 |
| ps6-ll_unwindbound100, unreach-call | 8.23 | 5.48 |
| egcd2-ll_unwindbound5, no-overflow | 9.03 | 10.26 |
| egcd3-ll_unwindbound20, unreach-call | 7.98 | 8.98 |

The gain comes from the narrower products and divisions. The exact overflow
check changes no instruction count by more than noise and replaces the
encoder's query.

Two ideas were measured and not adopted. Pushing the overflow tests through a
pair of constant choices fired four times in 190 tasks, since the ranges
already settle nearly all of them. Folding an order comparison with one
constant arm, `ite(err, -1, len) < 0` to `err or len < 0`, as equality does,
is correct but gained 0.1% on the mixed sample, and took netatalkFixed
(valid-memsafety) from 55 to over 238 G instructions, past the limit, and an
s3c-hwmon driver from 31 to 45.

Follow-up issues: none
