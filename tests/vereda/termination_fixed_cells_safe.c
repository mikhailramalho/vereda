// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// The guard constrains the stored limit. The counter shares its array.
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
  while (a[1] != a[0])
    a[1] += 2;
  return 0;
}
