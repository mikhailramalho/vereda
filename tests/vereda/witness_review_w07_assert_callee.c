// RUN: --unwind 1 --property unreach-call --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
void __VERIFIER_assert(int c) { if (!c) { reach_error(); } }
int a[5];
int main(void) {
  for (int i = 0; i < 5; ++i) a[i] = __VERIFIER_nondet_int();
  __VERIFIER_assert(a[4] != 7);
  return 0;
}
