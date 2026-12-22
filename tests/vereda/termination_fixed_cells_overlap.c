// RUN: -m32 --unwind 4 --termination --prune-const-writes
// RUN: -m64 --unwind 4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// On these little-endian targets a byte store resets the counter. The
// local array prevents a lasso, so only the unwinding assertion fails.
#ifdef SANITIZER_TEST
unsigned __VERIFIER_nondet_uint(void) { return 100; }
#else
extern unsigned __VERIFIER_nondet_uint(void);
#endif

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n & 1u)
    return 0;
  unsigned a[2];
  a[0] = n;
  a[1] = 0;
  while (a[1] != a[0]) {
    a[1] += 2;
    ((unsigned char *)&a[1])[0] = 0;
  }
  return 0;
}
