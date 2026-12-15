# Current-byte witnesses for conditional heap edges (#1793)

This follows #377 and PR #1772, within #1782. This checkout already sends
inductive headers through general provenance-aware header havoc. The reported
refusal is therefore no longer the only symptom: the base can incorrectly prove
valid-memtrack when a conditional scalar store destroys the sole heap edge.

## Reproduction

Allocate a zero-filled heap array of four pointers, retain it in a static
pointer, and store a fresh child in element `n`. Conditionally overwrite element
`m` with scalar zero bytes using `memset`. Both indices range over the four
elements. When the branch is taken and `m == n`, no live root reaches the child.
A loop of eight such conditional stores has the same failure. Main reports TRUE
on both ILP32 and LP64. The safe twin frees `holder[m]` before overwriting it;
that program really is safe, including the nonaliasing and untaken cases.

`Memory::pointers` previously traversed historical array stores and discarded a
store only when its index was overwritten on every path. Its intersection at a
join intentionally retains stores surviving on either arm. Those are suitable
may-edges for opaque-call closure, but a leak proof must know on which arm the
edge survives. Keeping a historical edge unconditionally can hide a lost child.
Syntactically different symbolic indices can also denote the same byte.

## Exact finite-store mechanism

For exact graph construction, a pointer-bearing store supplies candidate target
IDs and an index witness. Instead of accepting its historical value, query the
current provenance array at that index. For source object `o`, target `x` and
witness `i`, contribute the predicate

```
index belongs to o
and i is outside newer known-byte entries
and current_provenance[i] == x
```

An object's separate partition supersedes shared-array entries. The partition
must still enumerate witnesses from shared suffixes of its own array: a choice
can retain the original shared provenance on one arm. Reusing the shared scan's
visited set there would omit real edges, because that scan excludes the
partition. Solver equivalences cover both a fully shared partition and a choice
between the shared array and erased provenance. Field storage
still contributes edges to its containing object. Integer-derived and exposed
alternatives retain the existing target expansion and guarded membership rules.
The ordinary may-edge query remains suitable for call closure.

For store/choice DAGs with nonpointer initial arrays, this is exact without
quantifiers: every surviving pointer-bearing byte originated at an enumerated
store index; conversely, the final select contributes an edge only when that
byte currently contains the candidate provenance. Array selects retain every
choice guard and every store-index equality, including partial overwrites and
modular address arithmetic. Repeated witnesses merely repeat an OR operand.
Known-byte masks and partition ownership prevent older backing arrays from
inventing surviving bytes. The new symbolic-index cache masks apply to live
arrays, not source snapshots: even a copy within one object can retain bytes
at a different destination after the source is cleared. A solver regression
copies a symbolic pointer slot to another range, clears the source range, and
proves the child remains reachable. Existing definite-overwrite pruning only removes
witnesses whose values were superseded; it is not needed for this argument.

The graph's least-reachability equations and exit guards consume these predicates
directly. No safety hypothesis, branch or pointer target is dropped to make a
step pass. There is no size threshold or elapsed-time switch in this mechanism.
Speculative arbitrary-header provenance remains a may-alphabet rather than
evidence that an allocation has a surviving reference.

This change handles the store/choice layer. It does not claim to replace the
separate provenance-source metadata for copy and range lambdas with an exact
transport of byte positions. A future extension should give those summaries a
mapping from source witnesses into the destination range, and evaluate the final
destination array there. This is the same finite-witness idea with explicit
range membership and source-to-destination translation; it should also replace
legacy constant-key cache pruning on source summaries. Existing unsupported
provenance still fails graph construction through its existing checks.

## Validation

The new safe and FAILED C twins run with k-induction, the memory-safety property
file and disabled array-loop summarization at both widths. The failing twin
changes TRUE to FALSE_MEMTRACK; the safe twin retains TRUE. The standalone
conditional-overwrite probe also changes TRUE to FALSE_MEMTRACK.

The solver regression proves equivalences, rather than merely finding a model:
loss is exactly `taken && first_index == next_index`; a subsequent constant-slot
overwrite adds exactly `first_index == 0`; whole-object scalar havoc loses the
edge everywhere. Each equivalence is checked by asking whether its negation is
satisfiable, in both pointer widths. This tests absence of both invented and
missing edges. Rebuilding the original memory implementation with this test
fails the ILP32 equivalence for a partition choosing between the shared array
and erased provenance; the revised implementation passes every equivalence at
both widths.

