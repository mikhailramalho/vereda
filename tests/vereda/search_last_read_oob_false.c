// The search reads a[i] before testing i < 4, so when x is absent its last
// read is one past the array. Summarising the search must keep that check.
// RUN: -m32 --unwind 6
// RUN: -m64 --unwind 6
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Summarised 1 array loop
// EXPECT: f\.array-bounds-violated
extern int __VERIFIER_nondet_int(void);
__attribute__((noinline)) int f(int *a, int x) {
  int i = 0;
  while (a[i] != x && i < 4)
    ++i;
  return i;
}
int main(void) {
  int a[4] = {3, 1, 4, 1};
  return f(a, __VERIFIER_nondet_int());
}
