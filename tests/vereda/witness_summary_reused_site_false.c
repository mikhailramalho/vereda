// RUN: --unwind 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned a[4];
__attribute__((noinline)) unsigned pick(void) {
  return __VERIFIER_nondet_uint();
}
int main(void) {
  for (unsigned i = 0; i < 4; ++i)
    a[i] = pick();
  unsigned later = pick();
  if (a[0] == 11 && a[1] == 22 && a[2] == 33 && a[3] == 44 && later == 88)
    reach_error();
  return 0;
}
