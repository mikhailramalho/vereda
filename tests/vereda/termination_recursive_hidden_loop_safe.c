// RUN: --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^VERIFICATION UNKNOWN$
static unsigned a(unsigned n);
static unsigned b(unsigned n) {
  if (n == 3)
    for (unsigned i = 0; i < n; ++i) {}
  return a(n);
}
static unsigned a(unsigned n) { if (n != 0) return b(n - 1); return 0; }
int main(void) { return (int)a(4); }
