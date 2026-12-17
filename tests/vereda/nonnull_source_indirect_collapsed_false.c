// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: null pointer passed as argument
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 0 not checked$
struct Wrapper { int *field; };
struct Pair { int *first, *second; };
void use(struct Wrapper w, struct Pair pair, int *p) __attribute__((nonnull));
int main(void) {
  void (*fp)(struct Wrapper, struct Pair, int *) = use;
  fp((struct Wrapper){0}, (struct Pair){0}, 0);
  return 0;
}
