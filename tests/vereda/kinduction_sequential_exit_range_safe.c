// RUN: -m32 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 2) return 0;
  int i = 0;
  do {
    ++i;
    if (i == n) return 0;
  } while (__VERIFIER_nondet_int());

  while (i != n) {
    if (i < 0 || i > n) reach_error();
    ++i;
  }
  return 0;
}
