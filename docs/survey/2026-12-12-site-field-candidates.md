# Allocation-site field candidates: proof boundary (#1100, part of #35)

The first target needs a different heap mechanism before a constant
field candidate can prove it. This investigation stops at that boundary, as
required by the task's scope rule. No verifier code or regression expectation
is changed. In particular, no allocation-site assertion is assumed without
checking its initiation and preservation.

## Why retained generations do not yet admit this target

Commit 615708401 (#1671) admits one unnested entry-function loop when an
audit of the entire function, including the suffix, bounds observable old
allocations. There are R representatives per allocation size, where R counts
pointer header phis and fixed global pointer slots. A pointer load from a
heap field is expressly forbidden: following historical links could expose
arbitrarily many more identities than R. Heap writes must use the allocation
call itself as their base and be dominated by its successful null check.
An entry allocation cannot be written by the loop or its suffix. These are
proof premises, not merely missing precision in havoc.

`list-properties/simple-2.i` has two loops. Its construction loop writes
`p->h` and `p->n` through a retained pointer. Its traversal loop loads
`p->n`. The heap audit first refuses the multiple-loop shape. Relaxing that
test alone would still encounter the retained writes and historical link
loads. The general pointer recurrence handling can follow a finite closure
of already known concrete links, but that does not describe the unbounded
list produced by the construction loop's arbitrary iteration.

There is a second, independent obstacle. The proposed unconditional site
fact is false at the construction header. The allocation at line 532 creates
the first node without initializing `h`. In the loop, line 537 initializes
the current node, line 538 allocates its successor, and lines 540–541 link
and advance to that successor. On the backedge the newest node's `h` is
still uninitialized. Line 543 initializes the final node after construction
ends. In particular, even objects from the loop allocation site do not all
have `h == 1` at that header. An entry/backedge check must reject this
candidate: `(S = line 538, o = 0, w = 4, v = 1)` on both x86 target widths.
The first allocation is a different site and also needs coverage
before traversal can use the fact.

Eva's field fact at the checking phase therefore cannot be treated as an
unconditional invariant at the construction header. A proof needs a phase
boundary and either an exception for the unfinished tail, a predicate for
completed nodes, or another equivalent inductive relation. Proving a
modified program that initializes each new node immediately would not prove
the program.

The conditional form worth checking is: for every live object from S,
`object == tail || (initialized[o,o+w) && field[o,o+w) == v)`. Here `tail`
is a distinguished pointer root, and equality compares the shared object
identity, not a source variable name or a numeric address. All aliases of
the tail receive the same exception. The exception must move to the new
allocation only after the old tail has been initialized. On construction
exit, the final store discharges the remaining exception. Both the entry
allocation site and the loop allocation site need this relation.

This conditional predicate can avoid the false unconditional backedge claim;
it does not license a retained-pointer store or historical-link load that
the audit has refused. Whether any measured task can use it inside the
existing representative abstraction is decided from the current-main census
below.

A proof of `simple-2` needs a heap abstraction closed under the traversal's
`p->n` loads: each load must preserve consistent identity, aliasing, site,
bytes and lifetime even when it exposes another historical node. The R-root
bound alone does not provide that closure. Construction must establish the
conditional field predicate at both allocation sites and preserve it through
writes via `p`; the exit store must remove the tail exception. A checked
transfer between the construction and traversal loops must then make the
unconditional field fact available at every node the traversal can read.
Unreach-call does not require a termination or list-length proof.

## Proposed exact candidate contract

Use `(header, allocation-call identity S, byte offset o, byte width w,
constant bitvector v, optional tail root)`. The call is an identity in
prepared LLVM IR, not an object number, allocation size, source line alone,
or a pointer SSA name.
Debug locations serve diagnostics and import mapping; ambiguous imported
locations must be refused. Width comes from the initializing integer store
and the data layout, with target endianness determining its bytes. Require
constant nonnegative offsets, nonzero byte widths, and a range entirely
inside each successful allocation. Refuse unsupported accesses and ranges.

At the specified header the claim is that every existing live object
allocated by S has the specified initialized bytes in `[o, o+w)`. An
all-objects variant including dead objects would be a distinct claim; it
cannot license a load or resurrect an object. Keep allocation success,
liveness, extent, initialization and pointer provenance separate. In
particular, the claim never implies that an arbitrary pointer is non-null
or safe to dereference.

For the conditional variant, the tail root names a pointer header phi or
fixed global pointer cell available at that header. Exempt only the object whose
identity equals that root's object identity. No exception is inferred from
the allocation size or from separate aliases. Check the root's identity and
the conditional claim on entry and on every backedge, including when the
root changes; a null root exempts no allocated object. An unavailable root
or unknown correspondence is grounds for refusal. Omitting the root gives
the unconditional claim above.

For one concrete object, the byte restriction can be expressed without a
solver quantifier as equality to a lambda which overwrites just that range
with the constant's bytes and leaves all other bytes unchanged. For this
fixed-width field, a conjunction of the w byte equalities is simpler.
Neither expression quantifies over all allocations at S.

A checked site summary needs all of the following:

1. Check initiation for every object at the first header, under the actual
   incoming guards, before installing any hypothesis. Finite entry objects
   can be enumerated. An unbounded heap from an earlier loop requires an
   independently established summary of that loop; enumerating the bounded
   base case is insufficient.
2. In the arbitrary header state, assume the checked field only for objects
   whose allocation-site tag equals S. Historical representatives must
   preserve arbitrary site membership and alias partitions. The current
   pool groups objects by size, so assigning the same field to every
   representative of that size would incorrectly mix distinct sites.
3. Walk an iteration under that hypothesis and check the claim on every
   backedge. Successful allocations inside the iteration start with their
   ordinary malloc/calloc bytes, without the candidate. Check their
   initialization by the backedge; an assumption on fresh malloc bytes
   would hide a missing or incorrect store. Allocation failure creates no
   object and grants no non-null assumption.
4. Check every store or memory-writing operation that may overlap the field,
   including writes through aliases and callees. For a known finite set of
   possible targets, check guarded byte preservation for every possible
   target at S, with the ordinary byte-store semantics for partial writes.
   Disjoint writes need no field check. Refuse an unknown target or an
   unaccounted writer. A syntactically different pointer is not evidence of
   disjointness. Checks must include pre-step objects and newly allocated
   objects, not just the latter.
5. Check exits and carry the resulting state into the suffix. A suffix store
   must update the bytes and invalidate or recheck the summary before a
   later read. Never assume the field again at every load. A candidate that
   fails initiation or preservation is dropped and the dependent formula
   rebuilt, as with scalar candidates. An unknown check cannot certify it.
   A refused audit leaves induction
   unavailable rather than discarding a possible execution.

Under the existing finite-observation audit, these are finite byte formulas
and event checks: there is no need for a quantifier in the solver. Outside
that audit, visiting a finite set of representatives is not itself a proof
about the unbounded heap. Extending the audit to historical link traversal
needs its own simulation argument, with consistent shared identities,
bytes, site membership and lifetime across successive loads. Replacing all
objects of a site by one concrete object is unsound for aliases and writes.

The first candidate source should be an in-tree scan of constant integer
stores through constant offsets from direct allocation calls, using the
prepared IR identities. It proposes a claim, never certifies it. This needs
no external exporter and gives exact widths and offsets for the restricted
shape. It would not find the required construction invariant in `simple-2`:
its initializing store is through the previous node's phi rather than the
new allocation. Eva remains a potential later source once an exporter can
identify both the program point and the allocation-site predicate. The
earlier invariant-generator survey found no usable heap-fact exporter.

## Current-main baseline and audit classification

This census uses current main `d7e67cdc8`, including #1671, with Clang 23
through the front end. The sample is the same 83 TRUE
unreach-call YAMLs from `list-properties`, `list-simple`,
`list-ext-properties`, `list-ext2-properties`, `list-ext3-properties`,
`heap-manipulation` and `forester-heap`. All specify ILP32. Each run uses
the YAML input, `-m32`, its unreach-call property, incremental BMC and
sequential k-induction. The property-file defaults are unlimited bounds
and k-step 2. Runs have a 60-second KILL deadline including compilation,
two workers on ten cores. Some runs overlapped diagnostic-build
compilation; wall times are local guides.

| Family | Tasks | SUCCESSFUL | Timeout |
|---|---:|---:|---:|
| list-properties | 7 | 1 | 6 |
| list-simple | 40 | 40 | 0 |
| list-ext-properties | 0 | 0 | 0 |
| list-ext2-properties | 3 | 0 | 3 |
| list-ext3-properties | 6 | 3 | 3 |
| heap-manipulation | 6 | 0 | 6 |
| forester-heap | 21 | 0 | 21 |

Current main gives **44 SUCCESSFUL and 39 timeouts**, with no FAILED, UNKNOWN
or errors. **Zero runs report an inconclusive step; 70 report a refused
step; 13 report no step diagnostic before a BMC proof.** All 70 refused
steps stay unavailable; none reports a later inconclusive or held step.
The top-level messages are malloc refusal with the generic heap-audit
suffix in 69 runs, and recursion in one. A step refusal also occurs in
31 eventual proofs, so it is not interchangeable with an unanswered task.
The 44 proofs take 7.610 seconds altogether.

### The actual audit reasons

To resolve the generic suffix, a temporary diagnostic build adds logging
at the existing audit return branches, including loop counts and rejected
instructions. The audit and IR preparation match current main; the
tree differs elsewhere, so this build gives no comparative verdicts.
The probes use the same 83 inputs, with base and step capped at one,
a 60-second deadline and at most two verifier processes on ten cores.
The table below classifies only refusals observed in the full baseline.
The diagnostic source edits were removed and the normal binary rebuilt.

| First audit failure or driver refusal | Runs | BMC proofs | Timeouts |
|---|---:|---:|---:|
| Entry function has multiple outer loops; audit requires exactly one | 49 | 13 | 36 |
| Entry function has no loop; allocation loop is in a callee | 1 | 0 | 1 |
| Address-taken local pointer slot (`alloca ptr`) | 18 | 18 | 0 |
| Non-prototype nondeterministic call rejected as lacking a direct Function | 1 | 0 | 1 |
| Recursion (driver refusal) | 1 | 0 | 1 |

The 50 loop-count failures are 19 with two outer loops, 19 with three,
three with four, four with five, three with six, one with seven, and one
with zero. The 18 local-slot refusals are all `list-simple` proofs; these
slots are outside the audit's allowed fixed global pointer slots.

The call case is `list-ext3-properties/sll_length_check-2`. Its prepared IR
declares `__VERIFIER_nondet_int(...)` but calls it with the non-variadic
type `i32 ()`. LLVM's `getCalledFunction()` requires matching function
types and returns null. That is the first audit failure, not an unknown
aliasing store or field havoc. This task's nodes contain only a `next`
pointer; the property compares list length to a scalar count. Fixing this
call recognition alone would still leave callee heap construction and
traversal outside the audit. `heap-manipulation/tree-3` is the zero-entry-loop
case; `heap-manipulation/dll_of_dll-1` is the recursion case.

### Heap-field relevance and implementation decision

There are **zero inconclusive cases to classify as heap-field havoc**.
No unanswered task reaches an available step over #1671's representative
heap: 37 timeouts fail the entry-loop shape requirement, one is the
list-length/callee case above, and one is recursive. The 13 runs without
step diagnostics are already BMC proofs. A site-field candidate added
after the unchanged audit cannot address any sampled unanswered case.

The conditional tail predicate proposed above is a valid shape to attempt
checking, but it does not repair any of these audit failures. In particular,
`simple-2` first fails with two outer loops, before historical bytes are
havocked. Even after admitting that shape, its retained-pointer stores and
historical link loads need the additional checked heap support described
above. Therefore no candidate implementation or new candidate tests are
added. This stops at the mechanism boundary set for this work; it does
not reject the conditional predicate merely because the unconditional
field claim fails at the construction header.

### Validation

The restored normal verifier builds successfully. The unchanged tree's
previously completed CTest halves remain the applicable regression results:

```text
100% tests passed, 0 tests failed out of 2650
Total Test time (real) = 187.32 sec
100% tests passed, 0 tests failed out of 2650
Total Test time (real) = 191.92 sec
```

Each half has four skips. The heap push safe/FAILED pair and historical-link
refusal test pass at both widths. The future heap-list proof remains
skipped. There are no new C tests or changed regression expectations.

## Complete current-main ledger

`Ln` means the entry function has n outer loops instead of exactly one;
`A` is a local pointer alloca; `C` is the non-prototype nondeterministic
call; `R` is recursion. A dash means the full baseline reports no step
diagnostic. These are the first failures, not an assertion that later
checks would pass. All tasks use the YAML's ILP32 model.

| Task | Current main | Seconds | First refusal |
|---|---|---:|---|
| list-properties/alternating_list-1.yml | TIMEOUT | 60.008 | L3 |
| list-properties/list-1.yml | TIMEOUT | 60.005 | L4 |
| list-properties/list_flag-2.yml | TIMEOUT | 60.004 | L3 |
| list-properties/list_search-2.yml | SUCCESSFUL | 0.234 | — |
| list-properties/simple-2.yml | TIMEOUT | 60.004 | L2 |
| list-properties/simple_built_from_end.yml | TIMEOUT | 60.004 | L2 |
| list-properties/splice-2.yml | TIMEOUT | 60.004 | L4 |
| list-simple/dll2c_append_equal.yml | SUCCESSFUL | 0.331 | — |
| list-simple/dll2c_append_unequal.yml | SUCCESSFUL | 0.167 | — |
| list-simple/dll2c_insert_equal.yml | SUCCESSFUL | 0.170 | — |
| list-simple/dll2c_insert_unequal.yml | SUCCESSFUL | 0.171 | — |
| list-simple/dll2c_prepend_equal.yml | SUCCESSFUL | 0.165 | — |
| list-simple/dll2c_prepend_unequal.yml | SUCCESSFUL | 0.167 | — |
| list-simple/dll2c_remove_all.yml | SUCCESSFUL | 0.169 | A |
| list-simple/dll2c_remove_all_reverse.yml | SUCCESSFUL | 0.172 | A |
| list-simple/dll2c_update_all.yml | SUCCESSFUL | 0.171 | L2 |
| list-simple/dll2c_update_all_reverse.yml | SUCCESSFUL | 0.173 | L2 |
| list-simple/dll2n_append_equal.yml | SUCCESSFUL | 0.167 | A |
| list-simple/dll2n_append_unequal.yml | SUCCESSFUL | 0.165 | A |
| list-simple/dll2n_insert_equal.yml | SUCCESSFUL | 0.172 | A |
| list-simple/dll2n_insert_unequal.yml | SUCCESSFUL | 0.171 | L2 |
| list-simple/dll2n_prepend_equal.yml | SUCCESSFUL | 0.163 | A |
| list-simple/dll2n_prepend_unequal.yml | SUCCESSFUL | 0.167 | A |
| list-simple/dll2n_remove_all.yml | SUCCESSFUL | 0.182 | A |
| list-simple/dll2n_remove_all_reverse.yml | SUCCESSFUL | 0.166 | A |
| list-simple/dll2n_update_all.yml | SUCCESSFUL | 0.165 | L2 |
| list-simple/dll2n_update_all_reverse.yml | SUCCESSFUL | 0.165 | L2 |
| list-simple/sll2c_append_equal.yml | SUCCESSFUL | 0.168 | — |
| list-simple/sll2c_append_unequal.yml | SUCCESSFUL | 0.166 | — |
| list-simple/sll2c_insert_equal.yml | SUCCESSFUL | 0.168 | — |
| list-simple/sll2c_insert_unequal.yml | SUCCESSFUL | 0.163 | — |
| list-simple/sll2c_prepend_equal.yml | SUCCESSFUL | 0.164 | — |
| list-simple/sll2c_prepend_unequal.yml | SUCCESSFUL | 0.161 | — |
| list-simple/sll2c_remove_all.yml | SUCCESSFUL | 0.170 | A |
| list-simple/sll2c_remove_all_reverse.yml | SUCCESSFUL | 0.169 | A |
| list-simple/sll2c_update_all.yml | SUCCESSFUL | 0.174 | L2 |
| list-simple/sll2c_update_all_reverse.yml | SUCCESSFUL | 0.168 | L2 |
| list-simple/sll2n_append_equal.yml | SUCCESSFUL | 0.166 | A |
| list-simple/sll2n_append_unequal.yml | SUCCESSFUL | 0.166 | A |
| list-simple/sll2n_insert_equal.yml | SUCCESSFUL | 0.168 | A |
| list-simple/sll2n_insert_unequal.yml | SUCCESSFUL | 0.164 | L2 |
| list-simple/sll2n_prepend_equal.yml | SUCCESSFUL | 0.167 | A |
| list-simple/sll2n_prepend_unequal.yml | SUCCESSFUL | 0.169 | A |
| list-simple/sll2n_remove_all.yml | SUCCESSFUL | 0.166 | A |
| list-simple/sll2n_remove_all_reverse.yml | SUCCESSFUL | 0.167 | A |
| list-simple/sll2n_update_all.yml | SUCCESSFUL | 0.169 | L2 |
| list-simple/sll2n_update_all_reverse.yml | SUCCESSFUL | 0.167 | L2 |
| list-ext2-properties/list_and_tree_cnstr-2.yml | TIMEOUT | 60.004 | L6 |
| list-ext2-properties/simple_and_skiplist_2lvl-2.yml | TIMEOUT | 60.004 | L3 |
| list-ext2-properties/simple_search_value-1.yml | TIMEOUT | 60.005 | L2 |
| list-ext3-properties/dll_circular_traversal-2.yml | SUCCESSFUL | 0.164 | L2 |
| list-ext3-properties/dll_nullified-2.yml | SUCCESSFUL | 0.163 | L2 |
| list-ext3-properties/sll_circular_traversal-1.yml | SUCCESSFUL | 0.168 | L2 |
| list-ext3-properties/sll_length_check-2.yml | TIMEOUT | 60.004 | C |
| list-ext3-properties/sll_nondet_insert-2.yml | TIMEOUT | 60.004 | L3 |
| list-ext3-properties/sll_of_sll_nondet_append-1.yml | TIMEOUT | 60.004 | L2 |
| heap-manipulation/bubble_sort_linux-1.yml | TIMEOUT | 60.005 | L2 |
| heap-manipulation/dancing.yml | TIMEOUT | 60.004 | L4 |
| heap-manipulation/dll_of_dll-1.yml | TIMEOUT | 60.003 | R |
| heap-manipulation/merge_sort-2.yml | TIMEOUT | 60.004 | L3 |
| heap-manipulation/sll_to_dll_rev-2.yml | TIMEOUT | 60.004 | L7 |
| heap-manipulation/tree-3.yml | TIMEOUT | 60.003 | L0 |
| forester-heap/dll-01-2.yml | TIMEOUT | 60.005 | L3 |
| forester-heap/dll-circular-2.yml | TIMEOUT | 60.004 | L3 |
| forester-heap/dll-optional-1.yml | TIMEOUT | 60.004 | L3 |
| forester-heap/dll-queue-1.yml | TIMEOUT | 60.003 | L3 |
| forester-heap/dll-rb-cnstr_1-1.yml | TIMEOUT | 60.004 | L3 |
| forester-heap/dll-rb-sentinel-2.yml | TIMEOUT | 60.004 | L3 |
| forester-heap/dll-reverse.yml | TIMEOUT | 60.004 | L5 |
| forester-heap/dll-simple-white-blue-2.yml | TIMEOUT | 60.004 | L5 |
| forester-heap/dll-sorted-2.yml | TIMEOUT | 60.004 | L6 |
| forester-heap/dll-token-1.yml | TIMEOUT | 60.004 | L3 |
| forester-heap/sll-01-1.yml | TIMEOUT | 60.005 | L3 |
| forester-heap/sll-buckets-1.yml | TIMEOUT | 60.004 | L2 |
| forester-heap/sll-circular-1.yml | TIMEOUT | 60.004 | L3 |
| forester-heap/sll-optional-1.yml | TIMEOUT | 60.003 | L3 |
| forester-heap/sll-queue-1.yml | TIMEOUT | 60.004 | L3 |
| forester-heap/sll-rb-cnstr_1-1.yml | TIMEOUT | 60.004 | L3 |
| forester-heap/sll-rb-sentinel-1.yml | TIMEOUT | 60.004 | L3 |
| forester-heap/sll-reverse_simple.yml | TIMEOUT | 60.003 | L5 |
| forester-heap/sll-simple-white-blue-1.yml | TIMEOUT | 60.003 | L5 |
| forester-heap/sll-sorted-2.yml | TIMEOUT | 60.004 | L6 |
| forester-heap/sll-token-2.yml | TIMEOUT | 60.004 | L3 |

## Work deferred at the proof boundary

The candidate implementation, safe/FAILED twins, native sanitizer matrix,
changed-binary comparison and extra seeded 60-task comparison were not
performed. No implementation gain, preservation result or absence of
regressions is claimed. There are no new C tests. The required next work
is a historical-link heap mechanism and a phase-scoped field predicate,
rather than an unconditional assumption over the current size-based pool.

Follow-up issues: checked historical-link heap traversal, callee/recursive heaps and local pointer-cell roots (#1670), phase-scoped site-field predicates with a shared newest-tail exception and checked construction-to-traversal transfer (#1100, part of #35), heap-audit recognition of non-prototype nondeterministic calls (#1682).
