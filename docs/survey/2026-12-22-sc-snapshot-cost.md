# Choosing SC snapshots by symbolic address work

The pair limit in #2344 counted concrete byte addresses even though their
equality folds immediately. On a single byte region for safe000_rmo,
529 reads and 156 writes cross the old limit with 82,524 pairs. Only four
reads and no writes use symbolic addresses. That leaves 624 comparisons
against 156 stores and 529 reads over 69 clock runs in four histories
(49,665 estimated operations). The array prefixes cost far more than the
address comparisons they replace.

Count pairs with at least one symbolic address once. For snapshots charge
three terms per write (concatenate, store, guard), one prefix choice per
writer clock run per read and six terms per writer lookup (select, two
extracts, comparison and two updates). Adjacent writes sharing the same
clock in a thread share a snapshot. This overcounts local prefixes and
does not predict simplifications from guards or ordering. Use the eligible
region with the greatest positive saving, preserving the single history
region and both read-from encodings.

## Accounting for stamp handling

The first version counted only stores, prefix choices and selects.
Bench on PR #2417 showed that this sent even a single sequenced writer
through array snapshots. In sc_sequenced_reads there are 784 symbolic
pairs, seven clock runs and 56 reads of 28 writes. The full estimate is
812 terms. On thread_handle_guarded_array at 64 bits four writers with
eight clock runs give 4,496 terms against 4,288 pairs. Both use the
existing direct encoding again. No cutoff or measured timing enters
the choice.

Local user CPU seconds on each RUN, all successful. Concurrent jobs
on the host varied in speed. The first patch column reproduces the
bench failures. Main and the revision were run together.

| Case | Main | First patch | Revision |
|---|---:|---:|---:|
| thread_handle_guarded_array 64 | 7.51 | 28.89 | 6.11 |
| thread_handle_guarded_array 32 | 4.42 | 10.88 | 3.12 |
| sc_sequenced_reads 32 | 5.78 | 5.35 | 4.44 |
| sc_sequenced_reads 64 | 9.07 | 10.00 | 9.49 |

## WMM

The table records the initial selector experiment. Release, LLVM 23.1.6, base 3b9d8f354. Run the following from the tree with
VEREDA_TRACE_QUERIES=1 and each binary, substituting the property and stem.
M is valid-memsafety, O is no-overflow and R is unreach-call.

```sh
timeout -k 2 60 python3 vereda-wrapper.py --arch 32 \
  -p ~/tools/sv-benchmarks/c/properties/$property.prp \
  ~/tools/sv-benchmarks/c/pthread-wmm/$stem.i \
  --bin "$binary" --clang ~/tools/llvm-23/bin/clang
```

Main already splits these addresses by region after #2396. To isolate the
failure mode, the last two columns also measure diagnostic builds with
`e.object.id() : e.region` changed to `e.object.id() : nullptr` in sc.cpp
on each side. This restores a single symbolic class while holding other
changes fixed. Times are wall seconds from individual runs with concurrent
jobs under varying host load. A dash means the 60 s limit. Compare
completion and verdicts here. The first separate batches on ten extra inputs
showed substantial timing variation (38.96 vs 57.89 s on safe015_power.oepc
M). The table uses the paired repeats for all ten.

| Stem | Property | Verdict | Main | Patch | Single main | Single patch |
|---|---|---|---:|---:|---:|---:|
| safe000_rmo | M | TRUE | 29.43 | 27.64 | - | 29.85 |
| safe001_power.oepc | O | TRUE | 42.45 | 42.25 | - | 46.77 |
| safe015_rmo | R | FALSE_REACH | 32.44 | 30.94 | - | 44.56 |
| safe000_power.oepc | M | TRUE | 23.63 | 23.43 | - | 23.74 |
| safe001_rmo.oepc | R | FALSE_REACH | 28.14 | 28.34 | - | 32.55 |
| safe015_power.oepc | M | TRUE | 45.37 | 45.67 | - | 48.37 |
| safe002_power.oepc | O | TRUE | 25.23 | 24.83 | - | 26.45 |
| safe002_rmo.oepc | R | FALSE_REACH | 33.55 | 34.05 | - | 40.56 |
| safe025_rmo | R | FALSE_REACH | 30.74 | 30.34 | - | 42.87 |
| safe000_power.oepc | O | TRUE | 38.16 | 39.26 | - | 40.96 |
| safe001_rmo.oepc | M | TRUE | 21.83 | 20.13 | - | 31.65 |
| safe015_power.oepc | O | TRUE | 45.67 | 46.17 | - | 41.97 |
| safe002_power.oepc | M | TRUE | 23.94 | 23.93 | - | 26.64 |
| safe000_power.opt | O | TRUE | 23.13 | 23.03 | 23.65 | n/a |
| safe020_rmo | M | TRUE | 13.02 | 13.02 | 11.83 | n/a |
| safe003_power.opt | O | TRUE | 18.63 | 18.63 | 19.05 | n/a |
| safe027_rmo | M | TRUE | 18.43 | 18.53 | 14.92 | n/a |

The last four inputs were extra controls below the old crossover.
Only their single-region main comparison was run.

## Work-stealing queues and controls

Run `./vereda --max-k-step 4` on pthread-complex/workstealqueue_mutex-{1,2}.c
at the default 64 bits with the same clang under
`timeout -k 2 60 prlimit --as=3500000000 --`. Both classes have 232
symbolic reads among 1,160 reads and 88 symbolic writes among 720 writes.
That gives 248,704 pairs against 133,240 snapshot operations
(95 clock runs and three writers). Both versions reach base query 34
and time out. Peak KiB for main and patch were 1,141,796 and 1,141,168
on queue 1, 1,267,512 and 1,275,612 on queue 2. Disabling histories
on the patch exhausted memory at that query in 41.38 and 42.28 s.

Recreated the #2344 pointer control with 64 unrolled initializations of
volatile pointer slots to &a, a worker storing &b at a nondeterministic
unsigned index masked with 63, and 64 unrolled comparisons against &b
after join. Asserting a count of one succeeded and zero failed on both
builds. Main to patch seconds were 20.92 to 16.52 and 1.71 to 2.01 at
32 bits, 46.37 to 40.05 and 3.81 to 3.51 at 64 bits.

The native clock test checks the guarded RMW and its provenance with
concrete reads and with a symbolic permutation of neighboring reads,
exercising direct and snapshot encodings. CTest with
`-R "sc_|race|thread|mutex|pthread|atomic" -j6` selected 1,576 tests.
There were 219 skips and no failures. Both sc_clock_ranks and sc_native
passed.

With the revised term counts the first three WMM cases took 40.55,
46.66 and 52.66 seconds. The single-region diagnostic took 29.65,
52.97 and 54.87 seconds with the same verdicts. Both queues again
reached query 34 at the 60 s limit, with peaks of 1,079,112 and
1,266,720 KiB. The expanded sc_clock_ranks passed again.

Follow-up issues: none.
