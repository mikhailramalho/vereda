// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// Both paths initialise the local in this lifetime. Neither store alone
// dominates the read. Choosing zero on each call keeps the loop running.
extern int __VERIFIER_nondet_int(void);
static int stop(void) {
  int result;
  if (__VERIFIER_nondet_int())
    result = 1;
  else
    result = 0;
  return result;
}
int main(void) {
  while (!stop()) {
  }
}
