// RUN: -m32 --unwind 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^FALSE_REACH$
// The limit subtraction wraps at INT_MIN. The signed comparison alone
// cannot prove the original index is below size.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int main(void) {
  int size = __VERIFIER_nondet_int();
  int index = __VERIFIER_nondet_int();
  if (index < (int)((unsigned)size - 4) && index >= size)
    reach_error();
}
