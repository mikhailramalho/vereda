// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

unsigned a[19];
int main(void) {
  unsigned j = __VERIFIER_nondet_uint();
  if (j >= 19)
    return 0;
  for (int i = 7; i >= 0; --i) {
    a[2 * i + 3] = 2 * i + 13;
    a[2 * i + 4] = 2 * i + 14;
    // The last group completes three extra cells, including the
    // temporary store in this same iteration.
    a[(i * i) % 3] = 987;
    if (!i) {
      a[0] = 10;
      a[1] = 11;
      a[2] = 12;
    }
  }
  __VERIFIER_assert(a[j] == j + 10);
}
