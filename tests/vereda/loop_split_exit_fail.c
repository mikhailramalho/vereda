// After the second way, the first one leaves the loop halfway, to an error.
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
  unsigned n = 0, seen = 0, end = __VERIFIER_nondet_int();
  while (n < end) {
    if (n < 20 || seen) {
      if (seen)
        break;
      n += __VERIFIER_nondet_int() != 0;
    } else {
      seen = 1;
      n++;
    }
  }
  check(!seen);
}
