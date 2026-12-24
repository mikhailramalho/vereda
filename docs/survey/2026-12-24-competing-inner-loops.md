# Keep symbolic progress inside one enclosing loop

A separate solver query for a nested cut made factors and two drivers
slower. A single satisfying tuple could also miss the bug after a small
change to the input bounds. Remove that query and its private replay.
The independent-path replay still waits for an ordinary base model.

During sequential reachability checking the walker already counts cuts.
If that count rose after entering an enclosing loop and before entering
this inner loop, another path in the same cycle is incomplete. Extending
the inner loop can expose the check after the outer loop. Keep its
inputs symbolic, retain every claim, stop if it introduces a fresh
symbol or another cut, and charge the existing prefix, growth and
storage allowances. No extra solver call, guessed input, or new bound
is involved. A previous cut elsewhere in the function is insufficient.
The induction hypothesis and explicit unwind limits remain unchanged.

This changes which checks the first query sees. It can still cost time
on safe loops. In exploratory builds, applying the change to instrumented
overflow checks too raised egcd3-ll_valuebound20 from 36 to 83 seconds.
Requiring every assertion to fold before extending instead left two
egcd2 cases unsolved at 180 seconds. Keep the change in the same
reachability scope as the independent path search.

## Reproduction

Compare LLVM 23 Release builds against main de6100ef6. Use
vereda-wrapper.py -p properties/unreach-call.prp --arch 32 TASK
--incremental-bmc --k-induction with the C files in nla-digbench-scaling.
For the LCM variants replace both 65535 caps with 100 or both >= 1
assumptions with >= 2. Main and the build just removing nested replay
each reached the 28 s comparison limit on all 14. Give the proposed
build up to 240 s to determine which deeper bounds still finish.
These are measurement limits only. The unequal windows do not establish
a speedup on cases taking more than 28 s. Five workers on a shared host
measured wall seconds including compilation.

| Task | Revised seconds |
|---|---:|
| egcd2-ll_unwindbound100 | 53.83 |
| egcd2-ll_unwindbound20 | 7.02 |
| egcd2-ll_unwindbound50 | 9.92 |
| fermat1-ll_unwindbound10 | 1.62 |
| fermat1-ll_unwindbound100 | 2.01 |
| fermat1-ll_unwindbound20 | 0.51 |
| fermat1-ll_unwindbound5 | 1.52 |
| fermat1-ll_unwindbound50 | 1.12 |
| lcm1_unwindbound100 | 3.25 |
| lcm1_unwindbound100_cap | 1.82 |
| lcm1_unwindbound100_min | 2.43 |
| lcm1_unwindbound50 | 1.11 |
| lcm1_unwindbound50_cap | 1.21 |
| lcm1_unwindbound50_min | 1.21 |

All 14 reached the error. Check the original task hash in each witness,
supply its two integer inputs to a native gcc -m32 -g -O0 build of the
source and use addr2line to verify the caller of reach_error. All 14
consumed both inputs and reached the indicated assertion.

## Controls

Use the same flags with --arch 64 and the YAML inputs for the first
three rows. The others use the prior competing-cut survey commands.
All verdicts matched. Wall times are single samples under variable
host load.

| Control | Main | Revised |
|---|---:|---:|
| factors_valid_64bit_number_cover_target | 1.99 | 2.57 |
| mem2mem_testdev | 6.46 | 6.60 |
| m0_drivers-media-radio-si4713-i2c-ko--111_1a--064368f-1 | 16.69 | 17.82 |
| gcc_popcount_02 | 0.72 | 0.52 |
| CWE121_Stack_Based_Buffer_Overflow__CWE129_fgets_22_good | 21.97 | 17.23 |
| uniq_3args_klee-sa_ko_654_csa_uaf | 23.89 | 19.21 |
| CWE190_Integer_Overflow__int_connect_socket_add_65_bad | 8.45 | 5.88 |
| CWE190_Integer_Overflow__int_fgets_preinc_09_bad | 6.14 | 3.61 |
| CWE191_Integer_Underflow__int_connect_socket_multiply_04_bad | 5.44 | 3.11 |
| CWE191_Integer_Underflow__int_fgets_postdec_11_bad | 7.03 | 3.91 |
| CWE191_Integer_Underflow__int_fgets_predec_03_bad | 6.42 | 4.01 |
| uthash_OAT_nondet_test3-1 | 9.92 | 5.71 |
| double_req_bl_0320 | 3.71 | 2.71 |
| egcd3-ll_valuebound20 | 36.37 | 26.55 |

The 47 PALS combinations from the competing-cut survey still reached
the error at k=1. Native replay matched the input sites, branch
waypoints and target locations. All 224 selected CTests passed without
skips, including both widths of the new enabled and disabled cases.

Follow-up issues: none.
