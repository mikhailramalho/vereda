// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// __builtin_expect, as the kernel's unlikely(), reaches the binary as
// llvm.expect.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = __VERIFIER_nondet_int();
  if (__builtin_expect(x == 5, 0))
    reach_error();
  return 0;
}
