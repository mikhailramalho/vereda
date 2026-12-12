# comm at bound five

Issue #1548, coreutils-v8.31/comm_3args_ok, LP64, no-overflow. Two exact
changes remove unnecessary string-check work and share object dispatch across
byte reads. They substantially reduce construction, but the complete task still
has no answer within 300 s and 4 GB. A later pointer load remains open.

## Measurement

Every run had 300 s and 4 GB of address space, with LLVM 23.1.6 and Bitwuzla
0.11.1, on a shared machine: these are diagnostic measurements, not benchmark
timings. MB below are the verifier's reported resident high-water mark;
the address-space limit is 4 GiB. A killed run's last reported peak is a lower
bound, not its final peak.

Small-test comparisons use a binary of the same revision before either change.

The property matters: the default property stops earlier on a memory check in
`usage`; that is not this issue's no-overflow experiment. Likewise, `--unwind 5`
stops in main's ten-byte initialization loop. Incremental BMC completes those
constant-bounded loops independently of the current bound.

## What the walk builds

The prepared IR has a wrapper main with argc fixed at four. It allocates a
40-byte argv array and four separate 11-byte strings, initializes ten nondet bytes
per string, and stores the final NUL. The generic startup model's 4096-byte
argument strings are not involved. The first main block sees 138 object-table
entries, mostly globals. The getopt exchange havocs the argv object and its
reachable mutable strings, and installs pointer provenance as well as data arrays.
It therefore loses both the strings' terminators and argv's finite choice of
whole pointers. Later pointer reconstruction also considers exposed objects.

The counts below come from temporary instrumentation (term kinds and cache
sizes, allocations, blocks, loads and calls, feasibility queries), not kept in
the change. Term counts are allocated builder nodes.

The original diagnostic run, advancing from bound one to five, stopped at 300 s
inside `fopen_safer`. Its last block entrance had 151,482 terms, 163 object-table
entries, 3,159 known byte cells and 71 separate array partitions. An earlier
snapshot at 150,415 nodes included 45,446 ITEs, 21,479 concats, 17,931 ANDs,
14,453 equalities, 9,709 subtracts and 8,519 selects. This was not an enormous
byte map: feasibility solving inside the walk was consuming time and memory.
Earlier pauses occurred in `usage`'s formatted output.

### Unused string checks

`stringRead` scans strings for access checks and asks feasibility questions about
unresolved objects and unterminated tails. It ran even for no-overflow, although
`accessChecks`, `readChecks` and `unchecked` all do nothing for that property.
Those queries prune no program paths and their answers feed only disabled checks.
Havoc makes the program-name strings symbolic, so checks that were cheap before
the exchange become costly queries. Memory preparation and address reconstruction
also enlarge the encoding subsequently seen by the solver.

The fix gates this entire check-only traversal with `accessChecked()`. The same
condition applies to the exec array-of-strings traversal. It does not gate string
semantics: strlen, strcmp, memcmp, printf return values and `%n` effects retain
their encodings. Memory-safety properties retain their string checks.

This accounts for a large avoidable part of the regression from the earlier
option-parser survey's 13.7 s without exchange to 82.6 s with it. It does not
remove the semantic cost of the deliberately broad getopt exchange. With only
this gating change, incremental BMC's bound-three walk was 0.875 s, solve 34.959 s
and reported peak 738 MB, versus 169.583 s, 66.457 s and 1425 MB for main here.

### Per-byte object dispatch

Removing those queries exposes the later string-comparison work. In `memcoll`
and `strcoll_loop`, memcmp and strlen repeatedly read bytes through symbolic
objects. At one memcmp entrance the walk had 191 object-table entries, 3,237
known byte cells and 106 partitions. It accumulated 2,142,105 terms: 1,002,560
ITEs and 961,393 selects. The line-buffer paths, rather than the four small
argument allocations themselves, dominate this later growth.

Previously, `readArrays` read every candidate partition and then chose the byte
by object ID. Consecutive bytes repeated all those selects and choices. For
whole-pointer-indexed byte arrays the exact identity

```
select(ite(condition, A, B), index)
  = ite(condition, select(A, index), select(B, index))
```

allows choosing the array first. The object-dependent array expression is then
hash-consed across byte offsets. The same rewrite applies to provenance arrays.
Shared-memory fallbacks and the first-partition default are preserved. The
existing reader handles offset-indexed arrays and arrays of wider elements,
whose indices or element projections differ. This is a representation condition,
not a size threshold or a heuristic about which executions to explore.

Here are the last periodic term snapshots before the same `check_order` buffer
load, with string-check gating in both k-induction runs:

