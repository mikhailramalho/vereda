# Finite loop states for unreach-call

Issue #2248 reports guarded integer machines whose joint state disappears
when each variable is widened separately. The new proof tries a finite
disjunction at each DFS back-edge target during sequential incremental
k-induction with default bounds. It runs after the cheaper scalar proof.
An explicit unwinding or step limit keeps the usual diagnostics.

## Closure

The entry disjunct has the initial scalar values. An absent value allows
any bit pattern. A fresh integer input can be copied with a modular
offset, so equality of two copies is decidable even across calls. Reusing
a nondeterministic site first drops every old copy of its symbol, including
copies in suspended callers. Equality edges narrow the input register
itself. A comparison of a loaded snapshot never narrows memory.

Each location keeps the globals, incoming phis, other dominating locals
and the saved callers with their return sites. Phis read all incoming
operands before assigning their results. Each unknown branch visits both
edges and each unknown switch includes its default. An identical header
state already has its successors scheduled. A completed traversal therefore
checks initiation and inductiveness directly. It proves safety only if no
path reaches the target. It does not emit the disjunction as a source
witness invariant.

The pass requires at least two mutable integer globals and a fresh
integer input source. Memory operations must be simple whole-object
accesses to integer globals with definitive initializers. Indirect calls,
unsupported effects, a possible error, or exceeding a resource limit all
leave the ordinary verifier in charge. The search limits are 4,096
disjuncts, 500,000 saved facts, one million copied entries, 2,048 pending
states, 128 switch cases per unresolved switch, 32 saved callers and 50
million instruction visits. These bound analysis effort only.

## Measurements

With LLVM 23.1.6 on 7e6c213bb plus this patch I ran vereda.py with
`-m32 --property-file ../properties/unreach-call.prp --k-induction` and
a witness path per task. The 60 second limit includes compilation. Each
row is one measurement. I ran the five inputs concurrently and repeated
Problem05_label06 separately after a missing temporary .decls file during
compilation. All rows agree with the task YAML.

| Task | Verdict | Wall seconds | Verifier seconds |
| --- | --- | ---: | ---: |
| eca-rers2012/Problem03_label34 | TRUE | 1.60 | 0.101 |
| eca-rers2012/Problem03_label59 | TRUE | 1.60 | 0.104 |
| eca-rers2012/Problem05_label06 | TRUE | 12.11 | 2.054 |
| combinations/Problem05_label42+token_ring.01.cil-1 | TRUE | 12.11 | 2.377 |
| eca-rers2012/Problem03_label09 | FALSE_REACH | 35.14 | 33.687 |

All four proofs used the new closure. The last input reached the error
during the ordinary base walk. This sample measures the named cases and
two controls. It does not estimate the number of gains across the suites.

Follow-up issues: none
