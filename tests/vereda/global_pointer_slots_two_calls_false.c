// RUN: -m32 --k-induction --max-k-step 5 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 5 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The second call can increment y on three successive iterations. A step
// preserving y at its initial value would incorrectly prove the assertion.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }
unsigned w, x, y, z;
unsigned *a[] = {&w, &x};
unsigned *b[] = {&z, &y};
__attribute__((noinline)) void inc(unsigned **p, unsigned i) {
  ++*p[i];
}
int main(void) {
  for (;;) {
    inc(a, __VERIFIER_nondet_uint() & 1);
    inc(b, __VERIFIER_nondet_uint() & 1);
    if (y > 2)
      reach_error();
  }
}
