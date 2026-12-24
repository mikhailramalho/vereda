// RUN: -m32 --unwind 1 --property unreach-call
// RUN: -m64 --unwind 1 --property unreach-call
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$

extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned a[8];

int main(void) {
  // Exercise Vereda's modular offsets as in array_modular_address_wrap.
  unsigned long period = 1ul << (sizeof(unsigned long) * 8 - 2);
  unsigned extra = __VERIFIER_nondet_uint();
  if (extra == 0 || extra > 4)
    return 0;
  unsigned long n = period + extra;
  for (unsigned long i = 0; i < n; ++i) {
    unsigned long j = i == 0 ? i : 2 * n - 1 - i;
    a[j] = i >= period ? 42 : 11;
    a[2 * n - 1 - j] = i >= period ? 42 : 11;
  }
  if (a[0] != 42)
    reach_error();
}
