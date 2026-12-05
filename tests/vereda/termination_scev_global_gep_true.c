// RUN: --property-file %S/properties/termination.prp --unwind 3
// RUN: --property-file %S/properties/termination.prp --unwind 3 -m32
// RUN: --property-file %S/properties/termination.prp --unwind 3 -DWRITE_CONSTANT
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// A constant GEP used to read a[3] does not capture a. The bounded loop
// writes a, so covering its remaining iterations needs this distinction.
extern unsigned __VERIFIER_nondet_uint(void);
unsigned a[4];

static unsigned find(const int *p) {
  unsigned j = 0;
  while (p[j])
    j++;
  return j;
}

int main(void) {
  int p[4] = {1, 2, 0, 3};
  unsigned n = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < n; i++)
#ifdef WRITE_CONSTANT
    a[3] = find(p);
#else
    a[i % 4] = find(p);
#endif
  return a[3] + find(p);
}
