// RUN: --property unreach-call -m32 --k-induction --max-k-step 4
// RUN: --property unreach-call -m64 --k-induction --max-k-step 4
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The first call aliases both formals. The second writes 2 to b and
// either leaves a at 2 or selects it for the first store of 1.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

static void step(unsigned *p, unsigned *q) {
  *p = 1;
  *q = 2;
}

static void forward(unsigned *p, unsigned *q, unsigned choose) {
  step(choose ? p : q, q);
}

int main(void) {
  unsigned a = 0, b = 0;
  while (__VERIFIER_nondet_uint()) {
    forward(&a, &a, 0);
    forward(&a, &b, __VERIFIER_nondet_uint());
    if (a > 2 || b != 2)
      reach_error();
  }
}
