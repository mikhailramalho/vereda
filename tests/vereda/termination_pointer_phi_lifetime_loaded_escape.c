// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// A loaded root may reach the slot that receives the scoped local's address.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
static char *volatile seed;
int main(void) {
  char *slots[128] = {0};
  seed = (char *)&slots;
  char *snapshot = seed;
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 1000);
  int scan[4] = {1, 2, 0, 3};
  char *p = snapshot;
  for (unsigned i = 0; i < n; ++i) {
    unsigned j = 0;
    while (scan[j & 3]) ++j;
    {
      char tmp[1] = {0};
      *(char **)snapshot = tmp;
    }
    if (p == snapshot + 17) for (;;) {}
    ++p;
  }
  return 0;
}
