// Once x passes the switch, no iteration takes the first way again.
// RUN: --k-induction --property unreach-call
// EXPECT: Split a loop by its last way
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
  unsigned x = 0;
  while (x < 100000000) {
    if (x < 10000000)
      x++;
    else
      x += 2;
  }
  check(x % 2 == 0);
}
