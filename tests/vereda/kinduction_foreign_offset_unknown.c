// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: foreign
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char a[8], b[8];
extern void __VERIFIER_assume(int);
void update(unsigned n) {
  __VERIFIER_assume(n < 2);
  unsigned char *p = (unsigned char *)(((unsigned long)a + 4 + n) - 2);
  if (*p < 3) ++*p;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    update(__VERIFIER_nondet_uint());
    if (a[2] > 3 || a[3] > 3) reach_error();
  }
  return 0;
}
