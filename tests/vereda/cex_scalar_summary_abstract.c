// RUN: -m32 --entry g --ub-signed-overflow-check --ub-shift-check --ub-float-cast-overflow-check --max-k-step 2
// RUN: -m64 --entry g --ub-signed-overflow-check --ub-shift-check --ub-float-cast-overflow-check --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[SCALAR REPLAY\] First overflow at iteration [1-9][0-9]*
// EXPECT-NOT: ABSTRACT SUMMARY
// EXPECT: ^  prod = 0;
// EXPECT: g\.arithmetic-overflow\.1
// EXPECT: arithmetic overflow on add
// EXPECT: ^  prod = [1-9][0-9]*;
#include "../esbmc-k-induction/github_5188_bounded.c"
