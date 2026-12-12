// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Loop invariant candidate @status in \[0,3\)
// EXPECT: Loop invariant candidate @status in \[3,4\)
// EXPECT: FAILED +\[loop\.assertion\.2\]
// EXPECT-NOT: \[loop\.assertion\.3\]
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
  loop(3);
  return 0;
}
