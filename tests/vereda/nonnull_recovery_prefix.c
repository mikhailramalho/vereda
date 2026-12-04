// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^\[PROGRESS\] Checking bound k = 4$
// EXPECT-NOT: ^\[PROGRESS\] Checking bound k = 3$
// EXPECT: null pointer passed as argument
// EXPECT-NOT: VERIFICATION UNKNOWN
extern void __VERIFIER_assert(int);
__attribute__((nonnull(1))) int contract(int *p) { return 0; }
int main(void) {
  int x = 0;
  for (int i = 0; i < 3; ++i)
    contract(i == 2 ? 0 : &x);
  __VERIFIER_assert(0);
  return 0;
}
