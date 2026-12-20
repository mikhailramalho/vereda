// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: (repeated loop-header state|reachable closed recurrent set)
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = __VERIFIER_nondet_int();
  if (x <= 0)
    return 0;
  for (unsigned i = 0; 1; ++i) {}
  return 1;
}
