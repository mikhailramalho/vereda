// The split by the first branch leaves two phases together and proves nothing.
// The steps go back to the loop, and the split by the second one proves it.
// RUN: --k-induction --property unreach-call
// EXPECT: Dropped the split, which proves nothing
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
  unsigned x = 0;
  while (x < 1000000) {
    if (x < 500000)
      x++;
    else if (x < 750000)
      x++;
    else
      x += 2;
  }
  check(x == 1000000);
}
