# Reuse stable interval transfers

## What changes

The interval candidate producer used to transfer every block in each ascending round and both descending rounds. An acyclic function with no internal calls and some reachable state typically paid for four complete transfers.

The first round still visits every block. Later rounds keep the existing reverse postorder. A block reached by a retreating edge is always revisited, so a skipped block can only have reachable predecessors earlier in that order. The same holds for definitions used from another block, including PHI inputs on those edges. The arguments and entry state are fixed for this invocation. When an earlier transfer changes either a value or an outgoing environment, the remaining suffix runs in full. Watching only the environment would miss SSA values read from the separate value table.

There are two more sources of work. A call can see a different shared summary after another call, so a block that reached a defined callee runs again. A previously reached block with no remaining path keeps its outgoing state during ascent and must run on descent to drop that state. Header widening, thresholds, narrowing, predecessor join order and interprocedural iteration are unchanged. The schedule is local to each function analysis. This avoids retaining a dependency graph or transfer cache across calls.

## Measurements

Compared GCC Release builds with LLVM 23 against d403524df on CPUs 30–39, on a shared host. For each ECA RERS 2012 input Problem01_label20.c through Problem12_label20.c, I saved the prepared module with Vereda's `-m32 --property unreach-call --incremental-bmc --k-induction --dump-ir-only`. A local harness parsed the same module for each build and timed three independent calls to `intervalCandidates` on main with `unreachCall` enabled. The table gives median process CPU seconds within that function. All twelve ordered candidate lists matched, including all 176 descriptions and their function and header names.

| Problem | Main | Reuse |
| --- | ---: | ---: |
| 05 | 0.781 | 0.342 |
| 06 | 1.109 | 0.473 |
| 07 | 9.306 | 3.764 |
| 08 | 11.227 | 5.501 |
| 09 | 19.816 | 8.843 |

A separate counter immediately before predecessor collection on Problem07 counted 3,765,261 visits on main and 942,175 with reuse. The harness peak RSS was about 752 MiB on both. The run produced the same 13 interval candidates. These measurements exclude correctness witness declaration collection.

In alternating order after the regression run, I timed the front end from process launch to the first `Walking inductive step k = 1` message, with the same flags except `--max-k-step 1` in place of `--dump-ir-only`. Problem07 took 15.10 and 15.15 seconds on main, 11.03 and 11.10 seconds with reuse. These runs stopped at that message.

## Validation

The native test changes a callee's return summary with a second call to it and checks that an earlier SSA result, used after another block, reflects the change. I also compared 250 generated nested-loop IR programs with calls, branch constraints, PHIs and wrapped eight-bit arithmetic. The candidate descriptions agreed.

With `--k-induction --incremental-bmc --max-k-step 1 --dump-smt-too`, 43 emitted SMT files matched byte for byte across 25 paired runs. These covered eleven interval and nested-loop controls at both widths and the 32-bit Problem01, Problem03 and Problem07 label20 inputs. Both Problem07 runs reached the step but timed out after 35 seconds. Only the base query was emitted for this pair. This experiment measures progress to induction and establishes no new verdict.

Focused CTest covering induction, candidate generation, interval analysis, recursion and related checks had 2,380 passes, 310 skips and no failures.

Follow-up issues: none
