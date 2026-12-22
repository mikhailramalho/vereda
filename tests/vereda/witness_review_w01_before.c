// RUN: --unwind 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int a[8];
int main(void) {
  int x = __VERIFIER_nondet_int();
  if (x == 5) reach_error();
  for (int i = 0; i < 8; ++i) a[i] = __VERIFIER_nondet_int();
  return a[3];
}
