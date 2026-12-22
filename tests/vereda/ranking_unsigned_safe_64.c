// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned long x = 0;
  unsigned long step = __VERIFIER_nondet_int() ? 1 : 2;
  while (x < 1000000UL) x += step;
  return 0;
}
