// The last phase starts from an odd value, so the loop ends past its bound.
// RUN: --k-induction --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
extern void abort(void);
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
static void check(int ok) {
  if (!ok) {
    reach_error();
    abort();
  }
}

int main(void) {
  unsigned x = 0, end = __VERIFIER_nondet_uint();
  if (end < 40 || end > 1000000)
    return 0;
  while (x < end) {
    if (x < 10)
      x++;
    else if (x < 21)
      x++;
    else
      x += 2;
  }
  check(x == end);
}
