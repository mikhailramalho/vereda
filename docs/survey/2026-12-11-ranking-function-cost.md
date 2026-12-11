# Ranking: pay for the function once (#1313)

The accepted-loop probe has M sequential loops in `main`. Each starts an
unsigned `i` at 10000 and executes `while (i > 1) { s = s * 3 + i;
i -= __VERIFIER_nondet_int() ? 1 : 2; }`, with unsigned `s` live in the
return. Every continuing iteration strictly decreases `i` without wrapping;
the nondeterministic decrement prevents SCEV from supplying the count.
The output explicitly confirms a linear ranking proof. M is 250, 500, 1000,
and 2000. Run the front end with the termination property and `--unwind 2`.
The main baseline is the unmodified worktree HEAD, 4efb5fc4, built with the
requested LLVM 23 configuration. All commands and children use CPUs 0–19.

The source can be regenerated with:

```python
from pathlib import Path
for m in (250, 500, 1000, 2000):
    text = "extern int __VERIFIER_nondet_int(void);\nint main(void) { unsigned s=1;\n"
    for j in range(m):
        text += (f"unsigned i{j}=10000; while(i{j}>1) {{ s=s*3+i{j}; "
                 f"i{j}-=__VERIFIER_nondet_int()?1:2; }}\n")
    Path(f"probe-{m}.c").write_text(text + "return s & 255; }\n")
```

## Measurements

The initial runs overlapped the build and termination sweep. They establish
which changes help, but the seconds are guides on this loaded machine.

| M | main | lazy inputs | shared analyses and metadata |
|---|---:|---:|---:|
| 250 | 5.85 s | 4.50 s | 3.68 s |
| 500 | 23.64 s | 11.18 s | 6.79 s |
| 1000 | 67.16 s | 22.56 s | 16.91 s |
| 2000 | 153.35 s | 67.07 s | 29.20 s |

A final serial repeat, alternating main and changed at each size after all
builds and test campaigns, gives:

| M | main wall | changed wall | main CPU | changed CPU |
|---|---:|---:|---:|---:|
| 250 | 7.08 s | 3.10 s | 4.90 s | 3.08 s |
| 500 | 11.06 s | 6.00 s | 11.01 s | 5.96 s |
| 1000 | 34.33 s | 12.74 s | 34.16 s | 12.66 s |
| 2000 | 133.53 s | 26.56 s | 132.99 s | 26.41 s |

The changed wall time grows 1.93x, 2.13x and 2.08x per doubling, versus 3.89x
for main's last doubling. At M=2000 the final binary is 5.03x faster.

`perf record -F 99 -g` on the main binary at M=1000 collected 4128 samples.
Self samples include symbol creation (6.38%), scalarLoopTransition (5.55%),
allocation (4.50%), assumption-cache scanning (3.10%), the total-integer audit
(2.82%), LoopInfo analysis (2.18%), and solver cache destruction (1.88%).
Frame-pointer stacks are incomplete in this optimized build, so these are
self costs, not reliable inclusive percentages. User-space symbols resolve;
the sandbox restricts kernel symbols.

## Exact input binding

Previously each scalar transition bound every outside integer instruction
and argument before walking the loop. `Encoder::value` now performs the same
binding on its first read, scoped to that transition, through both `value()`
and the walker's nullable `bound()` lookup. Inside values remain nullable.
This includes SCEV start and bound reads with no direct loop operand. Repeated reads return the
same symbol, including across path binding rollback: a transition-local
binding cache retains their identity. Bindings left by a preceding encoder
use are forgotten on first read, just as the eager scalar setup overwrote
them. Explicit expansion updates the transition-local binding, so its total
SSA identities remain available. Constants keep their existing semantics.
Instructions inside the loop still require execution and are never silently bound as inputs.
The existing expansion of total outside SSA identities remains unchanged:
phis, calls and loads are arbitrary roots, including outer phis on re-entry.
A scope guard restores the encoder's policy on normal and exceptional exits.
Only unused roots disappear, so this changes neither the transition relation
nor the ranking candidate order or proof obligations, up to symbol renaming.

## Shared analyses

`proveLoop` receives the prover's DominatorTree, LoopInfo, and Loops/SCEV.
A per-function ranking context lends them to both the scalar transition and
the single-loop prefix walk. The walker builds its region lists and loop
numbers once in that context. Its total-function audit is cached too, and
entry-guard discovery scans the cached acyclic conditional branches instead
of every block for every loop. Each walk still has fresh terms, bindings,
facts, memory, arrivals and traces; the shared data contain no symbolic state.
The original function is unchanged throughout these callbacks. Standalone
ranking clients retain an owning fallback.

## Rejected solver reuse

One solver per function with push/pop around every loop was measured as a
separate third change. Even with fresh Terms, Encoder and Memory per loop,
M=250 took 25.47 s and 218 MB, and M=500 took 63.74 s and 324 MB, versus
3.68 s and 6.79 s with shared analyses and fresh solvers. Reusing the backend
retains query state and terms across the loops and is counterproductive here.
This change is rejected under the instruction to retain only improvements.
Creating a solver per loop is a constant per-loop cost, so retaining it does
not restore the removed function-times-loop scans. No time or size switch is
introduced.

## Validation

All 2657 termination tasks ran with both binaries, each YAML's data model
(808 LP64, 1849 ILP32), termination.prp, `--incremental-bmc --k-induction`,
30 seconds and at most 20 concurrent tasks. Main gave 1294 SUCCESSFUL,
187 FAILED, 68 UNKNOWN and 1108 timeouts. The changed binary gave 1297
SUCCESSFUL, 187 FAILED, 68 UNKNOWN and 1105 timeouts. No definitive answer
was lost or contradicted the task metadata. The only differences were three
timeouts becoming correct successes; the other 2654 verdicts are identical.
Campaign loads differed, so these three gains are not isolated timings.

The list contains 22 witness-validation descriptors with a C input and a
witness YAML. Both initial runs rejected the extra positional input. These
cases were rerun as program-termination checks: omit `witness_input_file`
and use the program truth in `additional_information.verification`, rather
than the top-level witness-validity truth. Both binaries give 5 successes,
10 failures and 7 timeouts; these corrected results are included above.
Validating those witnesses themselves is a separate unsupported mechanism.

All 48 runs of the existing ranking re-entry, bounded re-entry, inner,
outer, sequential and refuted-candidate regressions agree between main and
the final binary in both data models. New unit assertions cover nullable
outside reads absent from loop operands, stale bindings, rollback identity,
explicit expansion and refusal to invent inside values. Repeated shared
analyses retain both the guarded proofs and the old refusals.

Both requested CTest halves pass: 0 failed out of 2081 in 96.69 seconds,
and 0 failed out of 2080 in 120.35 seconds (five skipped runs altogether).
The five focused unit checks also pass in 23.74 seconds.
The C probes are also compiled natively with clang's address and undefined
behavior sanitizers and a deterministic definition of the verifier input.
They terminate without sanitizer reports. Leak detection alone is disabled
because the sandbox blocks LeakSanitizer's ptrace operation.

Follow-up issues: none. One solver per function was measured and was slower, so each loop keeps its own; the survey records why.
