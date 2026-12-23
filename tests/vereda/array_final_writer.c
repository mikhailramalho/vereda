// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

unsigned a[64];
int main(void) {
  unsigned j = __VERIFIER_nondet_uint();
  unsigned base = __VERIFIER_nondet_uint();
  if (j >= 20 || base > 20)
    return 0;
  for (unsigned i = 0; i < 20; ++i) {
    // Repeated destinations in the unprocessed part of the sparse stream.
    a[base + 2 * (19 - (19 + i) / 2)] = 11;
    a[base + 2 * (19 - i)] = i + 30;
  }
  unsigned cell = base + 2 * (19 - j);
  __VERIFIER_assert(a[cell] == j + 30 && a[cell + 1] == 0);
}
