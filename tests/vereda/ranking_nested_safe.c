// From #1774
// RUN: -m32 --max-k-step 5 --termination --prune-const-writes
// RUN: -m64 --max-k-step 5 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
// Include both the break and the exit after three backedges.
int main(void) {
  unsigned x = 500;
  while (x > 1) {
    unsigned i = 0;
    while (i < 3) {
      if (__VERIFIER_nondet_int()) break;
      ++i;
    }
    x -= i == 3 ? 1 : 2;
  }
  return 0;
}
