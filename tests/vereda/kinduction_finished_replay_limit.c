// RUN: -m32 --property unreach-call --k-induction --incremental-bmc --k-step 2 --max-k-step 14 --no-scalar-reachability
// RUN: -m64 --property unreach-call --k-induction --incremental-bmc --k-step 2 --max-k-step 14 --no-scalar-reachability
// EXPECT: ^VERIFICATION UNKNOWN
// The stride stops the reachable prefix before the failing iteration.
// A failure in the step alone cannot supply a reachable counterexample.
#include "kinduction_finished_replay_false.c"
