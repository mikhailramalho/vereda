// RUN: -m32 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Dropped loop invariant candidate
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
    if (i == 3)
      i = -1;
    else
      ++i;
  }
  return 0;
}
