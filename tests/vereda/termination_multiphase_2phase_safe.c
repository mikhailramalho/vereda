// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Two-phase loop: while y >= 0, x can grow while y decreases toward 0;
// once y < 0, y stays in [-10, -1] and x strictly decreases.
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int x = __VERIFIER_nondet_int();
  int y = __VERIFIER_nondet_int();
  if (x < 0 || x > 100000 || y < -10 || y > 1000)
    return 0;
  while (x > 0) {
    if (x > 100000000)
      break;
    x = x + y;
    if (y > -10)
      y = y - 1;
  }
  return 0;
}
