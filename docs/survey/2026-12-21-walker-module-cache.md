# Share static analyses across base and induction walks

The driver keeps an incremental step per induction header. Each one used
to own a dominator tree, LoopInfo and potentially ScalarEvolution for the
entire entry function. Keeping N steps alive for N sequential loops can
keep N copies of that graph alive. Restarting a nonresumable base or
dropping an induction candidate could also rebuild the same analysis.

The driver now owns a walker cache for the prepared module. It supplies
it to the base case, induction steps and witness rechecks, and clears it
before releasing the IR early. Independent modules and scalar transition
probes retain private analyses. Parallel induction workers inherit a
process-local copy when the driver forks.

- Partition by entry function, property, assertion setting, thread model,
  initialization checks, pointer checks and multi-property mode. These
  determine the points-to graph, what counts as a check in a summary,
  which loops can be pruned, and what pointer comparisons can observe.
- Keep the target library implementation alive through destruction of
  the loop analyses that reference it. Share static capture, observation
  and header-write facts alongside the per-function graphs.
- Keep solver terms, memory, traces, candidates and checkpoints private.
  A failed iteration probe can depend on symbolic state, so the decision
  to retry a remainder stays local. Bound-specific work estimates stay
  local too. This avoids growing the shared cache with the number of
  bounds.

## Scaling the sequential induction test

Release builds of main `2d7392d81` and the patch used LLVM 23.1.6,
camada 0.27 and CPUs 20–29. The following generator scales the existing
sequential-loop test to N independent loops. Each has a reachable exit
at exactly its own limit because the increment is zero or one. Every
assertion should hold. Both builds use `./vereda -m32 --k-induction
--max-k-step 4 case.c` with the same generated file.

```python
print("extern unsigned __VERIFIER_nondet_uint(void);")
print("extern void __VERIFIER_assert(int);")
print("int main(void) {")
for bound in range(N + 200, 2*N + 200):
    print("{unsigned i=0;while(i<%d)i += __VERIFIER_nondet_uint() & 1; "
          "__VERIFIER_assert(i==%d);}" % (bound, bound))
print("}")
```

Under the regression suite's 4 GiB address-space limit and 300 s
external timeout, these are paired end-to-end runs. Memory is the peak
reported by Vereda in MB. The memory limit covers virtual address space,
so peak resident memory at failure can be below 4 GiB. Wall time varied
with machine load.

| Loops | Main peak | Patch peak | Main wall, s | Patch wall, s | Result |
| ---: | ---: | ---: | ---: | ---: | --- |
| 100 | 394 | 311 | 5.30 | 4.59 | Both proved at k=1 |
| 200 | 1215 | 908 | 29.28 | 27.22 | Both proved at k=1 |
| 350 | 3221 | 2540 | 125.09 | 113.16 | Main exhausted memory at step 334. Patch proved at k=1 |

The 200-loop pair retired 68.26 and 65.23 billion user instructions
respectively. A first run of the 350-loop case also exhausted memory on
step 334 on main, and succeeded at 2541 MB on the patch. At 400 loops
both builds ran out of memory, on step 254 and 383 respectively. Each
step still needs its own solver and symbolic state.

## SV-Benchmarks controls

The December 21 nightly, run 50742727598, supplied cases with repeated
base walks or multiple induction steps. The wrapper used
`--incremental-bmc --k-induction` with each original property and width.
Wall measurements include compilation and the wrapper. Retired user
instructions come from `perf stat -e instructions:u`.

Means over two pairs (main, patch, patch, main) are shown as
main / patch. All cases use unreach-call except the HACL memory-safety
control. Other builds and tests ran concurrently.

| Task | Width | Wall, s | Billion instructions | Both verdicts |
| --- | ---: | ---: | ---: | --- |
| btor2c-lazyMod.paper_v3 | 64 | 11.83 / 11.18 | 20.54 / 20.49 | TRUE |
| Hacl_Curve25519_51_fixed | 64 | 9.76 / 9.97 | 18.32 / 18.18 | TRUE |
| aws_hash_callback_c_str_eq_harness | 64 | 6.48 / 6.69 | 14.57 / 14.57 | TRUE |
| aws_hash_table_init_unbounded_harness | 64 | 3.59 / 3.58 | 6.78 / 6.77 | TRUE |
| hardness_operatoramount_amount10_file-178 | 32 | 2.30 / 2.30 | 6.73 / 6.72 | TRUE |
| softsign_w64_r2_case_1_unsafe | 32 | 7.37 / 8.35 | 19.91 / 19.89 | FALSE_REACH |
| cir2c-esbmc_list_list_merge-2 | 64 | 6.51 / 6.36 | 12.21 / 12.07 | TRUE |

These controls show little change in instruction counts and no new
nightly verdict. Softsign had the largest relative wall difference.
Repeating on CPU 28 as the suite finished gave 6.28 / 6.89 s. After the
suite, reversing the order on CPU 23 gave 5.58 / 5.38 s and 64 / 66 MB.
The speed difference did not persist across runs. The benefit measured
here is memory saved when the driver retains many distinct steps.

Follow-up issues: none
