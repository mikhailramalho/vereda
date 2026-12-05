// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT-NOT: ^TRUE$
// The address does not move: a nonzero byte keeps the loop going for ever.
extern int __VERIFIER_nondet_int(void);

int main(void) {
  volatile char c = __VERIFIER_nondet_int();
  unsigned k = 0;
  while (c)
    k++;
  return k;
}
