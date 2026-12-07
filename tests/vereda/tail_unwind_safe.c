// RUN: --unwind 52
// EXPECT: Unwinding loop 0 iteration 1 .* function count
// EXPECT: ^VERIFICATION SUCCESSFUL$
unsigned count(unsigned n) { return n ? count(n - 1) : 0; }
int main(void) { return count(50); }
