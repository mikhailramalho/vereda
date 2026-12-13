// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Keep the reset load in the loop. Choosing b reaches b + 1 on visit four.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int a[2], b[2];
int *reset;
__attribute__((noinline)) void init(void) {
  reset = __VERIFIER_nondet_uint() ? a : b;
}

int main(void) {
  int *p = a;
  init();
  while (__VERIFIER_nondet_uint()) {
    if (p != a && p != a + 1 && p != b && p != b + 1)
      reach_error();
    if (p == a + 1 || p == b + 1)
      p = reset;
    else
      ++p;
  }
}
