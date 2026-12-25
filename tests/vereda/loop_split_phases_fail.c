// The way that starts the second phase is first taken after 41 iterations.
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
  unsigned x = 0, end = __VERIFIER_nondet_int();
  if (end > 100000000)
    return 0;
  while (x < end) {
    check(x != 51);
    if (x < 41)
      x++;
    else
      x += 2;
  }
}
