// RUN: -m32 --max-k-step 9 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --max-k-step 9 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m32 --max-k-step 9 --incremental-bmc --k-induction-parallel --property-file %S/properties/unreach-call.prp
// RUN: -m64 --max-k-step 9 --incremental-bmc --k-induction-parallel --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
// The safe twin still needs every base and step obligation.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);

__attribute__((noinline)) unsigned sum(const unsigned *a, unsigned n) {
  unsigned s = 0;
  for (unsigned j = 0; j < n; ++j)
    s += a[j];
  return s;
}

int main(void) {
  unsigned a[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  unsigned s = 0;
  if (__VERIFIER_nondet_uint()) {
    for (unsigned i = 0; i < 2; ++i)
      s += sum(a, 8);
    if (s != 72)
      reach_error();
  } else {
    for (unsigned j = 0; j < 8; ++j)
      s += a[j];
  }
  return 0;
}
