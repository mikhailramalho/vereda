// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

unsigned a[48];

int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    unsigned j = 2 * (3 * i + i % 3);
    a[j] = 17;
    a[2 * (3 * i + (i + 1) % 3)] = 18;
    a[2 * (3 * i + (i + 2) % 3)] = 19;
  }
  unsigned k = __VERIFIER_nondet_uint();
  if (k < 8) {
    __VERIFIER_assert(a[2 * (3 * k + k % 3)] == 17);
    __VERIFIER_assert(a[2 * (3 * k + (k + 1) % 3)] == 18);
    __VERIFIER_assert(a[2 * (3 * k + (k + 2) % 3)] == 19);
  }
}
