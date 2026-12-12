# Where the first hardness bound spends its time (#1095)

The main binary measured is bd20445e. The change sits on b16ed2e8b.
Neither is the historical 0e33e20a1 run. All runs used the change's
front end, LLVM 23, the YAML data model and unreach-call property,
incremental BMC and k-induction. The first runs used two verifier slots on ten cores,
the later ones up to four. These are local wall times. Other work, including
building during part of the measurements, makes small differences unreliable.

## Main with a 120 second limit

All nine tasks are ILP32 and expect TRUE. Every run reached k = 1 and
none proceeded to another bound. Times below are seconds from the log.
A cutoff occurred inside the step solver. Its timer had yet to print,
so the limit minus the completed phases would overstate the solve time.

| amount500 file | IR | Base walk | Base solve | Step walk | Step solve | Result |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| 5 | .060 | .049 | 64.661 | .097 | cutoff | timeout |
| 19 | .066 | .062 | 67.552 | .127 | cutoff | timeout |
| 38 | .030 | .023 | 41.099 | .086 | cutoff | timeout |
| 56 | .029 | .017 | 35.142 | .056 | 46.942 | TRUE |
| 77 | .045 | .033 | 37.034 | .144 | cutoff | timeout |
| 98 | .048 | .033 | 39.135 | .093 | 67.685 | TRUE |
| 137 | .049 | .031 | 18.864 | .095 | cutoff | timeout |
| 175 | .052 | .035 | 40.044 | .148 | cutoff | timeout |
| filler ps_ci 152 | .015 | .008 | .394 | .013 | .371 | TRUE |

No log shows a dropped candidate or repeated step walk. Files 56 and 98
report SAT under FP abstraction and prove the exact retry. The step timer
includes both queries. Filler 152 proves with abstract FP. The timeout
logs stop at the step solve, so they cannot distinguish time in an
unflushed retry from time in the first query. The two base solves above
60 seconds already exceed the original budget before any havoc.

In separate dump-only runs at k = 1, file 5 has 307 named definitions and
37 assertions in the base, 881 and 213 in the step. The dumps contain
171/321 ite, 1/74 select, 6/9 store and 38/76 FP add or subtract
applications respectively. These count printed occurrences, including
exact equations in the step. The longest single definitions by printed
length are @def26 (7,917 characters) and @def493 (11,392). They combine
guards on nondeterministic inputs from updateVariables, including the
double bounds around lines 548–552. Symbol names include source paths,
so lengths depend on where the sources live. The property at line 666 compares
conditional assignments from step against the same source expressions.
A standalone base dump also includes unwinding, so its disjunction
cannot time the live property query.

## A byte missing from a joined word

In file 5, @def119 reads the low byte of var_1_1 through a choice
guarded by @def102, the comparison of var_1_73 with var_1_3 minus
var_1_4 at the start of that assignment. Both flushed arrays use their
low byte as the default. Only offsets 1 through 3 are explicit stores.
The store scan recovers those three choices. At offset zero the read
finds both defaults but discards them because they differ.

The fold uses select(ite(g,A,B),i) = ite(g,select(A,i),select(B,i)).
It applies at the outer join when the existing search has obtained one
value for each side. A nested search still returns a value only when
its arms agree. A symbolic index that could alias, an unresolved array
or exhaustion of the existing scan leaves the original select available.
The change adds no scan, threshold, solver option or check filtering.
Reassembling the bytes lets concat share the word with the property.

To isolate the encoding change, these are counts of select and store
applications in dumps from b16ed2e8b without and with the fold. Each
cell gives selects/stores. bd20445e and b16ed2e8b without the fold
already differ in some steps and in the base of file 77.

| File | Base before | Base after | Step before | Step after |
| --- | ---: | ---: | ---: | ---: |
| 5 | 1/6 | 0/0 | 74/9 | 73/9 |
| 19 | 1/6 | 0/0 | 208/68 | 195/18 |
| 38 | 6/7 | 2/3 | 123/36 | 119/24 |
| 56 | 12/9 | 12/9 | 98/18 | 98/18 |
| 77 | 1/2 | 0/0 | 102/4 | 101/4 |
| 98 | 1/14 | 0/0 | 179/33 | 176/31 |
| 137 | 5/4 | 1/0 | 265/77 | 248/49 |
| 175 | 5/6 | 2/0 | 123/48 | 116/28 |
| filler 152 | 0/0 | 0/0 | 8/0 | 8/0 |

