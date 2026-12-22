// RUN: -m32 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// step writes through the pointer global p and also moves p itself, by an
// integer store into p's bytes. A callee load of p then differs between
// iterations, so the inductive step must not take p's value at the loop's
// start. The violation needs 200 iterations.
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
void __VERIFIER_assert(int cond) {
  if (!cond)
    reach_error();
}
int g[300];
int *p = g;
void step(void) {
  *p = 1;
  *(unsigned long *)&p += sizeof(int);
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(p != g + 200);
    step();
  }
}
