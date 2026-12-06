// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// EXPECT: ^TRUE$
extern void __VERIFIER_assume(int);
int main(void) {
  __VERIFIER_assume(0);
  for (;;) {
  }
}
