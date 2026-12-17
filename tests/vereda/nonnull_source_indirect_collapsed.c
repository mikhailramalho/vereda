// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
struct Wrapper { int *field; };
struct Pair { int *first, *second; };
void use(struct Wrapper w, struct Pair pair, int *p) __attribute__((nonnull));
int main(void) {
  int value;
  void (*fp)(struct Wrapper, struct Pair, int *) = use;
  fp((struct Wrapper){0}, (struct Pair){0}, &value);
  return 0;
}
