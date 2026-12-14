# Checked pointer objects and finite slot addresses

The induction step can propose that a pointer in a global slot belongs
to one of several objects. This leaves the offset unrestricted. The
graph supplies possible objects, including those reached through
loads. A dominating store of a global address through a computed
pointer can supply another proposal. We try at most 16 slots and 16
objects together to bound the number and size of the checks.

The walker compares object identities in the actual memory snapshots
at entry and after the step. The pointer itself stays unchanged. Tests
refute incomplete proposals at entry and during preservation. Moving
to another element of the same array still exposes a counterexample.

In pointer_write_store_through_top the address passes through double.
A proposed set of exact pointers failed its checks. Keeping just the
object identities was enough to prove the property at bound one.
The imported test disables pointer checks and asks about reachability.
It does not establish memory safety or a lossless conversion.

## Which slots can be reached

Collect every incoming address at ordinary pointer PHIs. Refuse loop
headers, irreducible control flow and unreachable inputs. Header PHIs
can be arbitrary when induction starts. For indices, evaluate bounded
selects, extensions, constant shifts and constant arithmetic at their
original widths. Give up after 64 expression visits per index. The
existing slot and address traversal limits still apply.

Selecting a two-entry table with the top bit of an unsigned integer
now proves at bound one on both widths. Main returned UNKNOWN through
bound four. The unit tests also check wrapped arithmetic, unknown
arms and merges fed by loop headers.

## Final comparison with main

We repeated the seven cases from the earlier CI comparison. Each
pair ran on a single core with alternating order, 120 seconds and
8 GiB per process. Times are wall seconds, memory is peak RSS in MiB.
Main used the tree of 726f490b7 and the branch used 6e0d4690c.

| Test | Main s | Branch s | Main MiB | Branch MiB |
| --- | ---: | ---: | ---: | ---: |
| store_through_top | 83.13 | 15.58 | 391 | 114 |
| loaded_pointer | 0.65 | 0.66 | 56 | 54 |
| loaded_pointer_param | 0.36 | 0.36 | 48 | 46 |
| loaded_pointer_fail | 0.23 | 0.24 | 46 | 46 |
| vector_member_fail | 0.15 | 0.15 | 45 | 46 |
| kind_pointer_write_c_unchanged | 0.15 | 3.17 | 48 | 84 |
| heap_root_stored_fail | 0.14 | 4.13 | 47 | 90 |

The first case changed from UNKNOWN to TRUE. The other six verdicts
matched. The final two regressions remain above the time and memory
targets. Neither uses the global pointer slots covered here.

The Vereda suite and imported pointer-write tests had 6,192 passes,
14 skips and no failures. Replaying 30 safe and failing pairs from
the #1800 review on both widths matched e8a09992b on every case.
Of 60 safe runs, 50 proved, six returned UNKNOWN and four timed out.
Of 60 failing runs, 57 failed, two returned UNKNOWN and one timed out.

Follow-up issues: #1782, #15.
