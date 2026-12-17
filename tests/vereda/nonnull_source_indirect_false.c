// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: null pointer passed as argument
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 0 not checked$
void use(int *p) __attribute__((nonnull));
void use(int *p) {}
int main(void) {
  void (*fp)(int *) = use;
  fp((int *)0);
  return 0;
}
