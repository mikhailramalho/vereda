// RUN: -m32 --incremental-bmc --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// The inner guard bounds j by end. Safety also needs end <= limit.
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  int limit = __VERIFIER_nondet_int();
  if (limit < 3 || limit > 10000) return 0;
  int end = limit;
  int left = limit / 2;
  while (end > 1) {
    for (int j = 2 * left; j <= end; j *= 2) {
      if (j < 1 || j > limit) reach_error();
      if (__VERIFIER_nondet_int()) break;
    }
    if (left > 1) --left;
    else {
      if (end > limit) reach_error();
      if (end == limit) ++end; else --end;
    }
  }
  return 0;
}
