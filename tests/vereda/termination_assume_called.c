// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// MODE: CORE
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Ranking needs the assumption from the pre-loop callee (#1912).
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
