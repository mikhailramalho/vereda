# Input replay for nested cuts

A loop that tests its condition in the header has a special cut. The
walker executes the header and exits, then cuts the edge into the body.
The earlier continuation logic ran after that path had returned. It
therefore recorded no inner continuation in the ten scaling cases.

An inner cut can hide the exit from the enclosing loop, leaving a hard
query over only the intermediate assertions. Waiting for the base to
produce a cut model was too late on Fermat. Extending every competing
path before that query previously made gcc_popcount_02 time out.

Record eligible cuts before choosing the header path. Only when two
different headers still have open cuts, including an inner one, ask for
one model of the disjunction of eligible inner cuts on the initial
sequential reachability base. With one header the normal schedule
already advances it directly. Order the alternatives from the latest
visited continuation back toward the start of the walk. This affects
model choice, not soundness. In the experiment, visiting earlier cuts
first missed both LCM errors. Visiting the later cuts first selected
16384 and 32769, which exposed both.

Only a concrete input replay runs ahead of the ordinary checks. It
must verify an actual failure. A miss leaves the full symbolic checks
and bound schedule in force. Independent paths still wait for the
ordinary verdict. The additional cut query can cost time on safe nested
programs. There is no new depth threshold or solver deadline.

## Reachability results

Use Release builds with LLVM 23.1.6 and Bitwuzla 0.11.1. From the
SV-Benchmarks c directory run vereda-wrapper.py -p properties/unreach-call.prp
--arch 32 nla-digbench-scaling/TASK.c --incremental-bmc --k-induction
with a private witness directory per task. The earlier policy is
f6ab125d4 merged with 6273a6e95 (the native test stdin change).
The previous replay is 11105e52d. Wall limits for measurement only
were 150 s for the earlier policy and revised build and 35 s for
11105e52d. Each column used five workers on a shared machine. Results
are single observations in seconds including the frontend.

| Task | Earlier policy | Previous replay | Revised |
|---|---:|---:|---:|
| fermat1-ll_unwindbound5 | 0.719 | timeout | 1.024 |
| fermat1-ll_unwindbound10 | 1.013 | timeout | 1.015 |
| fermat1-ll_unwindbound20 | 3.32 | timeout | 1.02 |
| egcd2-ll_unwindbound20 | 2.723 | timeout | 0.312 |
| lcm1_unwindbound50 | 0.813 | timeout | 0.31 |
| lcm1_unwindbound100 | 2.314 | timeout | 0.311 |
| egcd2-ll_unwindbound50 | 9.933 | timeout | 0.31 |
| fermat1-ll_unwindbound50 | 30.648 | timeout | 0.922 |
| fermat1-ll_unwindbound100 | timeout | timeout | 1.009 |
| egcd2-ll_unwindbound100 | timeout | timeout | 0.408 |

All ten revised runs reached the error at k=1. For each witness verify
the input hash, compile the original source with gcc -m32 -g -O0 and a
harness supplying the recorded integer inputs, then check the caller
of reach_error with addr2line. All ten consumed both inputs and reached
the recorded line.

On the eleven reported controls, use the previous replay and revised
builds side by side with one worker each. Follow the commands and
properties from the competing-cut replay survey. Times include
concurrent builds or tests on this shared host. All verdicts matched,
all finished, and none entered the nested replay.

| Task | Previous (s) | Revised (s) |
|---|---:|---:|
| gcc_popcount_02 | 0.52 | 0.52 |
| CWE121_Stack_Based_Buffer_Overflow__CWE129_fgets_22_good | 16.84 | 18.05 |
| uniq_3args_klee-sa_ko_654_csa_uaf | 22.98 | 18.77 |
| CWE190_Integer_Overflow__int_connect_socket_add_65_bad | 8.24 | 7.03 |
| CWE190_Integer_Overflow__int_fgets_preinc_09_bad | 5.43 | 4.74 |
| CWE191_Integer_Underflow__int_connect_socket_multiply_04_bad | 5.93 | 6.24 |
| CWE191_Integer_Underflow__int_fgets_postdec_11_bad | 7.43 | 7.54 |
| CWE191_Integer_Underflow__int_fgets_predec_03_bad | 5.15 | 5.73 |
| uthash_OAT_nondet_test3-1 | 10.93 | 10.64 |
| double_req_bl_0320 | 6.42 | 4.83 |
| egcd3-ll_valuebound20 | 30.16 | 31.06 |

The same 47 PALS combinations as in the competing-cut replay survey
still used the independent continuation and reached the error at k=1.
Native ILP32 replay again matched all input sites, ordered branch
waypoints and targets. The 226 selected incremental, replay, finite
state, folded, alternative and popcount regression tests passed with
no skips. This includes the three new controls at both widths.

Follow-up issues: none.
