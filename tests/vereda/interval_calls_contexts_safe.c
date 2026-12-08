// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// MODE: KNOWNBUG
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate @status in \[0,3\)
// The walker still refuses induction for a callee entered twice (#1134).
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int status;
void loop(int start) {
  status = start;
  while (__VERIFIER_nondet_int()) {
    if (status < 2) ++status;
    __VERIFIER_assert(status < 3);
  }
}
int main(void) {
  loop(0);
  loop(1);
  return 0;
}
