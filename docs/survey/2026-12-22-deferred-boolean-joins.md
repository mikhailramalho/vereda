# Build solver expressions only for Boolean joins that reach the backend

In the LDV vmwgfx main2 walk, pointer propagation builds many conjunctions
and disjunctions. A later guard can absorb an earlier one. The folding
graph keeps both, and previously Camada and Bitwuzla also allocated and
retained both, even without a property query.

Keep the two operands and the connective in an arena with the lifetime of
Terms, using the remaining low-bit tag of a Term. Hash-consing and the
walk's structural queries still see the original node. On first solver
use, visit pending joins iteratively, materializing each once, left operand
first. Both operands are already Boolean. This adds no assumptions or
definitions. The arena survives releaseWalkTables for later checks and
witness evaluation. The counting solver unit exercises first use after
release, a shared subexpression and a discarded join.

## Initial experiment with all joins

The first experiment deferred all conjunctions and disjunctions. The
final implementation below scopes deferral to Memory::havocCall.

### Live memory at matched progress

Compare release builds at edf1d2eb7 with LLVM 23.1.6, Camada 0.27,
Bitwuzla 0.11.1 and mimalloc. Run vereda-wrapper.py on ldv-consumption's
vmwgfx main2 .i with --incremental-bmc --k-induction -m64 and
unreach-call.prp. In diagnostic builds log /proc/self/statm on entry to
Memory::pointers with 10,500,000 KiB of address space and 300 seconds
wall. The term entry and reverse index counts agree between builds at
each checkpoint. Values in MiB measure resident memory there, independent
of the peak reached later in the walk.

| Pointer graph | Entries | Base | Deferred |
| ---: | ---: | ---: | ---: |
| 12 | 425,661 | 322 | 315 |
| 40 | 4,122,236 | 1,966 | 1,633 |
| 60 | 9,560,822 | 4,027 | 3,111 |
| 68 | 12,198,490 | 5,103 | 4,070 |
| 75 | 15,692,720 | 6,575 | 4,889 |
| 80 | 19,215,964 | 7,750 | 5,706 |

At graph 80 both builds still hold 879 MiB of term entries, 516 MiB
of node index buckets and 256 MiB of memo buckets. The reduction is in
backend storage. Separate diagnostic runs started sampling allocations at
the first pointer graph, tracking frees until graph 60. They sampled
one in 1,024 small allocations and all requests of at least 64 KiB.
The largest live stacks in the wrapped allocation paths were as follows.
These are approximate requested MiB, excluding preexisting and unwrapped
allocations. They do not sum to RSS.

| Stack | Base | Deferred |
| --- | ---: | ---: |
| Bitwuzla term export | 522 | 198 |
| Bitwuzla NodeData allocation | 522 | 193 |
| Bitwuzla node unique table resize | 230 | 68 |
| Camada ObjectArena allocation | 510 | 254 |
| Vereda Terms::make | 463 | 631 |

The extra local join records account for the increase in Terms::make.
A workload that sends every join to the solver can still pay for both
representations.

### End-to-end checks

The ordinary run used 5,859,375 KiB of address space and 300 seconds
wall. Main2 still ran out of memory before solving, at 195.44 versus
213.88 seconds and peak RSS 5,339,656 versus 5,484,592 KiB. In a
second pair with graph counters and the same limits the last graph
entered advanced from 68 to 77, or 12,198,490 to 17,008,381 entries.

For ldv-linux-3.4-simple vmwgfx main3, both walks reached the solver
with 79 checks, 740 symbols and 727 objects at 2,050 MiB peak. Both
ran out of memory in the solver, at 94.68 versus 95.38 seconds.
The lower memory use at matched progress gives no new verdict here.

Single paired controls used their regression flags and 4 GiB address
space. Times are wall seconds, memory is peak RSS in KiB. Deferral can
change the order in which the backend encounters expressions.

| Control | Base s / KiB | Deferred s / KiB | Both |
| --- | ---: | ---: | --- |
| return_address run 2 | 33.94 / 121,984 | 34.75 / 122,072 | SUCCESSFUL |
| incremental-26 | 106.97 / 917,348 | 106.97 / 965,500 | FAILED |
| 33_s3_srvr_blast_04 | 165.76 / 829,768 | 167.36 / 827,220 | FAILED |
| github_939 | 3.41 / 337,300 | 3.41 / 334,564 | FAILED |
| 32_floppy run 1 | 38.75 / 1,270,824 | 38.75 / 1,279,564 | FAILED |

The array_fold_count_false violation witnesses matched at both widths
after removing UUIDs and timestamps. Of 798 focused CTests, 796 passed.
One FUTURE and one KNOWNBUG case skipped.

## Scope deferral to pointer propagation

The benchmark found a solver regression on incremental_resume_nested_deep
run 3. Deferred construction changed backend node order even for ordinary
loop checks that use their joins. Keep the normal order by default and
opt in while computing the effects of an unknown call, where the pointer
graph creates many temporary guards. The scope restores the prior mode on
return, including exceptional exits. Deferred guards that escape the scope
retain their operands as before.

Run incremental_resume_nested_deep.c with --no-summarize-array-loops
--incremental-bmc --unlimited-k-steps -DSIZE=2000. CI measured wall time
16.37 to 23.08 seconds. A local paired run against edf1d2eb7 reproduced
38.95 to 55.67 seconds. A second paired run of that base and the scoped
version took 34.14 and 33.64 seconds, with 576,308 and 577,188 KiB peak
RSS. All four gave SUCCESSFUL.

At the same 9,560,822 entries in graph 60 of main2 the scoped version
used 3,116 MiB, against 4,027 MiB on base and 3,111 MiB with all joins
deferred. The counting solver test checks eager construction resumes
outside the scope. All 230 focused tests passed and the two violation
witnesses still matched after removing timestamps and UUIDs.

Follow-up issues: none
