# Historical heap observations after loop retirement

At 974183b88 the 12 no-overflow tasks `uthash_{BER,FNV,JEN,OAT,SAX,SFH}_nondet_test1-{1,2}`
all stop in the first solver query of the depth-three inductive step.
They accumulate nondeterministic short values, then subtract them while
following the links. Plain incremental BMC completed four sampled tasks
in 0.50–0.51 seconds. Their complete base case is small.

The depth-one step detects an unsupported observation of a historical
heap object. A historical allocation site may represent several generations
whose bytes and lifetimes differ. The walker cannot interpret that
observation using just the site's identity. Retirement of a completed loop
then discards the saved steps. A fresh walk at depth three received no
candidate transition, so it could no longer signal the same refusal and
went on to encode the remaining property and missing-identity obligations.

Pass the transition to fresh deeper walks too. The walker already restricts
collection of header values to depth one. The depth-one policy for
abstract inner loops is unchanged. As in the original historical refusal,
a possibly unreachable observation can cost an induction proof. It cannot
establish safety. The unfinished walk remains inconclusive, carries a
mandatory cut in dumps and cannot resume. The reachable base continues to
check every property, including failures beyond the first few bounds.

## Measurements

Release builds with LLVM 23, ILP32, two logical CPUs per task, a 6 GiB
address-space limit and 60 seconds per run. Used vereda-wrapper.py with
no-overflow, --incremental-bmc and --k-induction. Query tracing was enabled.

| Tasks | Main | With change | Wrong |
| --- | --- | --- | ---: |
| 12 fixed-trip tasks | 12 timeouts | 12 TRUE by complete unwinding at bound 11 | 0 |
| Four variable-trip samples | 4 timeouts | 4 timeouts | 0 |

The 12 runs took 10.60 seconds in total after the change, with a median of
0.70 seconds and a maximum of 1.40 seconds. Peak RSS across those runs fell
from 1,183 MiB to below 56 MiB.

The variable-trip cases were FNV and SAX test4-3, JEN test4-1 and SFH
test2-2. In FNV test4-3 the base query at bound three still blocked the
first step. A 60-second perf record showed 24.48% of sampled cycles in
CaDiCaL propagation. A separate fixed-bound SMT dump at unwind nine
contained 44,703 ite, 13,528 store and 5,883 select expressions. These
programs also check a variable shift using a heap-resident bucket count.
The history change does not simplify those base queries.

A separate integration run included the concurrent relative-address IR
change, which is absent from this patch. Combining both changes solved
valid-memcleanup on BER, FNV and OAT test9-1 (FALSE), and OAT test9-2
(TRUE), in 7.21–8.21 seconds. FNV test4-3 no-overflow still timed out.

The 1,685 existing vereda/kinduction registrations gave 1,674 passes and
11 skips in 125.16 seconds. The new 32- and 64-bit runs both detect a real
invalid shift after the historical refusal. On the baseline both found
the bug but missed the new expectation for the depth-three refusal.

Follow-up issues: none.
