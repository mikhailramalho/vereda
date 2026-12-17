# Threaded calls, mutex lifetime and symbolic barriers

For #2072, I compared bde59d92a with the extended sequentially consistent
encoding on 13 ReachSafety-Concurrency cases at 100 seconds per case.
I used unreach-call and each task's declared data model. All 13 have
correct verdicts in the ESBMC Concurrency results from run 49031572327.
The sample covers examples from all five groups plus a single-thread
control. It does not measure the entire 44-task gap.

The baseline returned UNKNOWN on 12 cases. Nine now agree with ESBMC.
Times below are Vereda's total seconds, rounded to two decimal places.

| Case | Verdict | Seconds |
| --- | --- | ---: |
| char_generic_nvram_read_nvram_write_nvram | false | 46.13 |
| time_var_mutex | true | 0.33 |
| race-1_2-join | false | 0.31 |
| bigshot_s | true | 2.59 |
| 13-privatized_25-struct_nr_true | true | 0.22 |
| 13-privatized_67-pthread_cond_wait_true | false | 0.05 |
| unreach-reachable-capacity-input-function | false | 0.08 |
| unreach-reachable-capacity-input-scanf | false | 0.24 |
| unreach-reachable-capacity-input-worker | false | 0.09 |

The control unreach-reachable-capacity-input-single remained false.
Both race-2_3-container_of and 28-race_reach_45-escape_racing still
return UNKNOWN. They share automatic storage with a worker, including
a mutex inside a record in the first case. In stack-2 the walk now
gets past puts but hits the time limit at bound three.

A shared function pointer receives its value when the solver links reads
to writes. The walker records the guard of each unresolved call and stops
that prefix. The final admission query must prove every such guard
unreachable. A reachable null callback therefore still prevents a proof.

Mutex destruction reads the owner and requires an unlocked mutex with no
later attempt in any schedule. A single-field wrapper may occupy the same
opaque storage as the mutex. The barrier count stays symbolic through
ticket grouping and serial participant selection after a positivity proof.

The walker runs the ordinary puts and strcpy models. Preserving strcpy
through optimization keeps its byte operations visible to other threads.
The model treats sleep as a scheduling delay without signal delivery.
It accepts unused scalar printf output and uses the existing integer
scanf summary for private destinations with a constant format.
Regression cases exercise invalid destruction, reachable and unreachable
dispatch, shared input rejection and barrier progress at varying counts.

Follow-up issues: #2075
