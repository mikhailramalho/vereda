// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
int main(void) {
  long x = __VERIFIER_nondet_int();
  long step = __VERIFIER_nondet_int() ? 0 : 2;
  while (x > 0) x -= step;
  return 0;
}