Two exploratory builds were discarded. Keeping arithmetic choices in
the known-byte map at pairwise memory joins eliminated all stores from
the nine step dumps. Files 5 and 19 still timed out in their steps at
60 seconds. That policy would also undo the deliberate use of arrays
to defer arithmetic in other programs. Giving fresh floats and doubles
bit-vector inputs also timed out on both and would require separate
reasoning about NaN payloads. The retained fold changes neither policy.

## Paired 60 second comparison on 200 hardness tasks

I parsed the YAML properties and verified the draw against
`random.Random(1095).sample(sorted(tasks), 200)` with the 6,789
hardness YAML files that declare unreach-call. All 200 use ILP32
and expect TRUE. Each binary ran through the same front end with
`--incremental-bmc --k-induction` and a 60 second KILL limit.
Wall times include the front end and sum only tasks answered by both.

| Binary | TRUE | FALSE | UNKNOWN | Timeout | Wall seconds on 198 common answers |
| --- | ---: | ---: | ---: | ---: | ---: |
| Main bd20445e | 198 | 0 | 0 | 2 | 426.754 |
| Main with the fold | 198 | 0 | 0 | 2 | 378.050 |

No verdict changed. Both timed out on amount500 files 82 and 165.
File 82 reached k = 3, where main stopped in the base solve and the
fold in the step solve. Both stopped in the first step solve on 165.
The observed difference was 48.704 seconds (11.4%). The binaries
differ in other changes too, and these are single runs on shared cores.

The original list used a substring search that included 11 YAML files
with commented-out unreach-call properties in the sampling pool.
Only 26 names overlapped the corrected draw. I reused those paired
measurements and measured the other 174 pairs. For continuity I also
completed the original list. Its only change was amount500 file 156,
from timeout to TRUE in 37.783 seconds. Its YAML disables unreach-call
because the expected result depends on x87 semantics. It contributes
no result to the table above.

## Base-only measurements on the eight timeouts

These runs used the same property and data model, a 60 second KILL limit,
and `--unwind 1 --no-incremental-bmc` with no induction. The solver timer
covers both the property and unwinding phases. Each run passed reach_error
and failed only the unwinding assertion. The resulting SV-COMP verdict
was UNKNOWN in all 16 runs. The solver mode differs from the incremental
base in the first table.

| amount500 file | Main solve (s) | Fold solve (s) |
| --- | ---: | ---: |
| 5 | 35.941 | 25.644 |
| 19 | 18.952 | 13.873 |
| 38 | 29.997 | 32.901 |
| 56 | 21.082 | 20.856 |
| 77 | 22.390 | 27.509 |
| 98 | 8.406 | 4.014 |
| 137 | 12.415 | 8.984 |
| 175 | 17.595 | 24.359 |
| Sum | 166.778 | 158.140 |

Files 38, 77 and 175 were slower with the fold. Files 5 and 19
account for most of the savings. All eight timed out on both binaries
in the separate 60 second incremental induction comparison. Filler
152 proved on both in 0.836 and 0.831 seconds respectively. None of
these nine tasks belongs to the corrected sample.

With a separate 120 second limit the final build proved file 5 in
79.473 seconds and timed out in the step on 19. For a same-revision
control I then ran file 5 side by side at b16ed2e8b with and without
the fold. Both proved at k = 1 after an exact retry. Base solving fell
from 41.570 to 24.336 seconds and step solving from 62.979 to 45.765.
Process wall time fell from 106.044 to 72.334 seconds. This single
pair shows savings in both phases while still missing 60 seconds.

The store_reads test checks 32- and 64-bit words against raw solver
reads, then requires identity with the original conditional word.
The identity assertion fails before the change. The volatile unsigned
long test load_joined_default proves in both data models before and
after. Its dump loses the residual select in both. Native execution
with a deterministic input provider passed ASan and UBSan.

Follow-up issues: #1095 (the arithmetic cost within the abstract and exact step queries for the eight remaining timeouts).
