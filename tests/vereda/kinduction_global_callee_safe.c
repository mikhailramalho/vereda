// RUN: --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
extern void __VERIFIER_error(void);
extern int __VERIFIER_nondet_int(void);
static unsigned value;
static void advance(void) {
  for (unsigned j = 0; j < 2; ++j) {
    ++value;
  }
}
int main(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_int()) {
    advance();
    ++i;
  }
  if (value != 2 * i) __VERIFIER_error();
}
