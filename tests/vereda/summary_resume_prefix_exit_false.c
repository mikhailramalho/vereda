// RUN: -m64 --max-k-step 4
// RUN: -m32 --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_nondet_memory(void *, unsigned long);
extern void __VERIFIER_assert(int);
static unsigned in[8], out[8];
int main(void) {
  __VERIFIER_nondet_memory(in, sizeof in);
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 8)
    return 0;
  for (unsigned i = 0; i < n; ++i) {
    unsigned s = 0;
    for (unsigned j = 0; j < 3; ++j)
      s += in[i];
    out[i] = s;
  }
  unsigned x = 0;
  for (unsigned m = 0; m < 3; ++m) // needs bound 4: keeps the n == 0 path open past bound 2
    x += in[m];
  __VERIFIER_assert(n != 0);
  return (int)x;
}
