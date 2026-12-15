# What the three empty induction witnesses need (#1819)

This investigates the three remaining examples from the
[erased-state survey for #1781](2026-12-12-erased-witness-state.md), as part
of #1181. The missing ingredients are source bindings and validator loop
semantics, rather than a stronger Vereda program proof. Adding a valid
predicate does not, by itself, make the surveyed validator configuration
conclusive. This change therefore contains obligation regressions and a
design; it does not change verification or witness production.

## Reproduction and the required predicates

Use ESBMC 8.8.0, each input's data model, and these options:

```text
--validate-correctness-witness --witness INPUT.yml
--enable-unreachability-intrinsic --no-standard-checks --multi-property
--k-induction --max-k-step 10
```

Read every property result, not the process status: ESBMC returns zero for
UNKNOWN. The nested fixture calls __VERIFIER_error directly; the validator
reports those two original error checks, whereas the output fixtures report
reach_error. Preserve these checks when reproducing the survey rather than
counting only a banner or treating an empty unreach-call witness as evidence
for additional assertion properties. Replace only the content of a copy of the empty witness, retaining
its task metadata and updating its data model for each width. Locations
below refer to the original regression sources.

| Input | Location and valid predicate | Why it is needed |
| --- | --- | --- |
| kinduction_puts_safe | count, while at line 14: `i <= 100u` | The exit guard supplies `i >= 100u`; the bound makes the returned value exactly 100. |
| kinduction_fputs_safe | count, while at line 14: `i <= 100u` | The same argument, independently of the selected string. |
| kinduction_nested_bounded_safe | main, while at line 10: `outer <= 300u && value % 2u == 0u` | The bound proves the final outer count; parity proves the check after the two inner increments. |

For either output example, initiation is `0 <= 100`. Preservation follows
from `i < 100`, `i <= 100` and an unsigned increment in {0,1}; the sum
cannot exceed 100 or wrap. Nontermination from repeated zero increments
is admissible: this is a safety property, not a termination proof.

For the nested example, an exact inner transition increments value twice.
Alternatively an inner inductive abstraction needs `j <= 2u` and
`(value - j) % 2u == 0u`. Initially j is zero and value is even. Increasing
both by one preserves the modular difference at the original 32-bit width,
including wraparound. On exit j is exactly two, hence value is even. Value
itself is odd at the intermediate inner visit, so asserting its parity at
every inner header is wrong.

An inner predicate mentioning j is not a legal annotation before the
original `for (unsigned j = 0; ...)` keyword: j is not in scope there.
The validator rejects such a witness at parsing. Either validate the inner
loop's exact bounded transition, or support a precisely defined annotation
point after the initializer. Hoisting a declaration in an experimental
copy is not a solution for the original task.

## Why valid supplied witnesses still give UNKNOWN

At both ILP32 and LP64, all three empty witnesses reproduce UNKNOWN.
For puts and fputs, supplying `i <= 100u` passes both invariant obligations
but leaves reach_error UNKNOWN. The invalid tightening `i < 100u` passes
initiation and fails preservation, so the validator is actually checking
the supplied predicate.

The nested outer conjunction also leaves the body error checks UNKNOWN.
The deliberately odd outer predicate fails initiation. These experiments
must not be counted as successful witness validations merely because some
invariant obligations pass.

The available validator's `process_goto_program.cpp` unconditionally calls
`goto_loop_invariant_combined` for correctness-witness validation. That
transform's k-induction hint is assumed inside the while/for guard, at the
beginning of the body (`goto_loop_invariant.cpp`). An arbitrary header
state taking the exit immediately receives no such bound. Consequently the
post-call assertion in the output cases still has an abstract failing exit
with i greater than 100. Even adding `--loop-invariant-check` does not
select an alternative witness-validation schema: the combined transform
has already consumed the annotations. Running that combination without
k-induction also exposes ordinary unwinding failures; it is not a remedy.

For a separate diagnostic, insert the same predicate directly into a source
copy using the validator's invariant intrinsic and run standalone
`--loop-invariant-check --unwind 10`, without correctness-witness validation.
The output cases then pass all properties: 3/3 for puts and 4/4 for fputs,
including fputs's library strlen unwinding check. Keep the ordinary checks
and the standalone mode's default vacuity check. This establishes that the
bounds suffice for a sound loop-exit schema; it does not establish that the
original YAML validates.

A second diagnostic concerns nested annotation ownership. In standalone
mode the outer-only annotation is also discovered for the inner for loop
by the backwards annotation search. Its parity conjunct then fails the
inner preservation check. In a source copy, placing an initialized local
assignment before the inner loop stops that search from crossing into the
outer annotation. Standalone checking then discharges the outer conjunction
and both original error calls, 4/4 properties. Adding an explicit true
inner invariant instead avoids the duplicated predicate but abstracts away
the value/j relation and gives UNKNOWN. These are diagnostic source changes,
not edits to the regression input or weakening of its property.

## Producer requirements and design

The prepared output examples have an integer header phi named storemerge,
followed by a store of that phi into the global i. Incoming stores have been
sunk to the header. Before this store the memory cell can hold the previous
iteration's value, rather than the source i at the while keyword.
`witnessInputs` correctly declines that stale cell. The phi lacks a source
debug binding, so the existing source renderer cannot emit its checked bound.
Do not remove the stale-cell exclusion or infer a binding solely from a
store's presence in the header: an actual source assignment in a condition
could have the same IR shape.

The nested value global is promoted into registers by `promoteEntryGlobals`.
Its synthesized local debug records describe explicit updates, but do not
provide the initializer and header phi bindings needed to name value at the
outer keyword. The existing j bound and value/j recurrence prove the
program, but cannot directly be rendered at the original for keyword.
Moreover witness-only replay is currently restricted to an empty original
candidate list; this example already has inner candidates. Fixing naming
alone would therefore be insufficient.

The smallest useful producer design is to retain exact source bindings
before store sinking and promotion erase them. Carry stable declaration and
loop identities across rewrites, not raw pointers into discarded IR or a
line-number match alone. Give promoted cells complete
debug declarations, initial values and join bindings. For a nonescaping
private global with a single nonrecursive writer, a temporary SSA mirror
can describe the source value through every store and merge while leaving
the actual memory accesses intact. Require all writers and call effects to
be accounted for; otherwise decline. Record the original declaration
identity, width and scope, not merely the spelling of the variable. Track
partially retained bits as the current witness renderer already does.
Erase temporary storage by promotion; never introduce a mirror equality as
an assumption about the program.

Use surviving loop guards, updates and phi chains to propose the output
bound and nested outer bound/parity. Discharge entry and preservation in
the existing candidate replay. Permit supplemental proposals even when
other candidates exist, but keep dependency evidence for every hypothesis,
including inner transitions and all call paths. A finite observed range or
an exit comparison supplies a proposal, not a proof. Export only after the
ordinary program proof and a feasible base visit, with an exact mapping to
the source loop and its initialized state.

The validator needs a selectable loop-exit invariant schema, applied once,
with initiation before assumptions, sound havoc of every modified object,
preservation on every backedge, and assumptions before every guard,
including zero-body exit visits. Bind injected annotations to the AST loop
that owns the YAML location; do not rediscover them by searching across an
enclosing loop. For the nested case, retain exact checked unwinding of the
bounded inner loop, or add an annotation point after its for initializer
and check the counter/value relation there. These changes belong to the
validator as well as to witness production; there is no local verifier
check that can safely be dropped to make the current validator accept.

## Regression obligations and validation

The new witness_validation_output_step safe/false pair checks the output
bound's preservation and exit over arbitrary states. The twin changes the
maximum increment from one to two; i=99 and step=1 refute preservation.
The witness_validation_nested_step pair checks the modular inner relation,
the j bound and the even exit. Its twin increments value twice while
incrementing j once, refuting preservation from value=j=0. All checks use
reach_error under the unreach-call property file and only VERIFIER builtins.
Both widths must give SUCCESSFUL for the safe obligations and FAILED for
the twins. These are independent obligation tests, not assertions that the
original empty witnesses now validate.

The paired sample uses the first RUN of each of the three named safe cases,
the puts/fputs FAILED twins, four existing nested negative variants, and the
four new obligation tests, at both widths: 26 task/data-model combinations.
Main and the rebuilt binary agree on all of them: ten SUCCESSFUL, eight
FAILED, and eight UNKNOWN. No answer is lost, and neither binary accepts a
negative case. The existing nested negatives remain UNKNOWN through bound
three, as their regression expectations permit.

The eighteen original-source YAML validator runs cover empty, valid and
invalid predicates for all three inputs at both widths. Empty and valid
witnesses remain UNKNOWN; all invalid predicates are rejected. The six
standalone diagnostic source runs pass at both widths, with 3/3, 4/4 and 4/4
properties for puts, fputs and the nested diagnostic respectively.

Both CTest index halves are complete after resuming interrupted batches:
6,283 passed, 225 skipped and no unresolved failures across 6,508 distinct
tests. All eight new regression runs pass. Existing FUTURE accumulator
queries reach the runner's normal timeout and remain skipped. REPORT.md
records exact summary lines and the resolved local launcher/timeout failures.

Native 64-bit ASan+UBSan runs return normally for the safe obligations and
reach the error stub for their twins. Native 32-bit sanitized execution
is blocked by this host's SIGSYS policy; the same binaries can be checked
under i386 emulation, which is reported separately from native execution.

Follow-up issues: checked source bindings for sunk global stores and promoted global header phis; supplemental witness replay with existing inner candidates; validator exit-edge invariant assumptions and exact annotation ownership; bounded inner transition validation or initialized for-counter annotation support.
