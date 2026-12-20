// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3
// EXPECT: ^TRUE$
// The short-circuit boolean PHI permits a backedge only after the store.
extern int __VERIFIER_nondet_int(void);
__attribute__((noinline)) static void fill(char *p, unsigned *written, int flag) {
  while (flag && (*p = __VERIFIER_nondet_int()) != 0) {
    *written = 1;
    ++p;
  }
}
int main(void) {
  char a[8];
  unsigned written = 0;
  fill(a, &written, __VERIFIER_nondet_int());
  return 0;
}
