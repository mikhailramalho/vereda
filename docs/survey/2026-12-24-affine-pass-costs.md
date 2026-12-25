# Costs in the affine and octagon passes

A code audit named four places in these passes as slow. Timers inside the
binary and user-space instruction counts put each below what a change is
worth. Only a cleanup of `Hull::arithmetic` is adopted: it no longer repeats
the operand checks of `affineOperation`, and products and shifts share one
scaling loop.

## Not adopted

**Callee summaries in the octagon pass.** `Engine::apply` visits every
tracked value for each output, although only an input's neighbours can
carry a relation. Visiting the neighbours alone gives the same rows. Over
79 tasks, chosen mostly for their long octagon and affine analyses, `apply` took 0.3 s of 281 s of octagon analysis. In an earlier
part of the same sample the worst task spent 0.47 s of 17.4 s there. With
the change that task's octagon analysis went from 42.0 to 40.2 billion
instructions, 1.7% of the run up to that point. The change adds eight lines.

**Region hints and affine equality comparison.** Finding the constant
stores of earlier loops took at most 3.1 ms in a run, and all calls to
`sameAffineEquality` together at most 0.3 ms. A memo for the first or a
sorted normal form for the second would add code for no visible gain.

**Passing on only the new rows of a block.** A transfer is a linear map
plus fixed directions, and the join at a select is the sum of two such
maps. So the image of a sum of spans is the sum of the images, and a block
visited again need only pass on the rows it gained. A full pass run beside
this one found the same span after every join on 62 tasks with affine
hulls. But most blocks are visited once: over those tasks a full pass
transfers 13.9 million rows, the reduced one 13.5 million. The first form
passed on each row as inserted and was slower where all rows are new. The
second starts such a block from its reduced basis. Billions of instructions
in the affine analysis, means of two runs (four for the full pass):

| Task | Full pass | Rows as inserted | Reduced basis first |
|---|---:|---:|---:|
| btor2c-lazyMod.cal204 | 83 | 93 | 84 |
| btor2c-eagerMod.shift_register_top_w32_d64_e0 | 2.5 | 3.1 | 2.7 |
| btor2c-lazyMod.sdlx | 9.0 | 5.6 | 4.3 |

The counts vary by up to two billion between runs. The two tasks
that motivated the change do not gain, and `sdlx` stays unsolved.

## Checks of the cleanup

On 150 tasks that finish in under 8 s, 137 of them running the
affine analysis, the candidate and affine log lines (2,507) and the verdicts
equal those of the base. The formulas of 73 programs from the test suite and
sv-benchmarks at bound 3 are identical.

Follow-up issues: none
