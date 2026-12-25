// The inner loop has two phases, from every state of the outer one.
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
  while (__VERIFIER_nondet_int()) {
    unsigned x = 0;
    while (x < 1000000) {
      if (x < 500000)
        x++;
      else
        x += 2;
    }
    check(x == 1000000);
  }
}
