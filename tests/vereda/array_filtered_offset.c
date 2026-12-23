// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: Proved by bounded reduction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
extern void abort(void);
void restrict_value(int ok) {
  if (!ok)
    abort();
}

int main(void) {
  int n = __VERIFIER_nondet_int() & 1023;
  int a[1024];
  for (int i = 0; i < n; ++i) {
    int x = __VERIFIER_nondet_int();
    restrict_value(x >= 7 && x < 31);
    a[i] = x + 2 * i;
  }
  for (int i = 0; i < n; ++i)
    if (a[i] < 2 * i + 7 || a[i] >= 2 * i + 31)
      reach_error();
}
