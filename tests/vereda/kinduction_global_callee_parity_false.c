// RUN: --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern void __VERIFIER_error(void);
extern int __VERIFIER_nondet_int(void);
static unsigned value;
static void advance(unsigned long long i) {
  for (unsigned j = 0; j < 2; ++j) {
    value += 3;
  }
  if (i == 2) value += 1;
}
int main(void) {
  unsigned long long i = 0;
  while (__VERIFIER_nondet_int()) {
    advance(i);
    if (value == 19) __VERIFIER_error();
    ++i;
  }
}
