// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned long x = 500000, y = 500000;
  while (x >= 2 && y >= 2 && x < 1000000 && y < 1000000) {
    if (__VERIFIER_nondet_int()) { x -= 2; y++; }
    else { x++; y -= 2; }
  }
  return 0;
}
