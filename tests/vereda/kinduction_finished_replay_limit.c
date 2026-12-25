// RUN: -m32 --property unreach-call --k-induction --incremental-bmc --k-step 2 --max-k-step 14 --no-scalar-reachability
// RUN: -m64 --property unreach-call --k-induction --incremental-bmc --k-step 2 --max-k-step 14 --no-scalar-reachability
// EXPECT: Checking base bound k = 13 during finished loop replay
// EXPECT: ^VERIFICATION UNKNOWN
// The stride stops the reachable prefix before the failing iteration.
// A nonterminal replay must return to the pending inductive step.
#include "kinduction_finished_replay_false.c"
