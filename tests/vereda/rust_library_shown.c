// The flag restores Rust standard-library assignments.
// RUN: --show-library-states
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: value = 5;
// EXPECT: visible = 7;
// EXPECT: internal = 5;
// EXPECT: ^Assumption file /rustc/123abc/library/core/src/lib\.rs line [0-9]+ column [0-9]+ function helper thread 0$
// EXPECT: ^Assumption file /rustc/123abc/libraryish/user\.c line [0-9]+ column [0-9]+ function near_path thread 0$
#include "rust_library_states.h"
