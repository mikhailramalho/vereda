// RUN: --property-file %S/properties/no-overflow.prp
// EXPECT: ^No overflow check is left after IR preparation$
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// EXPECT-NOT: Walk time
// LLVM proves length - 1 cannot overflow once length >= 1 and folds its
// check away; the byte difference has none. With no check left the answer
// needs no walk, though the loop runs up to INT_MAX times (#870).
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int length = __VERIFIER_nondet_int();
  if (length < 1)
    length = 1;
  int last = length - 1;
  int diff = 0;
  for (unsigned i = 0; i < (unsigned)last; i++) {
    unsigned char a = __VERIFIER_nondet_int(), b = __VERIFIER_nondet_int();
    diff = a - b;
  }
  return diff;
}
