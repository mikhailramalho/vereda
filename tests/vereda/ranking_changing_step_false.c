// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION (UNKNOWN|FAILED)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Rotation by zero preserves the nonterminating zero-stride input.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a = __VERIFIER_nondet_int(), b = 0;
  int x = __VERIFIER_nondet_int();
  while (x >= 0) {
    int old = a;
    x -= a;
    a = b;
    b = old;
  }
}