| Kind | Before array dispatch | After array dispatch |
|---|---:|---:|
| All builder nodes | 8,013,896 | 1,046,585 |
| ITE | 3,786,111 | 193,588 |
| Select | 3,813,110 | 279,661 |
| Concat | 86,994 | 118,681 |
| Extract | 12,253 | 12,276 |
| Equality | 87,790 | 119,683 |
| Unsigned less-than | 58,392 | 90,133 |
| AND | 68,052 | 99,153 |
| Add | 58,184 | 89,890 |
| Subtract | 15,402 | 15,483 |
| Store | 7,488 | 7,758 |
| Unsigned less-or-equal | 14,864 | 14,867 |
| OR | 1,780 | 1,837 |
| NOT | 3,020 | 3,114 |
| Zero extension | 122 | 125 |
| Sign extension | 54 | 54 |
| Unsigned addition overflow | 114 | 116 |
| Signed addition overflow | 1 | 1 |
| Signed subtraction overflow | 1 | 1 |
| Multiply | 14 | 14 |
| Unsigned remainder | 5 | 5 |
| Logical right shift | 14 | 14 |
| Bitwise AND | 60 | 60 |
| Signed less-than | 65 | 65 |
| Signed less-or-equal | 6 | 6 |

All other builder operation kinds are zero in these snapshots.

These are prefix snapshots, not total nodes at allocation failure. The block
entrance counts are about 8.02 million versus 1.05 million. At that point both
runs have 206 object-table entries, 3,201 known cells and 122 partitions: the
change reduces the encoding of their reads, not the set of objects or bytes.

## Before and after

Both comm runs use the no-overflow property file, with just the indicated mode
flag. Times are seconds. The after binary includes both changes.

| Mode | Bound-three walk, before → after | Bound-three solve, before → after | Complete run, before → after |
|---|---:|---:|---|
| `--incremental-bmc` | 169.583 → 1.096 | 66.457 → 30.496 | killed at 300 → allocation failure at 120.30 |
| `--k-induction` | 171.659 → 2.339 | 39.374 → 20.723 | killed at 300 → allocation failure at 134.67 |

Both after runs fail during the bound-five walk, with no safety verdict, at
3283 MB and 3288 MB reported peak respectively. The before runs' last reported
peaks were 1425 MB and 1404 MB; their final peaks are unavailable after SIGKILL.
Failing earlier under the memory limit is not an end-to-end verification speedup.
K-induction reports its inductive step unavailable because of malloc in the loop;
its base walks still reach the same costly code.

Three small C regressions cover the two changes. Each has a property file and
uses only supported verifier builtins or reach_error for verification-specific
operations; ordinary C library calls have models.

| Test | Result before / after | Total seconds before → after | Peak MB before → after |
|---|---|---:|---:|
| `comm_print_havoc` | SUCCESSFUL / SUCCESSFUL | 83.629 → 32.487 | 392 → 319 |
| `comm_compare_partitions` | SUCCESSFUL / SUCCESSFUL | 0.098 → 0.051 | 39 → 39 |
| `comm_compare_partitions_fail` | FAILED / FAILED | 1.555 → 0.557 | 77 → 56 |

The print case retains comm's four 11-byte arguments, computes a program-name
suffix, and prints it after three getopt calls. Its walk changes from 62.555 s
to 0.255 s. Solve time changes from 20.863 s to 32.196 s in these runs;
the improvement is the eliminated traversal, not a claim that every solve improves.
An intermediate measurement with string-check gating alone gave a 0.353 s walk,
19.834 s solve and 20.209 s total.

The comparison pair uses four separate argument buffers and a symbolic pointer
constrained to one of them. A zero-offset alias prevents clang from discarding
the memcmp before verification. Comparing the aliases over 64 bytes proves equal;
the failing variant also compares against a distinct argument whose havocked
contents must remain independent. This exercises the per-byte partition dispatch
without comm's file and locale machinery.

All three tests were compiled and executed natively with clang's address and
undefined-behaviour sanitizers. Native builtin definitions choose a valid suffix
for the print test and the second buffer/zero offset for the comparison pair.
The safe tests exit zero; the negative test reaches reach_error and exits one.

The Vereda suite passes.

## Remaining work

The final diagnostic reaches `check_order_350495`'s `if.else` block and stalls
on its third load: `current->buffer`, a pointer at offset 16 of the line-buffer
structure. The preceding previous-buffer pointer and length loads complete.
This pointer load eventually expands the builder from 1,052,595 to 3,483,782
nodes. Allocation fails during the following load of `current->length`.
Reconstructing and reading these values from joined memory still exhausts the
address-space limit. The prefix reduction must not be mistaken for completing
the bound-five walk or solving comm. A further change needs investigation of
that pointer reconstruction and the joined line-buffer states; sharing the
existing byte-array dispatch alone does not settle it.

Follow-up issues: remaining pointer reconstruction at the current line buffer in comm's order check (issue #1548); getopt exchange and argument precision (issue #1547).
