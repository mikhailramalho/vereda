// RUN: --unwind 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int a[64];
int main(void) {
  unsigned n = __VERIFIER_nondet_int();
  if (n > 64) return 0;
  for (unsigned i = 0; i < n; ++i) a[i] = __VERIFIER_nondet_int();
  if (n == 10 && a[7] == 3) reach_error();
  return 0;
}