Both C twins were built with Clang and ASan+UBSan for both target widths.
Native ILP32 execution is blocked by the execution environment: even a plain
empty ILP32 program terminates with SIGSYS. Supplemental executions of both
ILP32 ASan+UBSan binaries under the installed qemu-i386 agree with the verdicts
(safe exits zero, FAILED exits one); these do not count as native execution.
LP64 native execution agrees with
the verdicts, using a deterministic input and an allocation/free oracle for the
child: safe exits zero, FAILED exits one for an allocated, unfreed child absent
from the holder. Neither LP64 run reports an ASan or UBSan error. LeakSanitizer
itself cannot run because the environment prohibits its ptrace operation, so its
scan was disabled for these oracle runs. Native ILP32 sanitizer execution and an
independent LeakSanitizer scan remain unverified.

The requested bounded comparison uses 30 related C tasks at both widths,
against the supplied main binary, with identical options within each pair.
All 60 rows return definite answers. The only changes are the two corrections
for the new FAILED twin. There is no lost answer and no new wrong answer in the
sample. This is a verdict comparison, not a performance evaluation.

| Task (both widths) | Main | Revised |
| --- | --- | --- |
| `kinduction_memtrack_conditional_bytes_safe` | TRUE | TRUE |
| `kinduction_memtrack_conditional_bytes_false` | TRUE | FALSE_MEMTRACK |
| `memtrack_symbolic_overwritten_one_side` | TRUE | TRUE |
| `memtrack_symbolic_overwritten_false` | FALSE_MEMTRACK | FALSE_MEMTRACK |
| `memtrack_known_replaces_false` | FALSE_MEMTRACK | FALSE_MEMTRACK |
| `memtrack_overwritten_false` | FALSE_MEMTRACK | FALSE_MEMTRACK |
| `memtrack_cycle_false` | FALSE_MEMTRACK | FALSE_MEMTRACK |
| `memtrack_cycle_held` | TRUE | TRUE |
| `memtrack_list_false` | FALSE_MEMTRACK | FALSE_MEMTRACK |
| `memtrack_list_global` | TRUE | TRUE |
| `memtrack_list_linked` | TRUE | TRUE |
| `memtrack_exit_edge_unlink_false` | FALSE_MEMTRACK | FALSE_MEMTRACK |
| `memtrack_exit_edge_free_safe` | TRUE | TRUE |
| `memtrack_exit_conditional_current` | TRUE | TRUE |
| `memtrack_exit_conditional_lost_false` | FALSE_MEMTRACK | FALSE_MEMTRACK |
| `memtrack_typed_heap_safe` | TRUE | TRUE |
| `memtrack_typed_local_pointer_safe` | TRUE | TRUE |
| `memtrack_typed_local_bytes_false` | FALSE_MEMTRACK | FALSE_MEMTRACK |
| `kinduction_havoc_leak_opaque_safe` | SUCCESSFUL | SUCCESSFUL |
| `kinduction_havoc_leak_opaque_false` | FAILED | FAILED |
| `kinduction_havoc_leak_global_safe` | SUCCESSFUL | SUCCESSFUL |
| `kinduction_havoc_leak_global_false` | FAILED | FAILED |
| `kinduction_havoc_leak_deadstack_safe` | SUCCESSFUL | SUCCESSFUL |
| `kinduction_havoc_leak_deadstack_false` | FAILED | FAILED |
| `kinduction_havoc_leak_safe` | SUCCESSFUL | SUCCESSFUL |
| `kinduction_havoc_leak_false` | FAILED | FAILED |
| `mem_havoc_reach_conditional` | SUCCESSFUL | SUCCESSFUL |
| `mem_havoc_reach_conditional_false` | FAILED | FAILED |
| `memtrack_integer_selectors_safe` | TRUE | TRUE |
| `memtrack_integer_selectors_false` | FALSE_MEMTRACK | FALSE_MEMTRACK |

CTEST_RESULTS

Follow-up issues: transport exact byte witnesses through copy and range provenance summaries; rerun native ILP32 sanitizer execution and LeakSanitizer scans in an environment permitting them.
