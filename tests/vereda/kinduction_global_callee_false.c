// RUN: --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern void __VERIFIER_error(void);
extern int __VERIFIER_nondet_int(void);
static unsigned value;
static void advance(unsigned i) {
  for (unsigned j = 0; j < 2; ++j) {
    ++value;
  }
  if (i == 2) value += 1;
}
int main(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_int()) {
    advance(i);
    ++i;
  }
  if (value != 2 * i) __VERIFIER_error();
}
