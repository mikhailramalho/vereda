// RUN: --property termination
// EXPECT: ^VERIFICATION UNKNOWN: .*$
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
static unsigned a(unsigned n);
static unsigned b(unsigned n) { if (n == 3) for (;;) {} return a(n); }
static unsigned a(unsigned n) { if (n != 0) return b(n - 1); return 0; }
int main(void) { return (int)a(4); }
