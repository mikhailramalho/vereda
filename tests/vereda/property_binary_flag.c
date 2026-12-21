// RUN: --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// The frontend forwards Vereda property selection to the binary.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int main(void) {
  if (__VERIFIER_nondet_int() == 5)
    reach_error();
  return 0;
}
