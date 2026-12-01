# Avoid array model construction for reads written on both paths

Issue #666 arose while testing selective known-byte flushing (#578). The FIFO prototype reduced walking time on array-industry-pattern/array_ptr_single_elem_init-2 but exceeded 120 CPU seconds while printing the counterexample. Profiling and a debugger put the cost in Bitwuzla array model construction/canonicalization beneath Model::reaches -> getBool. Main itself completed the task.

## Exact query and fix

Instrumenting model queries identified the stalled Boolean AND and captured its 26 MiB expression. Its first operand reads the same index written in both arms of an array choice. In simplified form the read is:

```
select(ite(g, store(a, i, x), store(b, i, y)), i)
```

It is exactly ite(g,x,y), even when a and b differ and i, x and y are symbolic. Each arm's most recent store wins at precisely that index. There are no assumptions about other indices, model values or path facts. The old constant-index reader looked through both arms but folded only when their read values were equal; here one arm holds 1 and the other 0. Bitwuzla consequently received a scalar guard containing a choice over a long store chain and constructed an array model during evaluation.

Terms::uncached now checks the two immediate stores and returns their value choice when both index terms match the read index. This is a fixed-size structural match, not a scan through the arrays or general distribution over choices. It changes no model-query API and retains no walk metadata. The existing top-store lookup is reused so ordinary reads gain no extra lookup. Temporaries preserve operand references before ite can build further terms.

The earlier model-reader experiments were discarded. Guard shortcuts could not inspect terms after releaseWalkTables removed their operation tables; retaining Boolean connective metadata alone also did not remove the array query. The targeted read-over-write fold resolves the expensive expression while walking, before those tables are released. No solver or camada changes are needed for this reproducer; no incorrect Bitwuzla answer was observed.

## Correctness and coverage

The store_reads unit test covers constant and symbolic indices, different backing arrays and arbitrary stored values, mismatched indices requiring fallback, and comparisons of 1/0 reads that fold to the guard. Solver checks compare the result with independently constructed raw array reads. The parent-linked test fails its new structural assertion; the fixed test passes.

The source regression uses a noinline byte-writing helper on two branches and checks the selected value, with its inverted failing counterpart, on 32- and 64-bit targets. The safe case retains one check on the parent and none with the fold. A byte-backed int version retains one check because only the final byte is an immediate store; #668 tracks that separately.

All 1,259 Vereda tests passed (67.69 s), and the imported sample registered 164 tests with no failures (12.93 s). A first Vereda run concurrent with the timing workload hit the runner unit test's artificial 0.5-second mock timeout; the final full run passed without changing that test.

## Complete-run measurements

Base is main 42abe5e9, RelWithDebInfo, LLVM 23.1.6, camada 0.26 and the shared mimalloc 3.7.0 sources. SV-Benchmarks is f3feef51, using each task's preprocessed ILP32 input, incremental BMC and unreach-call. Immutable binaries run on exclusive cores 4-10, three repetitions with the base/head core assignment rotated, under a 120/125 CPU-second limit, 6 GiB address space and a 256 MiB per-output-file limit. All work stays on cores 0-39. These runs include complete textual counterexamples.

| Task / configuration | Median CPU s | Median wall s | Peak MiB |
| --- | ---: | ---: | ---: |
| array_ptr_single_elem_init-2, main | 26.98 | 29.48 | 1679 |
| array_ptr_single_elem_init-2, main + fold | 27.86 | 29.77 | 1679 |
| array_ptr_single_elem_init-2, FIFO + fold | 15.86 | 17.87 | 1344 |
| copysome1-1, main | 21.20 | 22.90 | 1417 |
| copysome1-1, main + fold | 21.27 | 22.65 | 1417 |
| copysome1-2, main | 28.66 | 30.92 | 1591 |
| copysome1-2, main + fold | 28.74 | 30.50 | 1591 |

FIFO without the fold exceeded 120 CPU seconds in #578; its complete counterexample now finishes in every repetition. The fold alone is treated as neutral on the unchanged-main tasks, not as a general speedup. The FIFO memory and walking improvements belong to the separate #578 experiment and are not attributed to this fold. Its immutable reproduction binary was built before the final source cleanup that reuses the initial node lookup; the same read-over-write rule was used, without model-reader changes.

All nine counterexample sections of array_ptr_single_elem_init-2 (three repetitions each of main, main plus fold and FIFO plus fold) are byte-for-byte identical: 95,734,234 bytes, SHA-256 79c29bb56516e71d42f69e1f8cc29d6f36e23be6bf5b2be7e3d054e915a02087. They report the same all-zero nondeterministic inputs. Compiling the original fixture with a nondeterministic function returning zero reproduces its assertion failure natively, with core dumps disabled.

The regression performance sample reported no regressions: store-chain wall 15.08 to 14.24 s, github_302 9.48 to 9.11 s, lib_expf_false 7.63 to 7.30 s, lib_sinf_false 7.35 to 7.27 s. These individual measurements are not used to claim unrelated speedups. Raw runs, captured query and rejected experiments are under /tmp/claude-1000/agent-666/work/measure.

Follow-up issues: #578 requires remeasurement of selective flushing now that this blocker is removed; #668 tracks byte-backed word reads through short store suffixes.
