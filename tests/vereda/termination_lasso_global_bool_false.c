// RUN: -m32 --property termination --incremental-bmc --k-induction --max-k-step 6
// RUN: -m64 --property termination --incremental-bmc --k-induction --max-k-step 6
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Clang loads a global _Bool with range and noundef. Every use of flag and
// seen is a whole-byte store of 0 or 1 or such a load, so the promise holds
// and the state (n, flag) repeats once n is 1..7 and flag has flipped twice.
extern int __VERIFIER_nondet_int(void);
_Bool flag, seen = 1;
int main(void) {
  int n = __VERIFIER_nondet_int();
  while (n != 0) {
    flag = !flag;
    if (flag && seen)
      n = n & 7;
  }
  return 0;
}
