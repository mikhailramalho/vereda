// RUN: --unwind 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int a[4];
int main(void) {
  for (int i = 0; i < 4; ++i) a[i] = __VERIFIER_nondet_int();
  if (a[0] == 11 && a[1] == 22 && a[2] == 33 && a[3] == 44) reach_error();
  return 0;
}
