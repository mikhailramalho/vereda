// RUN: --unwind 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned data[1000000];
int main(void) {
  for (unsigned i = 0; i < 1000000; ++i)
    data[i] = __VERIFIER_nondet_uint();
  if (data[0] == 77)
    reach_error();
  return 0;
}
