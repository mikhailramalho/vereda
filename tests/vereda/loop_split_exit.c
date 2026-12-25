// After the second way, the first one leaves the loop halfway.
// RUN: --k-induction --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
  unsigned n = 0, seen = 0, end = __VERIFIER_nondet_int();
  while (n < end) {
    if (n < 500000 || seen) {
      if (seen)
        break;
      n += __VERIFIER_nondet_int() != 0;
    } else {
      seen = 1;
      n++;
    }
  }
  check(!seen || n == 500001);
}
