// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char a[8], b[8];
void update(unsigned char *base, unsigned n) {
  unsigned char *p = (unsigned char *)((unsigned long)base + 2 + (n & 1U));
  if (*p < 3) ++*p;
}
void forward(unsigned n) {
  unsigned char *p;
  if (n) {
    p = a;
    n = __VERIFIER_nondet_uint();
  } else {
    p = b;
    n = __VERIFIER_nondet_uint();
  }
  update(p, n);
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    forward(__VERIFIER_nondet_uint());
    if (b[3] > 2) reach_error();
  }
  return 0;
}
