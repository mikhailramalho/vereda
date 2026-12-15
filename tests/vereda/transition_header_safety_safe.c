// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The inner header chooses complete pointers, including their fixed offsets.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  unsigned a[2];
  unsigned *q = a + 1;
  unsigned n = 10000;
  while (n > 2) {
    a[0] = 1;
    a[1] = 2;
    unsigned *p = a;
    for (unsigned i = 0; i < 3; ++i)
      p = __VERIFIER_nondet_int() ? a : q;
    if (*p < 1 || *p > 2) reach_error();
    n -= *p;
  }
  return 0;
}
