// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char a[8], b[8];
void update(unsigned char *base) {
  unsigned char *p = (unsigned char *)((unsigned long)base + 2);
  if (*p < 3) ++*p;
}
void forward(unsigned char *p) { update(p); }
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    forward(a); forward((unsigned char *)((unsigned long)b + 1));
    if (a[2] > 3 || b[3] > 3) reach_error();
  }
  return 0;
}
