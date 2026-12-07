// RUN: --property termination --unwind 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// The user-approved UB-free input policy covers UB erased by clang.
// This example is outside that policy's input domain; it pins the IR behavior.
int main(void) { (void)(1 / 0); while (1) {} }
