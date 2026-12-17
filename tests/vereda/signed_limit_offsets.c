// RUN: -m32 --unwind 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
// EXPECT: Walk time: .*\(0 checks,
// A single guard covers the last increment even after the index becomes
// a sum of several independent inputs.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int main(void) {
  int size = __VERIFIER_nondet_int();
  if (size < 0)
    return 0;
  unsigned index = 0;
  for (int n = 0; n < 3; ++n) {
    if ((int)index < size - 4 && (int)(index + 4) >= size)
      reach_error();
    index += (unsigned)__VERIFIER_nondet_int();
  }
}
