# Where the hardness timeouts spend their time (#1095)

Recorded 2026-12-07. Local measurements on cores 30-39, not the perf box; they
attribute time, they do not claim speedups.

After #1092, 10 of 200 sampled hardness tasks time out at 60 s with
`--property unreach-call --k-induction --max-k-step 3`. Three were taken
apart: `hardness_fillercode_filler_ps_ci_file-152` and
`hardness_operatoramount_amount500_file-{125,97}`.

Not all of them are slow steps. The two operatoramount500 tasks never reach
the step: they are stuck in the k = 1 base solve, after walks of about 0.02 s.
Only file-152 is a slow step: base walk 0.006 s, base solve 4.6 s, step walk
0.014 s, then the step solve passes 60 s. `--fp2bv` changes nothing.

The step formula is small. Dumped through k = 3 (dump-only runs take under a
second), the step at k = 1 is 2 to 3 times the base's size in SMT text (81 KB
against 35 KB for file-152). The havoc is already confined to what the loop
writes: of file-152's 40 written globals, 15 of them float or double, only two
survive as havoc arrays, a long and a float, read at constant indices (64
arbitrary bits). The step has about twice the base's floating-point symbols,
FP-to-bits bridges and divisions, as two iterations of arithmetic against one
would.

What makes it hard is signed division. A perf profile of Bitwuzla on the
dumped `step-k1.smt2` shows only SAT search (CaDiCaL propagation 25 %).
Ablations on that query, each cut at 20 s: replacing the havoc array reads by
fresh bytes, removing the FP bridges, or replacing `fp.div` by an
uninterpreted function all still time out. Replacing the eight 32-bit signed
divisions by one uninterpreted function of their operands gives UNSAT in
2.9 s. The function admits every interpretation, the exact one included, so
that UNSAT proves the original query UNSAT too.

So a sound speedup is an abstraction with refinement: solve with divisions as
uninterpreted functions, accept UNSAT, and fall back to the exact encoding
when the answer is SAT. It was not implemented here; it touches the solver
path and needs its own measurement on the box.

ESBMC (source at 58be545d64) havocs what `get_modified_loop_vars` finds, so
its step keeps no more initial values than Vereda's; no ESBMC run was timed.

What changed: the driver prints the step's walk and solve times and peak
memory, and `--k-induction` now works with `--dump-smt-only` and
`--dump-smt-too`. The base formulas keep their `formula-kN.smt2` names and the
steps are `step-kN.smt2`; a dump-only run walks both through the bounds and
claims no verdict. Tests: `kinduction_dump_{safe,false,only}`. The vereda
suite and the k-induction subset pass.

Follow-up issues: #1110 (division as an uninterpreted function with an
exact fallback), #1111 (the operatoramount500 base solves and the other seven
timeouts).
