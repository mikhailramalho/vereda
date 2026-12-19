# Exact scalar property-directed reachability

The implementation adds an SMT PDR engine for unreach-call under
`--k-induction`. It reuses the walker's header havoc and guarded backedge
encoding, with a separate exact solver context. No division, multiplication or
floating-point abstractions from the induction driver enter this context.
`--no-pdr` selects the preceding induction path for comparisons and tests of
that engine's diagnostics.

## Transition system

`walker::scalarSystem` admits one top-level, innermost loop in main, integer
header phis, scalar SSA arithmetic, integer comparisons, selects, constant in-range
shifts, nondeterministic integer inputs, assumptions, abort and reach_error.
Acyclic scalar helpers are audited transitively. Zero-argument nondeterministic
builtins also accept old-style C declarations, represented as variadic LLVM
functions; arbitrary variadic calls remain refused. Residual memory, recursive
helpers, additional loops, unsupported operations and prefix values used as
persistent loop inputs are refused. Refusal discards the private extraction
context and preserves the existing verification path.

The walker records guarded initial arrivals before replacing header values
with fresh pre-state symbols. Their disjunction, conjoined with equalities
between those symbols and incoming phi operands, is initialization. Symbolic
initialization therefore retains correlations; it is not one sampled initial
state. The live-in audit includes direct backedge phi operands: a prefix value
used as a next state also needs persistent state and is refused. The arbitrary
iteration starts under true with empty prefix facts.
Pre/post state order is exactly header phi order. The backedge guard and
post-state expressions encode the transition. Loop-local nondeterministic
symbols are existential inputs to each query, independently chosen at each
transition in the reachability argument.

The ordinary transition walk continues down exits, so errors on those paths
are included, along with errors in the iteration and prefix. Prefix safety is also checked independently of the loop invariant, so an
unreachable loop cannot hide an earlier error behind an empty invariant. Extraction rejects emitted unwinding obligations and any change to the
term builder's global constraint epoch. The client supplies a fresh context.

## Frames and queries

The new `pdr` stage sits after `solver`. It uses solver query services and does
not consume LLVM instructions or call camada directly. `solver::PDRQueries`
constructs Boolean predicates for each state bit, at pre and post. A cube is a
vector of signed bit literals; a frame stores their negations as a set of
clauses. Frame zero is initialization, not a sampled cube. Later frames start
at true.

Blocking asks relative induction, F & !cube & T & cube'. A SAT predecessor
creates a lower-level obligation. UNSAT permits a learned clause, provided
initialization also excludes its cube. Generalization drops literals from the
end, retaining each deletion only after both queries return UNSAT. The clause
is inserted into every frame through its blocking level. Clause propagation
checks the same relative-induction obligation at the next frame. Sets provide
structural equality and duplicate elimination.

A frontier is made safe before appending the next frame. Each such PDR depth
is interleaved with the existing BMC base bound, after the existing induction
opportunity at that bound. This avoids spending a new
BMC bound for every clause or predecessor in a single frontier. No wall-clock
threshold selects a proof method or verdict. A solver UNKNOWN, failed model
read, or obligation intersecting initialization makes PDR inconclusive and
returns execution to existing induction. PDR never reports a counterexample.

Equal adjacent frames only nominate an invariant. The solver rebuilds and
rechecks initialization implies invariant, invariant and transition imply its
post-state form, and invariant excludes every error. All three answers must
be UNSAT. Every FALSE result still comes from the existing BMC trace/witness
path. Dump modes and parallel induction retain their existing paths.

## Validation

The extraction unit test checks initialization, a shared fresh input,
correlation preservation, arbitrary-state error reachability and errors on
loop exit. Refusal coverage includes residual memory, persistent prefix inputs
and nested loops. The PDR unit test compares the result against exhaustive
reachability for all 256 deterministic transition maps on a two-bit state,
checks rejected certificates and proves a nondeterministic register relation.

C regressions cover a masked correlated loop, correlated symbolic
initialization and an actual error reached through a scalar assertion helper.
Each is also compiled and executed natively with AddressSanitizer and
UndefinedBehaviorSanitizer. The native harness supplies defined verifier
builtins and finite input streams. Leak detection is disabled because it
requires ptrace in the execution sandbox; address and undefined-behavior
checks stay enabled. The unsafe case traps at reach_error.

The hardware sample uses 60 TSV rows: evenly spaced indices in hardware-row
order, with three slots replaced by the hardware report's named small-state
targets client_server, diagonal and vis_arrays_am2910_p2. The same source,
YAML property and data model are used before and after. Each run has a
120-second wall limit and an 8 GiB address-space limit; at most three verifier
processes run concurrently in a single three-worker paired controller. Per-task measurements,
regression results and the two ctest shard summaries are recorded in REPORT.md.
These shared-machine wall times are diagnostic, not controlled CPU benchmarks.

The completed 60-row sample recovered 8 TRUE answers, with zero wrong
verdicts. Main gave 60 TIMEOUT; the new build gave 52 TIMEOUT, 8 TRUE.
Recovered rows: cal15, cal22, cal6, client_server, diagonal, lup.4.prop1-back-serstep, resistance.1.prop3-back-serstep, vis_arrays_am2910_p2.
Both complete ctest inventories have no remaining failures: 8,754 passed and
126 existing FUTURE/KNOWNBUG skips, with no CORE skips. The exact requested
295-second commands needed completion chunks; two contention timeouts passed
in isolation. External witness validation and the full 296-row population
were not run.

Follow-up issues: none
