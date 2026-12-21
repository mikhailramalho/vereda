// RUN: --property-file %S/properties/termination.prp --unwind 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
extern int __VERIFIER_nondet_int(void);
#ifdef NATIVE_MODE
int __VERIFIER_nondet_int(void) { static unsigned calls; return calls++ ? 0 : 21; }
#endif
int main(void) {
  int a = __VERIFIER_nondet_int(), b = __VERIFIER_nondet_int();
  long long d = (long long)a - (long long)b;
  if (d > 20) {
    unsigned long long x = 0;
    while (x != (unsigned long long)d) x += 2;
  }
  return 0;
}
