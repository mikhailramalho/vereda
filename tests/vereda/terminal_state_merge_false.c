// RUN: --unwind 5 --multi-property
// EXPECT: ^VERIFICATION FAILED$

// Terminal-state optimization must preserve earlier assertion failures.
#define BAD_CHECK
#include "terminal_state_merge.c"
