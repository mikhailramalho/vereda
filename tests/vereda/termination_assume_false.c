// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assume(int);
int main(void) {
  __VERIFIER_assume(0);
  for (;;) {
  }
}
