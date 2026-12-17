// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: null pointer passed as argument
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 0 not checked$
struct S { long a, b; };
void use(struct S s, int *p) __attribute__((nonnull(2)));
int main(void) {
  void (*fp)(struct S, int *) = use;
  fp((struct S){0}, 0);
  return 0;
}
