# Forced exits through another register's update

Part of #2247. A counter adding an odd constant modulo its width visits
every residue if the loop runs forever. The value before and the value
after the addition each have this property. Fix either value at one
residue and leave the others arbitrary. If the computed range of the
tested expression cannot satisfy the continuation comparison, this
contradicts an infinite run.

A header PHI receives its latch operand on every back edge. The same
argument therefore applies to the expression computing that operand,
with the forced exit at the following header. This covers a register
updated by AND with a counter that will reach zero, or by OR with one
that will reach all ones. Casts remain part of the known-bits transfer.
The right operand of the comparison always keeps its independent range.
The proof needs no monotonicity of the tested register. An even stride
or an optional update lacks the full-orbit guarantee.

## Comparison with VeriPick

Vereda run 51510907550 and VeriPick SV-COMP 27 share 2,634 termination
tasks. VeriPick alone solved 141 (87 TRUE and 54 FALSE), while Vereda
alone solved 70 (50 TRUE and 20 FALSE). Vereda's 141 misses include
122 timeouts, 12 memory failures and seven UNKNOWN results.

Compare c71ff8d3f with this change on those 211 tasks. Use release
builds with LLVM 23.1.6, SV-Benchmarks eb5dbd4c217, vereda-wrapper.py
--incremental-bmc --k-induction, termination.prp and the nightly data
model, with individual witnesses. Eight workers shared the machine.
The local sweep capped wall time at five seconds including compilation
and address space at 2,400 MiB.

Only termination-bwb/and-01 and and-assume changed, from timeout
to TRUE in 0.42 and 0.47 s. Both were also nightly timeouts after
more than 3,000 rounds. On both builds the Vereda-only set retained
47 proofs and 20 nontermination counterexamples. Three timed out on
both. Retrying these at 60 seconds proved arc-rimi on both builds.
The mdc800 and six-node overflow PALS cases still timed out on both.
The sweep cannot substitute for a full nightly score.

Both new positive controls changed from UNKNOWN to TRUE at bound one
for ILP32 and LP64. Both negative controls reported FALSE_TERMINATION
at both widths. Of 982 vereda/termination_ regression runs, 923 passed
and 59 had their expected FUTURE skips.

Follow-up issues: #2247
