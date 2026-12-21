# Work before the first property query

Measured on Vereda `85f2a2aba` and SV-Benchmarks `eb5dbd4c` with LLVM
23.1.6, RelWithDebInfo, mimalloc 3.7.0 and Bitwuzla 0.11.1. These are
diagnostic experiments. They leave the production verifier unchanged.
The most promising first change is a local parser improvement. The
largest saving on a single input came from avoiding repeated walks.

## 1. Skip literal text in inline assembly

In `src/ir/callee.h:98`, `asmText` tries a regular expression anchored at
a dollar sign on every suffix of the assembly. The caller advances just
one byte on a failed match. Sampling the i915 front end put 22% of
cycles in the regex engine's `sstep`. I inserted this before the existing
operand recognition in a local copy used by both calls in `src/ir/load.cpp`.

```cpp
auto pos = rest.find('$');
if (pos != 0) {
  text += rest.take_front(pos);
  if (pos == llvm::StringRef::npos) break;
  rest = rest.drop_front(pos);
}
```

Only the span preceding the dollar sign is literal. Keep the existing
handling of doubled dollars, missing or malformed operands, numbered
operands and their modifiers. A change to the interpolated text could
hide a call or branch target from the transfer audit.

These are LP64 files under `ldv-linux-4.2-rc1`. The first column identifies
the driver and the rule embedded in its file name. Values are means of
two runs per variant. Wall time includes reading bitcode and writing IR.

| Driver and rule | IR prep s | Dump wall s | Billion user instructions | Peak MiB |
|---|---:|---:|---:|---:|
| i915 32_7a | 8.38 → 4.80 | 9.48 → 5.93 | 39.76 → 14.66 | 288 → 288 |
| i915 08_1a | 8.26 → 4.66 | 9.34 → 5.75 | 39.28 → 14.32 | 264 → 263 |
| amdgpu 08_1a | 3.04 → 2.92 | 3.85 → 3.75 | 10.93 → 10.47 | 204 → 204 |

The SHA-256 hashes of the IR matched within each row. Both i915 variants
also reached the 65 s cap during the walk under `--property valid-memsafety
--max-k-step 1`. There is no demonstrated end-to-end verdict gain.

Two other IR experiments have lower priority.

* `callsOutside` at `src/ir/load.cpp:3529` scans the module for assembly
  references on each prospective external call. A per-lowering-pass
  index of names reduced 33 scans of each i915 input to one. The 32_7a
  instruction count fell only from 39.77 to 39.43 billion. Any index must
  account for assembly created or erased during lowering. A negative
  answer must stay valid, and the store and escape audit must still run.
* `stripUBAssumptions` at `src/ir/load.cpp:2277` attempts to remove six
  metadata kinds on each instruction after several passes. Guarding just
  these removals with `hasMetadataOtherThanDebugLoc()` reduced instructions
  from 3.28 to 3.01 billion on RERS 2018 Problem13 and 6.75 to 6.44
  billion on SQLite. Wall changes were under 0.02 s with identical IR.
  Combining passes can reintroduce flags, so dropping entire sweeps would
  require a separate argument.

## 2. Stop candidate replay when a walk never consumes the candidate

The scan at `src/driver/main.cpp:2671–2692` includes floating
`__VERIFIER_nondet_uninitialised.*` calls anywhere in the module.
At line 2734 the driver starts an independent BMC walk for every
candidate, with summaries disabled. In `sqlite/sqlite_merged_comb.i`
this produced 98 walks with two symbols, 2,633 objects and zero checks
each. The floating calls were present in the module and never executed
on that path.

I reset a flag for each trial, set it at the actual APFloat substitution
in `src/walker/walker.cpp:12582–12588`, and stopped replay after one
unused trial. The measurements stop immediately after the probe loop,
before gathering induction candidates.

| SQLite | Walks | Sum of walk times s | Prefix wall s | Billion user instructions | Peak MiB |
|---|---:|---:|---:|---:|---:|
| Original | 98 | 43.51 | 47.59 | 168.25 | 201 |
| Stop after unused trial | 1 | 0.46 | 2.76 | 6.94 | 200 |

SQLite's YAML specifies branch coverage. This is a stress run under
unreach-call. Both variants hit the 150 s limit during symbolic solving.
A real unreach-call input, `ldv-linux-3.0/module_get_put-drivers-net-ppp_generic.ko.cil.out.i`,
also skipped 14 of 15 walks but saved only about 0.14 s. Both runs hit
a 25 s cap. Each of BusyBox 1.22.0 printf-1, seq-1 and sleep-1 skipped
16 of 17 walks under the same stress property.

