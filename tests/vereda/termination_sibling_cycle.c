// RUN: -m32 --property termination --max-k-step 8
// RUN: -m64 --property termination --unwind 8
// EXPECT: ^FALSE_TERMINATION$
// A finite prefix reaches a different header whose state can recur.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_int() && x < 1000)
    ++x;
  if (x >= 3)
    while (1) {}
}
