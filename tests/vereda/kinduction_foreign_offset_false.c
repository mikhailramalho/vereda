// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char a[8], b[8];
void update(unsigned n) {
  unsigned char *p = (unsigned char *)(((unsigned long)a + 4 + (n & 1U)) - 2);
  if (*p < 3) ++*p;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    update(__VERIFIER_nondet_uint());
    if (a[2] > 2 || a[3] > 2) reach_error();
  }
  return 0;
}
