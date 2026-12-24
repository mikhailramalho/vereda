// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

unsigned a[16];

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n == 0 || n > 8)
    return 0;
  for (unsigned i = 0; i < n; ++i) {
    unsigned j = i == 0 ? i : 2 * n - 1 - i;
    a[j] = i + 10;
    a[2 * n - 1 - j] = i + 20;
  }
  unsigned k = __VERIFIER_nondet_uint();
  if (k < n) {
    __VERIFIER_assert(a[k] == k + (k ? 20 : 10));
    __VERIFIER_assert(a[2 * n - 1 - k] == k + (k ? 10 : 20));
  }
}
