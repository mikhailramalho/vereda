// RUN: --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: .*$
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
static unsigned a(unsigned n);
static unsigned b(unsigned n) { if (n == 3) for (;;) {} return a(n); }
static unsigned a(unsigned n) { if (n != 0) return b(n - 1); return 0; }
int main(void) { return (int)a(4); }
