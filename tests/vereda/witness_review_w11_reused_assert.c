// RUN: --unwind 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
void __VERIFIER_assert(int c) { if (!c) { reach_error(); } }
int a[4];
int main(void) {
  for (int i = 0; i < 4; ++i) { a[i] = __VERIFIER_nondet_int(); __VERIFIER_assert(a[i] != 1000); }
  __VERIFIER_assert(a[2] != 50);
  return 0;
}
