# Loop candidates from YAML correctness witnesses (#1099)

## What changed

Run `vereda.py --k-induction --invariant-witness claims.yml` with a
single C or preprocessed C input. PyYAML reads the sequence of entries.
Only `invariant_set` entries with `loop_invariant` claims in
`c_expression` format contribute. A file basename, optional function
and one-based physical line and byte column select the loop keyword or
the start of its condition. The default output witness is suppressed
when it would overwrite the input.

The reusable splice takes the original bytes, clang's JSON syntax tree
and the claims. Clang supplies the condition range, including the scope
of a for initializer. Inside that range the copy evaluates
`(__vereda_marker((expr)), (cond))`. Several claims at the same position
get separate calls. The parameter is C `_Bool`, so clang handles conversions,
including a nonzero integer whose low bit is zero.

Running the modified program would let an assignment in a claim hide a
failure. Even an apparently pure expression could introduce undefined
behaviour or a sanitizer check. Instead the driver keeps the original
module for all verification and loads the marked module separately.
Promotion and CFG simplification expose scalar operands and turn simple
short-circuit diamonds into selects. The importer takes only integer
expressions over constants, header phis, available dominating values,
arguments and simple integer global loads. It looks up named functions,
blocks and typed SSA inputs in the original module. A missing match drops
the proposal. A different binding would still have to pass both checks
over the original program. This correspondence alone cannot validate a
witness for section 7.5.

On each header arrival the walker reads the original operands under that
arrival's facts and evaluates the expression with temporary encoder
bindings. It restores those bindings before proceeding. No control flow,
store or call from the copy runs in the verified program. The existing
hook checks entry and preservation, drops refuted claims and retries.
The imported expression is never emitted as an independently validated
source invariant.

## Sample

Compared main d7e67cdc8 and this change with and without import on all
ten loop-invariants tasks and infeasible-control-flow/conflict_branch4.
Used ILP32, unreach-call, `--k-induction --max-k-step 12` throughout.
The explicit bound makes UNKNOWN a reproducible outcome. Checked
answers against the task YAML.

| Tasks | Main and plain build | With available claims |
| --- | --- | --- |
| const, eq1, conflict_branch4 | 3 successful | 3 successful |
| linear-inequality-inv-a, linear-inequality-inv-c | 2 unknown | 2 successful |
| linear-inequality-inv-b | 1 failed | 1 failed |
| bin-suffix-5, eq2, even, mod4, odd | 5 successful | 5 successful, no claims |

The generator distributions were unavailable offline. For the named
three I replayed the expressions recorded in the December 7 survey,
grouped by task. These include CPAchecker's const and eq1 equalities,
Ultimate's three expressions and Goblint's reported scalar equalities
for const and conflict_branch4. The survey does not give CPAchecker's
full disjunction or Goblint's exact counter bounds. Of nine submitted
expressions eight mapped, with the global SIZE already promoted away.
All three tasks already have native candidates on main. The observed
gain from the replay is zero.

For a and c the bundled SV-Benchmarks handcrafted second witnesses
bound the sum by i times the largest addend and bound i and n. Both
give proofs at bound one. Their first witnesses, respectively zero and
`i < n`, are refuted and both tasks stay UNKNOWN. The net gain of two
proofs across eleven tasks comes entirely from handcrafted witnesses.
No definitive answer changed or was lost. This sample cannot estimate
the coverage of fresh generator runs across ReachSafety-Loops.

The regression twins check a masked recurrence every fifth iteration.
The safe case changes from UNKNOWN at bound four to a proof at one on
both widths. Changing the addend from eight to nine refutes preservation
and exposes the original error at i equal to two. An assignment in a
separate witness claim cannot reset x in the program.

Follow-up issues: Generate fresh tool witnesses for the wider loop suite, support predicates that remain control flow or lose their named operands, and establish exact source correspondence for witness validation.
