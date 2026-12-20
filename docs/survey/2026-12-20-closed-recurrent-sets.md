# Closed recurrent sets over machine integers

An exact lasso is insufficient for a 32-bit unsigned counter incremented by two
while waiting to equal an odd input: its first repeated state is billions of
iterations away. A closed recurrent set gives a finite certificate even across
wraparound. Linear growth over mathematical integers alone would be unsound.

The scalar domain uses the continuing path condition, low-bit zero and nonzero predicates,
pairwise parity disequalities, invariant integer and Boolean input predicates, and counter/target
separation at constants used by
the loop. Each candidate is independently checked for closure under the exact
bit-vector update. SAT and UNKNOWN closure queries discard the candidate. The
existing checked reachable walk supplies the nonempty intersection with the
candidate set; only its SAT nontermination claim changes the verdict.
The entry function must carry the fully audited recurrent-register marker.
An unchecked walk may collect equality hints for a later checked search, but
may never certify a set: stripping signed-overflow flags on that diagnostic copy
would otherwise turn an odd signed counter into a spurious wrapping run.
The driver starts the existing checked search before requiring an exact-state
hint, so a safe widened signed prefix can reach a set certificate without
waiting for a billions-of-iterations lasso.

The first domain accepts a total scalar transition back to its header, including
select expressions and simple scalar diamonds whose phis become simultaneous
selects. It refuses memory, calls other than canonical input declarations, other
internal joins, nested loops, undefined operands, and poison-generating flags.
A narrow original-IR audit exception admits Clang Boolean spill metadata only
for unescaped byte slots whose every store is zero, one, or a zero extension of
a defined i1 value. The ordinary initialization and lifetime audits still apply.
Other promises remain refused.
The existing whole-prefix
recurrent audit and memory bounds requirements remain mandatory. No signed
overflow freedom, fairness, or controllable-choice assumption is introduced.
Nondeterministic inputs in the prefix remain existential choices for one run.
For canonical body input declarations, fresh frozen parameters describe constant
input strategies, one per call site. The reachability query chooses their values;
closure is universal over every augmented state admitted by G. Fixing the chosen
parameters gives a nonempty closed set of program states and one allowed infinite
input sequence. Program-defined functions are never treated as input declarations.
Declarations with additional return promises, operand bundles, incompatible ABI,
or nonreturning attributes are refused. Nonconstant input strategies are outside
this small domain.
An input-dependent step can therefore be restricted to an invariant subset of
inputs, but its update is checked exactly for every state in the chosen set.

For a frozen input tuple u and machine state h, the closure obligation is
UNSAT(G(h,u) AND NOT G(F(h,u),u)); reachability is SAT(R(h,u) AND G(h,u)).
G contains the continuing guards and F is total on this supported scalar path.

Closure roots are fresh and disjoint from the prefix and program state. The
closure query shares the reachable walk solver but never constrains those roots
globally. A subsequent satisfiable reachability claim proves the shared prefix
constraints consistent; their independence therefore makes the UNSAT closure
answer valid for every valuation of the fresh roots. Simultaneous substitution
uses temporary symbols to handle exchanging phis correctly.

The ESBMC references emphasize reachable certificates and refusing unsupported
state. Its current recurrent-set entry point specializes in input-driven state
machines; that concrete-cycle specialization is already represented by Vereda's
cycle input search. This change adds symbolic closed sets instead.

Follow-up issues: extend the recurrent-set domain to pointer and heap state.
