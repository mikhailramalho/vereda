// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step unavailable: unsupported: .*foreign callee pointer
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char a[8], b[8];
unsigned char *slot = b;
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
    p = slot;
    n = __VERIFIER_nondet_uint();
  }
  update(p, n);
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    forward(__VERIFIER_nondet_uint());
    if (a[2] > 3 || a[3] > 3 || b[2] > 3 || b[3] > 3) reach_error();
  }
  return 0;
}
