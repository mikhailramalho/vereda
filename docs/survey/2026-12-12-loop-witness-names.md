# Naming loop snapshots and checking caller residues

Issue #1173 follows the first checked loop witnesses and the subsequent
guarded-scalar exporter. Main already recognizes a single immutable debug
alias for an argument or dominating instruction. Two aliases for the same
argument made it reject both. A preheader load used to initialize a changing
counter often has no immutable alias at all.

## Source bindings

For a dominating SSA operand, try each plain dominating debug value independently.
Every assignment to the chosen variable must still name that exact SSA value.
Each alias must separately pass the type, visibility and shadow checks. A header
phi retains the original uniqueness requirement. A same-name local in a
different lexical block cannot hide the binding unless its scope contains the
annotation. Unknown or foreign scopes still block it, as do loop initializer
names that would be unavailable before the keyword.

For a simple direct load of an integer global, the fallback is the name of the
cell itself. A private cell used exclusively by simple loads has no writer.
Otherwise walk backwards from every predecessor of the header to the load.
Reject any potentially writing instruction encountered. This includes the
first trip from the load, paths through the body and every backedge. Dominance
ensures that a path from entry crosses the load. The check is conservative for
unrelated stores and calls. The same rule applies to guard and range operands.
The renderer still checks the cell's debug type and the visibility of its name.

A definition location alone cannot distinguish a prior extern from an invisible
late global. For single C translation units the frontend asks Clang for the AST
with the compilation arguments and records file-scope variables already declared
when a function definition begins. It excludes local declaration conflicts,
renamed symbols and names defined as macros in C preprocessing. This covers
included declarations as well as extern declarations preceding a later definition.
The optional temporary declaration list goes only to the verifier. Absent this
evidence the original definition-location rule applies. Multiple linked
translation units would need declaration evidence keyed by compilation unit.

## What the caller can prove

In the bounded callee example the caller tests the low bit after two increments.
Each individual increment changes parity. The caller header previously received
only the counter range. For every property the initial candidate pass now
proposes a residue when the loop takes the unsigned remainder of a direct
global load by a constant or masks its low bits. A mask of 2^k - 1 is
equivalent to unsigned remainder by 2^k. The proposed residue comes from
the initializer. An earlier store, a partial update, a call or wrap
can refute this conjecture. The existing entry and preservation checks decide
it on the actual memory state. The export still needs both checks, a successful
induction proof and a feasible base visit. There is no assumption about a
callee's trip count and no change to the property being verified.

## Results

The 2026-12-08 survey did not record its 36 filenames. To cover that cohort
we took all 43 C fixtures selected by name containing kinduction at revision
ccbdc5944 with a positive Proved by k-induction expectation. We used the
first RUN at the time of measurement and requested unreach-call witnesses.
The SV-Benchmarks set is the same first 20 stored induction proofs as in
that survey, with their task data models and maximum bound three. All 63
were induction TRUE with both d7e67cdc8 and the original implementation.
No answer was lost or reversed.

| Sample | Nonempty before | Nonempty after | Entries before | Entries after |
| --- | ---: | ---: | ---: | ---: |
| 43 regression proofs | 16 | 17 | 16 | 19 |
| 20 SV-Benchmarks proofs | 5 | 5 | 13 | 13 |

The three new entries came from kinduction_memory_safe,
kinduction_nested_bounded_callee_safe and the direct parity test in
kinduction_nested_counter_callee_safe. The latter case is now covered by
witness_counter_callee_safe. The #1157 regression now checks parity through
a parameter to retain its checked unrolling path.
All eleven locks tasks have no candidate to translate.
The setjmp candidate lacks a corresponding C loop. More names alone cannot
supply those witnesses.

ESBMC 8.8.0 with correctness validation, unreachability intrinsics, standard
checks disabled, all properties and induction through ten confirmed the new
memory witness and the argument/snapshot and disjoint-scope fixtures at both
fixture widths. For both original callee tasks it passed the caller invariant
base and step checks but returned UNKNOWN on program claims. On the new residue
fixture the invariant base passed and the step remained UNKNOWN. No validation
reported a failed claim. A complete nested proof would need a separately
checked inner transition connecting the entry snapshot, the inner counter and
the global, with an annotation point where the counter is visible. A for
initializer cannot be named before its own declaration.

The new safe and failing twins cover both data models under the unreach-call
property. The snapshot twin changes the multiplier after the loop. The residue
twin performs one increment. Both fail in the base case. Renderer tests also
insert stores on the entry path and the backedge independently at every
supported integer width and signedness.

Clang ASan and UBSan runs of both pairs and the disjoint-scope fixture
agreed at both widths.

Follow-up issues: #1726 (callee exit relations and inner loop counters), #1727 (declaration identity across linked units and aliasing).
