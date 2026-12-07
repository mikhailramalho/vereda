// RUN: --unwind 2 --multi-property
// EXPECT: FAILED       \[count.assertion.1\].* unwinding assertion loop 0
// EXPECT-NOT: recursion unwinding assertion
// EXPECT: ^VERIFICATION FAILED$
unsigned count(unsigned n) { return n ? count(n - 1) : 0; }
int main(void) { return count(50); }
