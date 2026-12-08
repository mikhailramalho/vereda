// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate @status in \[0,5\)
// EXPECT: Proved by k-induction at bound 1
// Four call inputs exercise joining and threshold widening of one summary.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int status;
void seed(int value) {
  if (value <= 4) status = value;
  else status = 0;
}
int main(void) {
  seed(0);
  seed(1);
  seed(2);
  seed(3);
  while (__VERIFIER_nondet_int()) {
    if (status < 3) ++status;
    __VERIFIER_assert(status < 4);
  }
  return 0;
}
