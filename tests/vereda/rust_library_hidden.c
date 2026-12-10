// Rust standard-library assignments are hidden while the caller is retained.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: value = 5;
// EXPECT: visible = 7;
// EXPECT: ^Assumption file /rustc/123abc/libraryish/user\.c line [0-9]+ column [0-9]+ function near_path thread 0$
// EXPECT-NOT: ^Assumption file /rustc/123abc/library/
// EXPECT-NOT: internal =
#include "rust_library_states.h"