A production version should record consumption before converting any
candidate, including a replacement for uninitialised data. An earlier
override can change later control flow. Once any floating override was
read, keep testing the other values even if the trial produced no checks.
The diagnostic logged consumption even when the walk stopped early.
For production, only stop after a completed trial with no such read and identical
non-floating substitutions across trials. In this driver all fixed
integer inputs stay zero, and every trial creates a new walk. A
preceding trial must never supply a state or assumptions to the next. Keep the regular symbolic search, because a
nonzero integer can still reach a floating call. Never infer safety
from these trials. Propagate the flag through nested calls and retain
it across speculative work. On an incomplete trial, conservatively
continue if consumption is uncertain.

Two reduced controls used nondeterministic integers and doubles and
called `reach_error()` when the expression held.

| Expression | Observed behavior |
|---|---|
| `nondet_int() && nondet_double() == 3.0` | 19 walks → 2, both FAILED during symbolic search |
| `nondet_double() == 3.0 && nondet_double() == 3.0` | Both found candidate 3 on walk 16 and reported FAILED |

Both bounded and unbounded AWS hash-table initialization harnesses
succeeded and both negated twins failed in both variants. The passing
harnesses still tried all 18 candidates.

## 3. Account for exhausted points-to graphs

`Andersen::hints` in `src/analysis/andersen.cpp:922` builds a whole-program
graph on the first request. The graph at line 659 can exceed its budget
of two million changes. In this case `PointsTo::hints` gives no facts
for any query. I timed the constructor and compared to a diagnostic that
returned an empty hint list immediately. Both runs stopped after the
initial `reachableCandidates` call at `src/driver/main.cpp:2806`.

| Input | Prefix wall s | Billion user instructions | Peak MiB | Proposals |
|---|---:|---:|---:|---:|
| interval cp | 4.29 → 2.15 | 19.12 → 8.60 | 167 → 105 | 1254 → 1254 |
| interval mv | 3.63 → 1.56 | 16.09 → 5.66 | 162 → 102 | 785 → 785 |
| interval dd | 1.66 → 1.54 | 6.71 → 6.22 | 99 → 99 | 928 → 919 |
| RERS 2018 Problem13 | 2.10 → 2.06 | 7.59 → 7.58 | 98 → 98 | 447 → 447 |

The first three files are `goblint-coreutils/instrumented_interval_<name>_comb.i`.
The cp and mv graphs exhausted at 2,000,033 and 2,000,008 changes.
The dd graph completed at 473,931 changes and provided useful proposals.
RERS never built the graph. These prefix counts give no verdict evidence.
Prioritize profiling propagation and retaining an exhausted result for
the same immutable entry and IR across consumers. A blanket skip loses
candidates. Exhaustion must keep returning unknown to alias queries, and
a partial set cannot establish disjointness.

## 4. The expensive thread query is required

On `pthread-complex/workstealqueue_mutex-{1,2}.c` at bound four, query
33 audited optional mutex section collapse in `src/walker/walker.cpp:3201`.
It cost 2.89 and 2.91 s. Query 34 attempted to exclude invalid shared
pointer escapes at lines 3763–3803 and exhausted memory. Suppressing
just the optional audit moved the same failure to query 33. Under a
3.5 GB address-space limit the two runs went from 30.32 and 30.28 s
to 28.06 and 28.23 s, but peak RSS rose from 2572 and 2569 MiB to
2817 MiB. This is one pair per input. Neither run returned a verdict.
Keep the admission obligation. Investigate why a shared pointer store
requires a global schedule proof before changing section scheduling.

## Reproduction

I used a fresh build and saved the bitcode passed to the verifier by
`vereda.py` with the LLVM 23 clang. Reuse exactly the same bitcode on
both sides. For the IR and induction tests the front end used
`--property-file "$SV/properties/unreach-call.prp" --unwind 1 --no-unwinding-assertions`.
For the queue inputs it used `--max-k-step 4`. I ran each pair on one
CPU in the range 20–29, with independent inputs in parallel. The order
was ABBA for the prefix comparisons and BAAB for the literal-text
experiment. Wall times exclude clang. The prefix stops are diagnostic
returns, with no verdict. The commands below show the binary arguments
and measurement wrapper. Use a separate output directory per input.

```sh
taskset -c "$CPU" perf stat -x , -e instructions:u -- /usr/bin/time -f '%e %M' \
  "$BIN" --unwind 1 --no-unwinding-assertions --entry main --property unreach-call \
  --witness witness.yml --dump-ir-only --dump-dir "$OUT" "$BC"
taskset -c "$CPU" perf stat -x , -e instructions:u -- /usr/bin/time -f '%e %M' \
  "$BIN" --property unreach-call --k-induction --max-k-step 2 "$BC"
VEREDA_TRACE_QUERIES=1 taskset -c "$CPU" perf stat -x , -e instructions:u -- \
  prlimit --as=3500000000 timeout 58 /usr/bin/time -f '%e %M' "$BIN" --max-k-step 4 "$BC"
```

With the literal-span, assembly index and replay diagnostics enabled,
all 275 tests selected by `ctest --test-dir build -R 'vereda/.*(asm|float_candidate|float_probe)'`
passed. The graph and admission experiments were disabled for this check.

Follow-up issues: none
