# Intel TDX slowdown investigation

The baseline is main at 3ccdf8fd9, including deferred free-order layout (#2304) and aligned separation (#2313). Measurements use LP64, k-induction, and the reach-error property, with at most three verifier processes and an 8 GB address-space cap. Results are local timing guides.

## Starting-base priority without an auxiliary array

Numeric pointer recovery must prefer a live observed object's start over another object's one-past address. The previous encoding constructed a store chain mapping observed bases to object IDs, then selected at the recovered address. The range decoder already visits exactly those objects. It now builds the same finite choice directly during that visit: for each exposed, observed, not possibly freed object, select its ID when its existence guard holds and its base equals the address. Later IDs take priority, matching the previous store chain. If no starting object matches, preserve the range decoder's original object and offset. Otherwise use the winning object and offset zero.

Expanding read-over-write at the single queried address removes the auxiliary array without restricting any layout. No pairwise separation constraints, source-memory choices, size equations, lifetime rules, property filters, or solver time heuristics change. The removed cache and its invalidation bookkeeping are unnecessary because the choice is built from the objects visited by each decode. Both paths skip absent objects and possibly freed starts. The original shortcut for fewer than two exposed observed objects is retained: without two such objects there is no starting-base versus one-past collision requiring priority. A direct proven match retains the original early-return behavior.

The C++ address regression now checks the complete numeric selector before installing contextual facts, at both pointer widths and both allocation orders. A separate conditional allocation case verifies both presence (starting object wins) and absence (the earlier object's one-past pointer remains). No C tests were added.

Initial primary-task measurement: profiled baseline 120.472 s total, 13.723 s summed walk, 104.673 s summed solve; candidate 39.952 s total, 14.149 s walk, 23.683 s solve. Both return FAILED / FALSE_REACH. Profiling reports 22.06% of cycles in SAT propagation; there are no lost samples. A second candidate run with SMT dumping takes 42.840 s total. This recovers most of the later solve cost but not the time before #2229.


## Historical primary task

| Case | Wall/total s | Walk s | Solve s | Verdict |
|---|---:|---:|---:|---|
| 08f97ef7a | 18.786 | 12.805 | 3.301 | FAILED |
| 436e1b19d | 36.196 | 16.847 | 16.179 | FAILED |
| fa0ffeafa | 35.824 | 16.803 | 16.148 | FAILED |
| 9ae5bae81 | 37.957 | 16.472 | 18.190 | FAILED |
| 715936ce2 | 84.572 | 16.283 | 65.224 | FAILED |
| 35f4c216b | 85.275 | 16.857 | 65.289 | FAILED |
| 7010738df | 111.362 | 16.457 | 91.658 | FAILED |
| 941c98507 | 104.173 | 15.253 | 85.821 | FAILED |

These INFO sums include induction retries. Unfinished queries have no completed solve-time line, so timeout sums are lower bounds. #2229 adds mostly solve cost; #2292 did not independently reproduce that step in this run. The grouped changes through 715936ce2 add substantial induction and final solve cost. #2284 is nearly neutral here; #2306 adds mostly solve cost.

Transition attribution on the primary task: #2229 adds 4.042 s walk and 12.878 s solve; #2292 is neutral in this run; #2290 adds 2.042 s solve with slightly less walk; the grouped changes through 715936ce2 add 47.034 s solve with unchanged walk; #2284 is neutral; #2306 adds 26.369 s solve with slightly less walk. The last historical build improves modestly. The retained change addresses the starting-base lookup array in the grouped increase; it does not isolate or eliminate the remaining exact-layout cost.

## Five-task comparison


`tdg_vp_enter__unexpected__cover_entry_havoc_object`

| Case | Wall/total s | Walk s | Solve s | Verdict |
|---|---:|---:|---:|---|
| history-08f97ef7a | 18.786 | 12.805 | 3.301 | FAILED |
| baseline | 125.759 | 13.211 | 108.700 | FAILED |
| final | 40.519 | 14.387 | 23.203 | FAILED |

`tdg_vp_enter__expected__cover_entry_havoc_object`

| Case | Wall/total s | Walk s | Solve s | Verdict |
|---|---:|---:|---:|---|
| history-08f97ef7a | 19.736 | 13.617 | 3.534 | FAILED |
| baseline | 146.155 | 13.182 | 128.958 | FAILED |
| final | 38.416 | 14.487 | 20.948 | FAILED |

`tdg_vp_enter__unexpected__safety_requirement_havoc_memory`

| Case | Wall/total s | Walk s | Solve s | Verdict |
|---|---:|---:|---:|---|
| history-08f97ef7a | 53.703 | 0.669 | 50.171 | SUCCESSFUL |
| baseline | 221.988 | 0.736 | 217.348 | SUCCESSFUL |
| final | 13.422 | 0.653 | 8.751 | SUCCESSFUL |

`tdg_vp_enter__invalid_input_gpa__cover_entry_havoc_object`

| Case | Wall/total s | Walk s | Solve s | Verdict |
|---|---:|---:|---:|---|
| history-08f97ef7a | 19.847 | 13.716 | 3.585 | FAILED |
| baseline | 143.804 | 12.896 | 127.474 | FAILED |
| final | 38.974 | 14.225 | 21.703 | FAILED |

`tdg_vp_enter__invalid_input_vmflag__cover_entry_havoc_object`

| Case | Wall/total s | Walk s | Solve s | Verdict |
|---|---:|---:|---:|---|
| history-08f97ef7a | 18.952 | 13.002 | 3.313 | FAILED |
| baseline | 111.373 | 12.275 | 96.292 | FAILED |
| final | 40.526 | 17.985 | 19.446 | FAILED |

## Primary repeats

| Case | Wall/total s | Walk s | Solve s | Verdict |
|---|---:|---:|---:|---|
| main-profile | 120.472 | 13.723 | 104.673 | FAILED |
| baseline-tdg_vp_enter__unexpected__cover_entry_havoc_object | 125.759 | 13.211 | 108.700 | FAILED |
| baseline-repeat-tdg_vp_enter__unexpected__cover_entry_havoc_object | 118.551 | 12.176 | 103.413 | FAILED |
| baseline-third-tdg_vp_enter__unexpected__cover_entry_havoc_object | 133.360 | 14.173 | 115.987 | FAILED |
| final-tdg_vp_enter__unexpected__cover_entry_havoc_object | 40.519 | 14.387 | 23.203 | FAILED |
| final-repeat0-tdg_vp_enter__unexpected__cover_entry_havoc_object | 40.697 | 14.633 | 22.962 | FAILED |
| final-repeat1-tdg_vp_enter__unexpected__cover_entry_havoc_object | 40.300 | 14.311 | 23.034 | FAILED |

## Other historical samples (60-second cap)


`tdg_vp_enter__expected__cover_entry_havoc_object`

| Case | Wall/total s | Walk s | Solve s | Verdict |
|---|---:|---:|---:|---|
| 08f97ef7a | 19.736 | 13.617 | 3.534 | FAILED |
| 436e1b19d | 38.095 | 17.964 | 17.145 | FAILED |
| fa0ffeafa | 41.967 | 17.780 | 21.098 | FAILED |
| 9ae5bae81 | 36.875 | 19.937 | 13.725 | FAILED |
| 715936ce2 | 60.006 | 16.570 | 35.472 | timeout/error |
| 35f4c216b | 60.006 | 16.224 | 34.050 | timeout/error |
| 7010738df | 60.009 | 16.128 | 35.457 | timeout/error |
| 941c98507 | 60.007 | 15.621 | 34.786 | timeout/error |

`tdg_vp_enter__invalid_input_gpa__cover_entry_havoc_object`

| Case | Wall/total s | Walk s | Solve s | Verdict |
|---|---:|---:|---:|---|
| 08f97ef7a | 19.847 | 13.716 | 3.585 | FAILED |
| 436e1b19d | 39.860 | 18.349 | 18.566 | FAILED |
| fa0ffeafa | 38.661 | 17.968 | 17.677 | FAILED |
| 9ae5bae81 | 34.147 | 15.538 | 15.831 | FAILED |
| 715936ce2 | 60.006 | 14.849 | 29.956 | timeout/error |
| 35f4c216b | 60.007 | 14.537 | 29.227 | timeout/error |
| 7010738df | 60.005 | 14.984 | 29.229 | timeout/error |
| 941c98507 | 60.007 | 15.875 | 33.308 | timeout/error |

`tdg_vp_enter__invalid_input_vmflag__cover_entry_havoc_object`

| Case | Wall/total s | Walk s | Solve s | Verdict |
|---|---:|---:|---:|---|
| 08f97ef7a | 18.952 | 13.002 | 3.313 | FAILED |
| 436e1b19d | 30.817 | 16.996 | 10.954 | FAILED |
| fa0ffeafa | 31.063 | 17.197 | 11.012 | FAILED |
| 9ae5bae81 | 33.959 | 16.155 | 15.014 | FAILED |
| 715936ce2 | 60.005 | 15.926 | 30.605 | timeout/error |
| 35f4c216b | 60.005 | 16.222 | 33.504 | timeout/error |
| 7010738df | 60.010 | 16.543 | 34.731 | timeout/error |
| 941c98507 | 60.007 | 16.561 | 33.576 | timeout/error |

## Compatibility and validation

| Case | Wall/total s | Walk s | Solve s | Verdict |
|---|---:|---:|---:|---|
| baseline 32_floppy | 155.693 | 74.763 | 80.298 | FAILED |
| candidate 32_floppy | 146.505 | 67.157 | 78.826 | FAILED |
| baseline 27_exStbFb | 3.604 | 0.667 | 2.708 | FAILED |
| candidate 27_exStbFb | 3.660 | 0.645 | 2.778 | FAILED |

exStbFb repeat measurements (no flags):

| Case | Wall/total s | Walk s | Solve s | Verdict |
|---|---:|---:|---:|---|
| baseline repeat 0 | 3.651 | 0.679 | 2.732 | FAILED |
| candidate repeat 0 | 3.798 | 0.649 | 2.883 | FAILED |
| baseline repeat 1 | 3.662 | 0.660 | 2.754 | FAILED |
| candidate repeat 1 | 3.769 | 0.643 | 2.874 | FAILED |

Including the first pair, exStbFb wall medians are 3.651 s main and 3.769 s candidate (+3.2%). The difference is within run-to-run noise on this machine. Floppy improves from 155.693 to 146.505 s in the single paired measurement.

Part 1: 100% tests passed, 0 tests failed out of 2293; Total Test time (real) = 140.64 sec; CHECK exit=0

Part 2: 100% tests passed, 0 tests failed out of 2293; Total Test time (real) = 136.97 sec; CHECK exit=0

Part 3: CHECK exit=-9; completed 2292/2293; unfinished return_address@run2; no completed-test failures

Part 4: 100% tests passed, 0 tests failed out of 2293; Total Test time (real) = 164.15 sec; CHECK exit=0

Guard mutation: 22 mutations in 478.247 s; 0 unnoticed or invalid; CHECK exit=0

The exact baseline return-address runner also times out at 280 s. Its final verdict remains unverified within this budget; the baseline and final absolute-path SMT dumps are byte-identical. The four-part suite therefore remains incomplete despite zero completed-test failures.

The historical-time acceptance target is not fully met: the four cover tasks remain about twice their pre-#2229 times. The primary unprofiled main wall times are 125.759, 118.551, and 133.360 s (median 125.759); final wall times are 40.519, 40.697, and 40.300 s (median 40.519), a 3.10-fold improvement. All five completed verdicts and property kinds match. No full-benchmark conclusion is drawn from this sample.

Follow-up issues: none
