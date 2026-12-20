// RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3
// RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3
// EXPECT: ^TRUE$
// A write can supply the compulsory in-bounds byte access too.
extern int __VERIFIER_nondet_int(void);
__attribute__((noinline)) static void fill(char *p, unsigned *written) {
  while (__VERIFIER_nondet_int()) {
    *p = 0;
    *written = 1;
    ++p;
  }
}
int main(void) {
  char a[8];
  unsigned written = 0;
  fill(a, &written);
  return 0;
}
