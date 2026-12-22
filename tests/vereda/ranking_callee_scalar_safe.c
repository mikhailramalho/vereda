// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// g has two loops, so its second loop is ranked from any header state,
// on each call.
extern int __VERIFIER_nondet_int(void);
void g(int s) {
  for (int i = 0; i < 3; ++i) {}
  int x = s;
  while (x > 0) x -= __VERIFIER_nondet_int() ? 1 : 2;
}
int main(void) {
  g(__VERIFIER_nondet_int());
  g(__VERIFIER_nondet_int());
  return 0;
}
