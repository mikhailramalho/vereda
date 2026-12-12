// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step unavailable: unsupported: .*(indirect|external|foreign)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
unsigned char a[8], b[8];
void update(unsigned char *base, unsigned n) {
  unsigned char *p = (unsigned char *)((unsigned long)base + 2 + (n & 1U));
  if (*p < 3) ++*p;
}
void loop(void (*callback)(unsigned char *, unsigned)) {
  while (__VERIFIER_nondet_uint()) {
    callback(a, __VERIFIER_nondet_uint());
    if (a[2] > 3 || a[3] > 3) reach_error();
  }
}
int main(void) {
  void (*callback)(unsigned char *, unsigned) =
      (void (*)(unsigned char *, unsigned))__VERIFIER_nondet_ulong();
  __VERIFIER_assume(callback == update);
  loop(callback);
  return 0;
}
