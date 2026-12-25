// The second phase of the inner loop starts after 21 iterations.
// RUN: --k-induction --property unreach-call
// EXPECT: Split a loop by its last way
// EXPECT: ^VERIFICATION FAILED$
extern void abort(void);
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static void check(int ok) {
  if (!ok) {
    reach_error();
    abort();
  }
}

int main(void) {
  while (__VERIFIER_nondet_int()) {
    unsigned x = 0, end = __VERIFIER_nondet_int();
    if (end > 1000000)
      return 0;
    while (x < end) {
      check(x != 31);
      if (x < 21)
        x++;
      else
        x += 2;
    }
  }
}
