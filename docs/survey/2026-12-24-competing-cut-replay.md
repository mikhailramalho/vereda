# Replay a competing loop after solving the ordinary base

Extending a symbolic loop before the first query made gcc_popcount_02
time out in the 300 s CI shard. The solver had to compare the result of
a deeply unrolled popcount with a builtin before it could try the next
base bound.

The ordinary walk now cuts these loops as on main. For the first
incremental sequential reachability base, remember integer inputs at a
competing cut. If the normal solver selects that cut, use its model to
try a private continuation with those inputs fixed. Fixing inputs can
avoid symbolic growth, but one model need not witness a later failure.
If the trial fails, let the solver vary the inputs on a separate walk
that extends only the selected header beyond the ordinary policy.

Both trials keep the existing prefix, symbolic growth, storage, and
unwind limits. They never change the retained base or prove safety.
A failed proposal, a missing model, or an unsupported replay leaves the
ordinary search in charge. The separate symbolic query still costs time
when a qualifying cut has no reachable error. No extra solver deadline,
iteration threshold or benchmark-specific condition was added.

## Measurements

Use LLVM 23 Release builds, main be7ba6702 and the revised PR based on
6273a6e95. Run the SV-Benchmarks tasks via vereda-wrapper.py with
--incremental-bmc --k-induction and the property file and width below.
For gcc_popcount_02 use the suite's --k-induction. Each task has a
300 s wall and 4 GiB address-space measurement limit. Times include
compilation and witness generation on a shared host.

One worker per build ran the same sequence on CPUs 20–29. Earlier
runs alongside native replay and regression testing varied substantially,
including 34.7 to 41.9 s for CWE121 and 40.5 to 49.3 s for uniq.
The table shows the repeat after that workload ended.

| Task | Check | Main (s) | Revised (s) | Result on both |
|---|---|---:|---:|---|
| gcc_popcount_02 | suite | 0.51 | 0.52 | FAILED |
| CWE121_Stack_Based_Buffer_Overflow__CWE129_fgets_22_good | memsafety 64 | 16.64 | 16.34 | SUCCESSFUL |
| uniq_3args_klee-sa_ko_654_csa_uaf | memsafety 64 | 20.91 | 20.00 | FAILED |
| CWE190_Integer_Overflow__int_connect_socket_add_65_bad | overflow 64 | 7.66 | 5.22 | FAILED |
| CWE190_Integer_Overflow__int_fgets_preinc_09_bad | overflow 64 | 4.43 | 4.04 | FAILED |
| CWE191_Integer_Underflow__int_connect_socket_multiply_04_bad | overflow 64 | 4.02 | 3.52 | FAILED |
| CWE191_Integer_Underflow__int_fgets_postdec_11_bad | overflow 64 | 4.72 | 5.52 | FAILED |
| CWE191_Integer_Underflow__int_fgets_predec_03_bad | overflow 64 | 4.31 | 4.62 | FAILED |
| uthash_OAT_nondet_test3-1 | memsafety 32 | 7.53 | 6.42 | FAILED |
| double_req_bl_0320 | unreach-call 32 | 2.74 | 2.91 | SUCCESSFUL |
| egcd3-ll_valuebound20 | overflow 32 | 23.69 | 23.96 | SUCCESSFUL |
| fermat1 | overflow 32 | 0.31 | 0.41 | FAILED |
| egcd2 | overflow 32 | 0.31 | 0.31 | FAILED |
| lcm1 | overflow 32 | 0.37 | 0.31 | SUCCESSFUL |

The 220 tests selected by incremental, replay, finite_state, folded,
alternative and esbmc/gcc_popcount_02 all passed without skips.

For the Combinations sample from the split-loop survey, use six workers,
ILP32, unreach-call, a 60 s measurement limit and 3200 MiB address space.
The 22 pals_lcr.N.1 + Problem12 cases with N from 3 to 7 still reached
the error at k=1 in 4.18–14.46 s. With only the fixed model they all
timed out. Conversely, the 25 pals_lcr.N_overflow + Problem12 cases
(N from 3 to 7 and labels 01, 02, 04, 05 and 09) all timed out on
the earlier PR in 30 s. All now reached the error at k=1 in 4.29–14.93 s.
The two trials therefore cover different cases.

For all 47 witnesses, check the task hash and recompile the original
source with GCC -m32 -O0 -g and a harness supplying the recorded inputs.
Every run consumed the inputs at matching source lines and reached
reach_error at the recorded target. A second instrumented run also
matched the ordered branch and input waypoints.

gcd_1+newton_2_5 proved in 1.97 s. Problem05_label40+token_ring.08.cil-1,
pc_sfifo_1.cil-2+token_ring.01.cil-1 and square_7+soft_float_5a.c.cil
still timed out.

Follow-up issues: none.
