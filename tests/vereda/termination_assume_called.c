// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// EXPECT: ^TRUE$
// The proof copy inlines the loop-free callee, so its assumption reaches the loop.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
__attribute__((noinline, optnone)) void constrain(int n) {
  __VERIFIER_assume(n >= 0 && n % 2 == 0);
}
int main(void) {
  int n = __VERIFIER_nondet_int();
  constrain(n);
  for (int i = 0; i != n; i += 2) {
  }
}
