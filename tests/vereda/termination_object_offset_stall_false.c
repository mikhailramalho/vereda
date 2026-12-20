// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3
// EXPECT: ^(?:UNKNOWN|FALSE_TERMINATION)$
// EXPECT-NOT: ^TRUE$
// A conditional step can keep reading the same byte forever.
// The bounded walk need not find the callee's memory cycle to reject a rank.
extern int __VERIFIER_nondet_int(void);
__attribute__((noinline)) static void scan(char *p, unsigned *written) {
  while (*p != 42) {
    *written = 1;
    if (__VERIFIER_nondet_int())
      ++p;
  }
}
int main(void) {
  char a[2] = {0, 42};
  unsigned written = 0;
  scan(a, &written);
  return 0;
}
