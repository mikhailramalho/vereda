// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
unsigned char a[8], b[8];
void update(unsigned long address) {
  unsigned char *p = (unsigned char *)(address + 2);
  if (*p < 3) ++*p;
}
void forward(unsigned n) {
  unsigned long address = n ? (unsigned long)a : (unsigned long)b;
  update(address);
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    forward(__VERIFIER_nondet_uint());
    if (a[2] > 3 || b[2] > 3) reach_error();
  }
  return 0;
}
